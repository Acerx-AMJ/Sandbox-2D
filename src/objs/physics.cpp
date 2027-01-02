#include "objs/physics.hpp"
#include <SRU/random.hpp>

// Constructor

PhysicsHandler::PhysicsHandler() {
   liquidCounters.resize(Liquids.count);
}

// Update

void PhysicsHandler::fixedUpdate(Map &map, Rectangle physicsBounds, float dt) {
   accumulator += dt;
   while (accumulator >= PHYSICS_FIXED_DT) {
      accumulator -= PHYSICS_FIXED_DT;
      counter = (counter + 1) % (ticks <= 0 ? 1 : ticks);
      if (counter == 0) {
         updateStep(map, physicsBounds);
      }
   }
}

void PhysicsHandler::updateStep(Map &map, Rectangle physicsBounds) {
   sweepLeftToRight = !sweepLeftToRight;

   // Update liquid counters
   for (liquidid_t i = 1; i < liquidCounters.size(); ++i) {
      if (liquidCounters[i] >= Liquids.get(i).updateSpeed) {
         liquidCounters[i] = 0;
      }
      liquidCounters[i] += 1;
   }

   // Loop backwards to avoid updating most of the moving blocks twice
   for (int y = physicsBounds.height; y >= physicsBounds.y; --y) {
      for (int i = 0; i <= physicsBounds.width - physicsBounds.x; ++i) {
         int x = (sweepLeftToRight ? physicsBounds.x + i : physicsBounds.width - i);
         
         if (map.isAnyLiquid(x, y)) {
            liquidid_t id = map.getLiquidId(x, y);

            if (liquidCounters[id] >= Liquids.get(id).updateSpeed) {
               updateLiquid(map, x, y, id);
            }
         }

         BlockType type = map.getBlock(x, y).type;
         if (BlockTypeHas(type, BlockType::sand)) {
            updateSandPhysics(map, x, y);
         } else if (BlockTypeHas(type, BlockType::grass)) {
            updateGrassDirtPhysics(map, x, y, true);
         } else if (BlockTypeHas(type, BlockType::dirt)) {
            updateGrassDirtPhysics(map, x, y, false);
         } else if (BlockTypeHas(type, BlockType::torch)) {
            updateTorchPhysics(map, x, y);
         }
      }
   }
}

// Handle liquids

static constexpr liquidlayer_t calculateFlowDown(liquidlayer_t flow1, liquidlayer_t flow2) {
   liquidlayer_t availableSpace = MAX_LIQUID_LAYERS - flow2;
   return std::min(availableSpace, flow1);
}

static void applyFlowDown(liquidlayer_t &flow1, liquidlayer_t &flow2) {
   liquidlayer_t flowDown = calculateFlowDown(flow1, flow2);
   flow1 -= flowDown;
   flow2 += flowDown;
}

bool PhysicsHandler::handleLiquidToBlock(Map &map, int x, int y, liquidid_t id) {
   constexpr int offsets[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};
   const int source = y * map.sizeX + x;

   for (const auto &offset: offsets) {
      int nx = x + offset[0], ny = y + offset[1];
      if (!map.isPositionValid(nx, ny) || !map.isAnyLiquid(nx, ny) || map.isLiquidOfType(nx, ny, id)) {
         continue;
      }

      auto block = Liquids.get(id).conversionTable.find(map.getLiquidId(nx, ny));
      if (block == Liquids.get(id).conversionTable.end()) {
         continue;
      }

      const int neighbor = ny * map.sizeX + nx;
      liquidlayer_t sourceHeight = map.liquidHeights[source];
      liquidlayer_t neighborHeight = map.liquidHeights[neighbor];
      if (sourceHeight < LIQUID_TO_BLOCK_THRESHOLD && neighborHeight < LIQUID_TO_BLOCK_THRESHOLD) {
         continue;
      }

      bool inNeighbor = (neighborHeight <= sourceHeight);
      int blockX = (inNeighbor ? nx : x), blockY = (inNeighbor ? ny : y);
      if (!map.isNotSolid(blockX, blockY)) {
         inNeighbor = !inNeighbor;
         blockX = (inNeighbor ? nx : x);
         blockY = (inNeighbor ? ny : y);
         if (!map.isNotSolid(blockX, blockY)) {
            continue;
         }
      }

      liquidlayer_t used = std::min(sourceHeight, neighborHeight);
      map.liquidHeights[source] -= std::min(used, map.liquidHeights[source]);
      if (map.liquidHeights[source] == 0) {
         map.liquidTypes[source] = 0;
      }
      map.liquidHeights[neighbor] -= std::min(used, map.liquidHeights[neighbor]);
      if (map.liquidHeights[neighbor] == 0) {
         map.liquidTypes[neighbor] = 0;
      }
      map.updateLight(x, y);
      map.updateLight(nx, ny);
      map.setBlock(blockX, blockY, block->second);
      break;
   }
   return map.isAnyLiquid(x, y);
}

void PhysicsHandler::updateLiquid(Map &map, int x, int y, liquidid_t id) {
   if (!handleLiquidToBlock(map, x, y, id)) {
      return;
   }

   // Delete the liquid if its height is zero
   liquidlayer_t height = map.getLiquidHeight(x, y);
   if (height == 0) {
      map.setLiquid(x, y, 0, 0);
      return;
   }

   // Handle liquid going down
   if (((map.isPositionValid(x, y + 1) && map.getBlock(x, y + 1).tile == TileType::ghost) || map.is(x, y + 1, BlockType::flowable)) && !map.isAnyLiquid(x, y + 1)) {
      map.swapLiquids(x, y, x, y + 1);
      return;
   } else if (map.isAnyLiquid(x, y + 1) && map.isLiquidOfType(x, y + 1, id) && map.getLiquidHeight(x, y + 1) < MAX_LIQUID_LAYERS) {
      applyFlowDown(map.liquidHeights[y * map.sizeX + x], map.liquidHeights[(y + 1) * map.sizeX + x]);
      map.updateLight(x, y);
      map.updateLight(x, y + 1);
   }

   height = map.getLiquidHeight(x, y);
   if (height == 0) {
      map.setLiquid(x, y, 0, 0);
      return;
   }

   // Handle liquid going left and right
   // both sides are evaluated from the same snapshot so neither one gets priority
   constexpr int directions[2] = {-1, 1};
   liquidlayer_t amounts[2] = {0, 0};
   int source = y * map.sizeX + x;

   for (int k = 0; k < 2; ++k) {
      int nx = x + directions[k];
      if (map.isPositionValid(nx, y) && (((map.getBlock(nx, y).tile == TileType::ghost || map.is(nx, y, BlockType::flowable)) && !map.isAnyLiquid(nx, y))
       || (map.isAnyLiquid(nx, y) && map.isLiquidOfType(nx, y, id) && map.getLiquidHeight(nx, y) < height && map.getLiquidHeight(nx, y) < MAX_LIQUID_LAYERS))) {
         amounts[k] = std::max<liquidlayer_t>(1, calculateFlowDown(height, map.getLiquidHeight(nx, y)) / LIQUID_SPREAD_SHARES);
      }
   }

   // apply in the same order as the sweep so that tiny amounts don't always favor one side
   for (int j = 0; j < 2; ++j) {
      int k = (sweepLeftToRight ? j : 1 - j);
      liquidlayer_t amount = std::min(amounts[k], map.liquidHeights[source]);
      if (amount != 0) {
         int target = source + directions[k];
         map.liquidTypes[target] = id;
         map.liquidHeights[source] -= amount;
         map.liquidHeights[target] += amount;
         map.updateLight(x + directions[k], y);
      }
   }

   if (map.liquidHeights[source] == 0) {
      map.liquidTypes[source] = 0;
   }
   map.updateLight(x, y);
}

// Handle blocks

void PhysicsHandler::updateSandPhysics(Map &map, int x, int y) {
   if (map.isNotSolid(x, y + 1)) {
      map.swapBlocks(x, y, x, y + 1);
      return;
   }

   bool leftEmpty  = map.isNotSolid(x - 1, y + 1);
   bool rightEmpty = map.isNotSolid(x + 1, y + 1);

   // Hacky solution, but works
   if (rightEmpty && leftEmpty && chance(50)) {
      rightEmpty = false;
   }

   if (rightEmpty) {
      map.swapBlocks(x, y, x + 1, y + 1);
   } else if (leftEmpty) {
      map.swapBlocks(x, y, x - 1, y + 1);
   }
}

void PhysicsHandler::updateGrassDirtPhysics(Map &map, int x, int y, bool isGrass) {
   if (isGrass != map.is(x, y - 1, BlockType::solid)) {
      return;
   }

   Block &block = map.blocks[y * map.sizeX + x];
   if (block.value2 == 0) {
      const BlockData &data = Blocks.get(block.id);
      block.value2 = randomFloat(data.grassGrowSpeedMin, data.grassGrowSpeedMax);
   }

   block.value += 1;
   if (block.value >= block.value2) {
      block.value = 0;
      block.value2 = 0;
      map.setBlock(x, y, Blocks.get(block.id).dirtGrassOpposite);
   }
}

void PhysicsHandler::updateTorchPhysics(Map &map, int x, int y) {
   Block &block = map.blocks[y * map.sizeX + x];
   block.value = (block.value + 1) % 5;

   if (map.getLiquidHeight(x, y) > LIQUID_TO_BLOCK_THRESHOLD) {
      map.deleteBlockWithoutDeletingLiquids(x, y);
      return;
   }
   bool downEmpty = (!map.isStable(x, y + 1) && !map.is(x, y + 1, BlockType::platform));

   if (downEmpty && map.isStable(x - 1, y)) {
      block.value2 = 2;
   } else if (downEmpty && map.isStable(x + 1, y)) {
      block.value2 = 3;
   } else if (downEmpty && !map.isWall(x, y, BlockType::empty)) {
      block.value2 = 4;
   } else if (!downEmpty && map.isStable(x, y - 1)) {
      block.value2 = 1;
   } else if (!downEmpty) {
      block.value2 = 0;
   } else {
      map.deleteBlock(x, y);
   }
}

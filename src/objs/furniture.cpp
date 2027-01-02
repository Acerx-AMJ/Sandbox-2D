#include "objs/furniture.hpp"
#include "SRU/random.hpp"
#include "objs/map.hpp"
#include "objs/player.hpp"
#include "SRU/util.hpp"
#include <raymath.h>
#include <unordered_map>

// Registries

const std::unordered_map<std::string, FurnitureType> FurnitureTypes {{
   {"none", FurnitureType::none}, {"tree", FurnitureType::tree}, {"sapling", FurnitureType::sapling}, {"walkable", FurnitureType::walkable},
   {"nonwalkable", FurnitureType::nonWalkable}, {"door", FurnitureType::door},
}};

Registry<FurnitureData, furnitureid_t> Furnit;
static std::unordered_map<blockid_t, std::vector<furnitureid_t>> saplingSoils, treeSoils;

bool isSaplingSoil(blockid_t id) {
   return saplingSoils.find(id) != saplingSoils.end();
}

bool isTreeSoil(blockid_t id) {
   return treeSoils.find(id) != treeSoils.end();
}

bool isSaplingSoilCompatible(blockid_t soilId, furnitureid_t saplingId) {
   if (auto it = saplingSoils.find(soilId); it != saplingSoils.end()) {
      for (furnitureid_t sapling: it->second) {
         if (sapling == saplingId) {
            return true;
         }
      }
   }
   return false;
}

bool isTreeSoilCompatible(blockid_t soilId, furnitureid_t treeId) {
   if (auto it = treeSoils.find(soilId); it != treeSoils.end()) {
      for (furnitureid_t tree: it->second) {
         if (tree == treeId) {
            return true;
         }
      }
   }
   return false;
}

std::vector<furnitureid_t> &getSaplingsFromSoil(blockid_t id) {
   return saplingSoils.at(id);
}

std::vector<furnitureid_t> &getTreesFromSoil(blockid_t id) {
   return treeSoils.at(id);
}

void setFurniture(const std::string &name, FurnitureData data, const std::vector<blockid_t> &saplingSoils, const std::vector<blockid_t> &treeSoils) {
   Furnit.set(name, data);
   furnitureid_t id = Furnit.getID(name);

   for (blockid_t soil: saplingSoils) {
      ::saplingSoils[soil].push_back(id);
   }
   for (blockid_t soil: treeSoils) {
      ::treeSoils[soil].push_back(id);
   }
}

// Constructors

void Furniture::init(furnitureid_t id, int x, int y, int width, int height) {
   this->id = id;
   this->x = x;
   this->y = y;
   this->width = width;
   this->height = height;
   pieces = std::vector<FurniturePiece>(width * height, FurniturePiece{});
}

bool Furniture::isSolidUnderneath(const Map &map, FurnitureData &data, bool previewing) const {
   if (previewing) {
      return true;
   }
   for (int dx = x; dx < x + width; ++dx) {
      if (!map.is(dx, y + height, BlockType::solid)) {
         return false;
      }
   }
   return true;
}

bool Furniture::isSuitableForPlant(const Map &map, FurnitureData &data, bool previewing) const {
   if (previewing) {
      return true;
   }
   // make sure there's no liquids in the sapling and no sand on top of it. as well as is it on soil
   for (int dy = 0; dy < height; ++dy) {
      for (int dx = 0; dx < width; ++dx) {
         if (map.isLiquid(x + dx, y + dy) || (dy == 0 && map.is(x + dx, y - 1, BlockType::sand)) || (dy + 1 == height && !isSaplingSoilCompatible(map.getRootBlockId(x + dx, y + height), id))) {
            return false;
         }
      }
   }
   return true;
}

bool Furniture::setSimpleFurniture(const Map &map, FurnitureData &data, bool playerFacingLeft, bool walkable, bool previewing) {
   flipped = (data.shouldFacePlayer && !playerFacingLeft);
   for (int dy = 0; dy < height; ++dy) {
      for (int dx = 0; dx < width; ++dx) {
         if (!previewing && !map.isNotSolid(x + dx, y + dy)) {
            return false;
         }
         int i = dy * width + dx;
         pieces[i].tx = data.textureSize * dx;
         pieces[i].ty = data.textureSize * dy;
         pieces[i].walkable = (dy == 0 && walkable);
      }
   }
   return true;
}

bool Furniture::setPlant(const Map &map, FurnitureData &data, bool previewing) {
   int textureWidth = data.textureSize * width;
   int offset = randomInt(0, data.texture.width / textureWidth - 1) * textureWidth;

   for (int dy = 0; dy < height; ++dy) {
      for (int dx = 0; dx < width; ++dx) {
         if (!previewing && !map.isEmpty(x + dx, y + dy)) {
            return false;
         }
         int i = dy * width + dx;
         pieces[i].tx = data.textureSize * dx + offset;
         pieces[i].ty = data.textureSize * dy;
      }
   }
   return true;
}

// Update functions

void Furniture::destroy(Map &map) {
   map.removeFurniture(*this);
}

void Furniture::update(Map &map, Player &player, Vector2 mousePos, float dt) {
   FurnitureData &data = Furnit.get(id);
   if (!isValid(data, map)) {
      destroy(map);
      return;
   }

   if (data.craftingStationType != CraftingStationType::none) {
      Vector2 center = V2(x + width / 2.0f, y + height / 2.0f);
      float distance = Vector2Distance(center, player.getCenter());
      if (distance <= data.craftingRange) {
         player.craftingStationsInRange[(int)data.craftingStationType] = true;
      }
   }

   switch (data.type) {
   case FurnitureType::sapling: {
      fvalue2 += dt;
      if (fvalue2 >= fvalue1) {
         destroy(map);
         generateFurniture(x + (width - 1) / 2, y + (height - 1), map, data.saplingGrowsInto, false);
      }
   } break;
   case FurnitureType::door: {
      Rectangle doorRect = R4(x, y, width, height);
      bool previousValue = ivalue1;
      bool previousValue2 = ivalue2;

      ivalue2 = CheckCollisionRecs(doorRect, player.getBounds());
      if (previousValue2 && !ivalue2 && (!ivalue1 || !ivalue2)) {
         ivalue1 = false; // Close the door
      } else if (!previousValue2 && ivalue2 && (!ivalue1 || !ivalue2)) {
         ivalue1 = true; // Open the door
      }

      if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && CheckCollisionPointRec(mousePos, doorRect) && Vector2Distance(V2(x + width / 2.0f, y + height / 2.0f), player.getCenter()) < data.interactionRange) {
         player.placeBlock(false, 1.0f);
         ivalue1 = !ivalue1;
         ivalue2 = false;
      }

      for (int x = 0; x < width; ++x) {
         for (int i = 0; ivalue1 != previousValue && i < height; ++i) {
            pieces[i * width + x].tx = ivalue1 * width * data.textureSize;
         }
      }
   } break;
   default: break;
   }
}

bool Furniture::isValid(FurnitureData &data, const Map &map) const {
   switch (data.type) {
   case FurnitureType::tree:
      return isTreeSoilCompatible(map.getRootBlockId(x + width / 2, y + height), id);
   case FurnitureType::sapling:
      return isSuitableForPlant(map, data, false);
   case FurnitureType::walkable: case FurnitureType::nonWalkable: case FurnitureType::door:
      return isSolidUnderneath(map, data, false);
   default:
      return false;
   }
}

// Render furniture

void Furniture::preview(const Map &map) const {
   FurnitureData &data = Furnit.get(id);
   bool valid = isValid(data, map);
   float face = (flipped ? -1.0f : 1.0f);

   for (int dy = y; dy - y < height; ++dy) {
      for (int dx = x; dx - x < width; ++dx) {
         int rx = (flipped ? x + (x + width - 1) - dx : dx);
         const FurniturePiece &piece = pieces[(dy - y) * width + (rx - x)];
         if (piece.nil) {
            continue;
         }
         Color color = Fade((map.isNotSolid(dx, dy) && valid ? WHITE : RED), FURNITURE_PREVIEW_ALPHA);
         DrawTexturePro(data.texture, R4(piece.tx, piece.ty, data.textureSize * face, data.textureSize), R4(dx, dy, 1, 1), {0, 0}, 0, color);
      }
   }
}

void Furniture::render(const Rectangle &cameraBounds) const {
   FurnitureData &data = Furnit.get(id);
   float face = (flipped ? -1.0f : 1.0f);

   for (int dy = y; dy <= cameraBounds.height && dy - y < height; ++dy) {
      for (int dx = x; dx <= cameraBounds.width && dx - x < width; ++dx) {
         int rx = (flipped ? x + (x + width - 1) - dx : dx);
         const FurniturePiece &piece = pieces[(dy - y) * width + (rx - x)];
         if (dy < cameraBounds.y || dx < cameraBounds.x || piece.nil) {
            continue;
         }
         Color color = (data.type == FurnitureType::door && ivalue1 ? WALL_TINT : WHITE);
         DrawTexturePro(data.texture, R4(piece.tx, piece.ty, data.textureSize * face, data.textureSize), R4(dx, dy, 1, 1), {0, 0}, 0, color);
      }
   }
}

// Furniture generation functions

Furniture getFurniture(int x, int y, const Map &map, furnitureid_t id, bool playerFacingLeft, bool previewing) {
   FurnitureData data = Furnit.get(id);

   switch (data.type) {
   case FurnitureType::tree: {
      // Badass bamboo gets its own logic here:
      if (data.treeIsBamboo) {
         int height = randomInt(data.treeSizeMin, data.treeSizeMax);
         for (int dy = 0; dy < height; ++dy) {
            if (!map.isNotSolid(x, y - dy)) {
               height = dy + 1;
               break;
            }
         }

         if (!previewing && (height < data.treeSizeMin || !isTreeSoilCompatible(map.getRootBlockId(x, y + 1), id))) {
            return {};
         }

         Furniture bamboo;
         bamboo.init(id, x, y - height + 1, 1, height);
         for (int i = 0; i < height; ++i) {
            bamboo.pieces[i].tx = data.textureSize * randomInt(0, 2);
            bamboo.pieces[i].ty = data.textureSize * ((i != 0) + (i == height - 1));
         }
         return bamboo;
      }

      // trees are not placed by top-left but from center-bottom.
      int topHeight = (data.treeIsCactus ? 0 : data.treeTopSize.y);
      int topWidth = data.treeTopSize.x;
      int middle = topWidth / 2;

      auto fits = [&](int height) {
         for (int dy = 0; dy < height; ++dy) {
            bool inTop = (dy >= height - topHeight);
            for (int tx = (inTop ? -middle : 0); tx < (inTop ? topWidth - middle : 1); ++tx) {
               if (!map.isNotSolid(x + tx, y - dy)) {
                  return false;
               }
            }
         }
         return true;
      };

      int treeHeight = randomInt(data.treeSizeMin, data.treeSizeMax);
      while (treeHeight > data.treeSizeMin && !fits(treeHeight)) {
         treeHeight -= 1;
      }

      if (!previewing && (!fits(treeHeight) || !isTreeSoilCompatible(map.getRootBlockId(x, y + 1), id))) {
         return {};
      }
      Furniture tree;
      tree.init(id, x - middle, y - treeHeight + 1, topWidth, treeHeight);

      // place the tree top
      if (!data.treeIsCactus) {
         // Pieces are nil by default for trees
         int size = tree.width * tree.height;
         for (int i = 0; i < size; ++i) {
            tree.pieces[i].nil = true;
         }

         int topOffset = chance(50) * topWidth * data.textureSize;
         for (int dy = 0; dy < topHeight; ++dy) {
            for (int dx = 0; dx < topWidth; ++dx) {
               int i = dy * topWidth + dx;
               tree.pieces[i].tx = dx * data.textureSize + topOffset;
               tree.pieces[i].ty = dy * data.textureSize;
               tree.pieces[i].nil = false;
            }
         }
      }
      // initial cactus stub setup
      else {
         for (int dy = 0; dy < treeHeight; ++dy) {
            int middleI = dy * topWidth + middle;
            int worldY = y - treeHeight + 1 + dy;
            tree.pieces[middleI-1].nil = (dy + 1 == treeHeight || dy == 0 || !map.isNotSolid(x - 1, worldY) || chance(100 - data.treeBranchChance));
            tree.pieces[middleI+1].nil = (dy + 1 == treeHeight || dy == 0 || !map.isNotSolid(x + 1, worldY) || chance(100 - data.treeBranchChance));
         }
      }

      // place the trunk, branches and roots
      int trunkHeight = treeHeight - topHeight;
      for (int dy = 0; dy < trunkHeight; ++dy) {
         int middleI = (dy + topHeight) * topWidth + middle;
         int worldY = y - (trunkHeight - 1 - dy);

         if (data.treeIsPalm) {
            tree.pieces[middleI].tx = ((dy + 1 != trunkHeight) * 3 + randomInt(0, 2)) * data.textureSize;
            tree.pieces[middleI].ty = 3 * data.textureSize;
            tree.pieces[middleI].nil = false;
         }
         else if (data.treeIsCactus) {
            bool rightStub = (!tree.pieces[middleI+1].nil && tree.pieces[middleI + topWidth + 1].nil);
            bool leftStub = (!tree.pieces[middleI-1].nil && tree.pieces[middleI + topWidth - 1].nil);
            bool anyStub = (rightStub || leftStub);

            // a lot of clever bool logic incoming. it just works and saves long if chains. I don't recommend tinkering too much
            // with cactus or tree sprite layouts and just going with the flow here. another yucky trick is not checking nil
            // on stubs and applying tx and ty anyway since nil pieces don't check them.
            int topOffset = anyStub * (rightStub + leftStub * 2) + !anyStub * ((dy + 1 == trunkHeight) * 3 + (dy == 0) * chance(data.treeCactusFlowerChance) * (1 + chance(50)));
            int leftOffset = !anyStub * (dy == 0 || dy + 1 == trunkHeight);
            tree.pieces[middleI].tx = leftOffset * data.textureSize;
            tree.pieces[middleI].ty = topOffset * data.textureSize;

            int offsetXLeft = 2 * data.textureSize;
            int topOffsetLeft = (dy == 0 || tree.pieces[middleI - topWidth - 1].nil) + (dy + 1 == trunkHeight || tree.pieces[middleI + topWidth - 1].nil) * 2;
            tree.pieces[middleI-1].tx = offsetXLeft;
            tree.pieces[middleI-1].ty = topOffsetLeft * data.textureSize;

            int offsetXRight = 3 * data.textureSize;
            int topOffsetRight = (dy == 0 || tree.pieces[middleI - topWidth + 1].nil) + (dy + 1 == trunkHeight || tree.pieces[middleI + topWidth + 1].nil) * 2;
            tree.pieces[middleI+1].tx = offsetXRight;
            tree.pieces[middleI+1].ty = topOffsetRight * data.textureSize;
         }
         else {
            // some more clever bool logic here.
            bool isRoot = dy + 1 == trunkHeight;
            int percent = (isRoot ? data.treeRootChance : data.treeBranchChance);
            bool leftFree = map.isNotSolid(x - 1, worldY) && chance(percent) && (!isRoot || (isRoot && map.isSoil(x - 1, worldY + 1)));
            bool rightFree = map.isNotSolid(x + 1, worldY) && chance(percent) && (!isRoot || (isRoot && map.isSoil(x + 1, worldY + 1)));

            int topOffsetMiddle = topHeight + 1 + isRoot;
            int leftOffsetMiddle = (leftFree && !rightFree ? 0 : (!rightFree && !leftFree ? (isRoot ? 3 : randomInt(3, 5)) : (rightFree && !leftFree) + 1));
            tree.pieces[middleI].tx = leftOffsetMiddle * data.textureSize;
            tree.pieces[middleI].ty = topOffsetMiddle * data.textureSize;
            tree.pieces[middleI].nil = false;

            int topOffsetBranches = (topHeight + isRoot * 2) * data.textureSize;
            int leftOffsetLeftBranch = (isRoot ? 5 : randomInt(0, 2));
            int leftOffsetRightBranch = (isRoot ? 4 : randomInt(3, 5));
            tree.pieces[middleI-1].tx = leftOffsetLeftBranch * data.textureSize;
            tree.pieces[middleI-1].ty = topOffsetBranches;
            tree.pieces[middleI-1].nil = !leftFree;

            tree.pieces[middleI+1].tx = leftOffsetRightBranch * data.textureSize;
            tree.pieces[middleI+1].ty = topOffsetBranches;
            tree.pieces[middleI+1].nil = !rightFree;
         }
      }
      return tree;
   } break;
   case FurnitureType::sapling: {
      Furniture sapling;
      sapling.init(id, x - (data.furnitureSize.x - 1), y - (data.furnitureSize.y - 1), data.furnitureSize.x, data.furnitureSize.y);
      if (sapling.isSuitableForPlant(map, data, previewing) && sapling.setPlant(map, data, previewing)) {
         sapling.fvalue1 = randomFloat(data.saplingGrowSpeedMin, data.saplingGrowSpeedMax);
         return sapling;
      }
   } break;
   case FurnitureType::walkable: case FurnitureType::nonWalkable: case FurnitureType::door: {
      Furniture table;
      table.init(id, x, y, data.furnitureSize.x, data.furnitureSize.y);
      if (table.isSolidUnderneath(map, data, previewing) && table.setSimpleFurniture(map, data, playerFacingLeft, data.type == FurnitureType::walkable, previewing)) {
         return table;
      }
   } break;
   default: break;
   }
   return {};
}

void generateFurniture(int x, int y, Map &map, furnitureid_t type, bool playerFacingleft) {
   Furniture furniture = getFurniture(x, y, map, type, playerFacingleft);
   if (furniture.id != 0) {
      map.addFurniture(furniture);
   }
}

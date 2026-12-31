#include "objs/playerBehavior.hpp"
#include "objs/inventory.hpp"
#include "objs/player.hpp"
#include <SRU/assets.hpp>
#include <SRU/input.hpp>
#include <SRU/random.hpp>
#include <SRU/render.hpp>
#include <SRU/util.hpp>
#include <raymath.h>

// Some lone helper

static void findMatchingSaplings(std::vector<furnitureid_t> &matches, const Map &map, const ItemData &data, int x, int y) {
   blockid_t soil = map.getRootBlockId(x, y + 1);
   matches.clear();
   for (int i = data.seedMixStart; i < data.seedMixStart + data.seedMixCount; ++i) {
      if (isSaplingSoilCompatible(soil, SeedMixSaplings[i])) {
         matches.push_back(SeedMixSaplings[i]);
      }
   }
}

// Init

void PlayerBehavior::init() {
   waterPreviewShader = getShader("water_preview");
   waterPreviewTimeLocation = GetShaderLocation(waterPreviewShader, "time");
}

// Update

void PlayerBehavior::update(Map &map, Player &player, Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange, float dt) {
   int mouseX = mousePos.x;
   int mouseY = mousePos.y;

   bool actionPossible = map.isPositionValid(mouseX, mouseY) && Vector2Distance(mousePos, playerCenter) <= toolRange;
   player.breakingBlock = false;

   if (actionPossible && isMousePressedOutsideUI(MOUSE_BUTTON_MIDDLE)) {
      const Block &block = map.getBlock(mouseX, mouseY);
      blockid_t blockId = (block.tile == TileType::root) * block.id;
      blockid_t wallId = map.isEmpty(mouseX, mouseY) * map.getWall(mouseX, mouseY).id;
      furnitureid_t furnitureId = (block.tile == TileType::ghost) * block.id;
      liquidid_t liquidId = map.isNotSolid(mouseX, mouseY) * map.getLiquidId(mouseX, mouseY);

      inventory.pickItem(blockId, wallId, furnitureId, liquidId);
   }
   else if (actionPossible && isMouseDownOutsideUI(MOUSE_BUTTON_RIGHT) && inventory.anyItemSelected() && player.canPlaceBlock) {
      handleRightClick(map, player, inventory, mouseX, mouseY);
   }
   else if (actionPossible && isMouseDownOutsideUI(MOUSE_BUTTON_LEFT)) {
      handleLeftClick(map, player, inventory, mouseX, mouseY, dt);
   }
}

bool PlayerBehavior::handleLeftClick(Map &map, Player &player, Inventory &inventory, int x, int y, float dt) {
   const ItemData &item = (inventory.anyItemSelected() ? inventory.getSelectedItem() : ItemData{});
   player.itemTexture = inventory.getSelectedItemID();

   const Block &block = map.getBlock(x, y);
   const BlockData &blockData = Blocks.get(block.id);
   const BlockData &wallData = Blocks.get(map.getWall(x, y).id);
   const FurnitureData &furnitureData = Furnit.get(block.tile == TileType::ghost ? block.id : 0);
   ToolData tool;

   bool breakingFurniture = false;
   bool breakingBlock = false;
   bool breakingWall = false;

   if (block.tile == TileType::ghost && (item.tool.type == furnitureData.tool.type || item.tool.type == ToolType::none)) {
      breakingFurniture = true;
      tool = furnitureData.tool;
   }
   else if (block.tile == TileType::root && block.id != 0 && (item.tool.type == blockData.tool.type || item.tool.type == ToolType::none)) {
      breakingBlock = true;
      tool = blockData.tool;
   }
   else if (!BlockTypeHas(map.getWall(x, y).type, BlockType::empty) && (item.tool.type == wallData.wallTool.type || item.tool.type == ToolType::none)) {
      breakingWall = true;
      tool = wallData.wallTool;
   }
   float breakSpeed = tool.breakMultiplier;
   bool canBreak = (breakingFurniture || breakingBlock || breakingWall);
   bool optimalTool = (tool.powerRequired && item.tool.power >= tool.power) || !tool.powerRequired;

   if (!optimalTool || !canBreak || x != lastBreakingX || y != lastBreakingY || breakingFurniture != wasBreakingFurniture || breakingWall != wasBreakingWall || breakingBlock != wasBreakingBlock) {
      player.breakTime = 0.0f;
   }
   else {
      player.breakTime += (canBreak && optimalTool ? dt * item.tool.breakMultiplier : dt);
   }

   lastBreakingX = x;
   lastBreakingY = y;
   wasBreakingBlock = breakingBlock;
   wasBreakingFurniture = breakingFurniture;
   wasBreakingWall = breakingWall;
   player.breakSpeed = breakSpeed;
   player.breakingBlock = true;

   if (player.breakTime >= breakSpeed && canBreak && optimalTool) {
      if (breakingFurniture) {
         pushDropTable(inventory, furnitureData.tool.drop);
         map.furniture[block.ghostId].destroy(map);
      }
      else if (breakingWall) {
         pushDropTable(inventory, wallData.wallTool.drop);
         map.deleteWall(x, y);
      }
      else if (breakingBlock) {
         pushDropTable(inventory, blockData.tool.drop);
         map.deleteBlockWithoutDeletingLiquids(x, y);
      }
      return true;
   }

   if (player.breakTime >= breakSpeed) {
      player.breakTime = 0.0f;
   }
   return false;
}

bool PlayerBehavior::handleRightClick(Map &map, Player &player, Inventory &inventory, int x, int y) {
   const ItemData &data = inventory.getSelectedItem();
   player.itemTexture = inventory.getSelectedItemID();
   player.placeBlock(); 

   if (data.action == ItemActionType::placeBlock && map.isNotSolid(x, y) && map.blockNear(x, y)) {
      map.setBlock(x, y, data.block);
      inventory.useSelectedItem();
      return true;
   }
   else if (data.action == ItemActionType::placeWall && map.isWall(x, y, BlockType::empty) && map.blockNear(x, y)) {
      map.setWall(x, y, data.wall);
      inventory.useSelectedItem();
      return true;
   }
   else if (data.action == ItemActionType::placeFurniture || data.action == ItemActionType::seedMix) {
      furnitureid_t id = (data.action == ItemActionType::seedMix ? seedMixPick : data.furniture);
      Furniture furniture = getFurniture(x, y, map, id, player.flipX);

      if (furniture.id != 0) {
         map.addFurniture(furniture);
         inventory.useSelectedItem();
         seedMixPick = 0;
         return true;
      }
   }
   else if (data.action == ItemActionType::placeLiquid && (map.getBlock(x, y).tile != TileType::root || map.isEmpty(x, y))) {
      map.setLiquid(x, y, data.liquid, MAX_LIQUID_LAYERS);
      inventory.useSelectedItem();
      return true;
   }
   else if (data.action == ItemActionType::bucket && map.isAnyLiquid(x, y) && map.getLiquidHeight(x, y) == MAX_LIQUID_LAYERS) {
      // Do not give any room here for liquid height threshold or else people will dupe.
      liquidid_t liquid = map.getLiquidId(x, y);

      // Don't feel like creating a whole map just for a single item. So we do this
      // instead. Documented in liquids.txt
      std::string name = Liquids.getName(liquid) + "_bucket";
      if (Items.isNameValid(name)) {
         map.setLiquid(x, y, 0, 0);
         inventory.useSelectedItem();
         Item item = {1, Items.getID(name)};
         inventory.placeItemOrDrop(item);
         return true;
      }
   }
   return false;
}

void PlayerBehavior::pushDropTable(Inventory &inventory, droptableid_t id) {
   DropTable &table = DropTables.get(id);
   for (Drop &drop: table.drops) {
      if (drop.dropChance == 1.0f || chancePrecise(drop.dropChance)) {
         Item item {randomInt(drop.dropMin, drop.dropMax), drop.item};
         inventory.placeItemOrDrop(item);
      }
   }
}

// Render

void PlayerBehavior::renderPreview(Map &map, Player &player, Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange) {
   if (inventory.anyItemSelected() && Vector2Distance(mousePos, playerCenter) <= toolRange) {
      ItemData &data = inventory.getSelectedItem();
      int mouseX = mousePos.x;
      int mouseY = mousePos.y;

      if (data.action == ItemActionType::placeBlock) {
         Color tint = (map.isNotSolid(mouseX, mouseY) && map.blockNear(mouseX, mouseY) ? WHITE : RED);
         Texture texture = (BlockTypeHas(Blocks.get(data.block).attributes, BlockType::torch) ? data.texture : Blocks.get(data.block).texture);
         drawTexture(texture, V2(mouseX, mouseY), {1.0f, 1.0f}, TOP_LEFT, Fade(tint, FURNITURE_PREVIEW_ALPHA));
      }
      else if (data.action == ItemActionType::placeWall && map.isWall(mouseX, mouseY, BlockType::empty)) {
         Color tint = (map.isNotSolid(mouseX, mouseY) && map.blockNear(mouseX, mouseY) ? WALL_TINT : MAROON);
         drawTexture(Blocks.get(data.wall).texture, V2(mouseX, mouseY), {1.0f, 1.0f}, TOP_LEFT, Fade(tint, FURNITURE_PREVIEW_ALPHA));
      }
      else if (data.action == ItemActionType::placeFurniture || data.action == ItemActionType::seedMix) {
         furnitureid_t id = data.furniture;
         if (data.action == ItemActionType::seedMix && data.seedMixCount > 0) {
            findMatchingSaplings(matchingSaplings, map, data, mouseX, mouseY);
            id = SeedMixSaplings[data.seedMixStart];
            if (!matchingSaplings.empty()) {
               if (std::find(matchingSaplings.begin(), matchingSaplings.end(), seedMixPick) == matchingSaplings.end()) {
                  seedMixPick = randomElement(matchingSaplings);
               }
               id = seedMixPick;
            }
         }

         int belowY = mouseY + previewOffsetY + furniturePreview.height;
         blockid_t below = (map.isPositionValid(mouseX, belowY) ? map.getBlock(mouseX, belowY).id : 0);

         if (furniturePreview.id != id || oldBlockBelowPreview != below || flippedPreviewX != player.flipX) {
            furniturePreview = getFurniture(mouseX, mouseY, map, id, player.flipX, true);
            previewOffsetX = furniturePreview.x - mouseX;
            previewOffsetY = furniturePreview.y - mouseY;
         }
         flippedPreviewX = player.flipX;
         oldBlockBelowPreview = below;

         furniturePreview.x = mouseX + previewOffsetX;
         furniturePreview.y = mouseY + previewOffsetY;
         furniturePreview.preview(map);
      }
      else if (data.action == ItemActionType::placeLiquid) {
         Color tint = (map.getBlock(mouseX, mouseY).tile != TileType::root || map.isEmpty(mouseX, mouseY) ? WHITE : RED);
         float time = GetTime();

         SetShaderValue(waterPreviewShader, waterPreviewTimeLocation, &time, SHADER_UNIFORM_FLOAT);
         BeginShaderMode(waterPreviewShader);
         drawTexture(Liquids.get(data.liquid).texture, V2(mouseX, mouseY), {1.0f, 1.0f}, TOP_LEFT, Fade(tint, FURNITURE_PREVIEW_ALPHA));
         EndShaderMode();
      }
   }
}

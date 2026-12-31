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
      const ItemData &data = inventory.getSelectedItem();
      player.itemTexture = inventory.getSelectedItemID();
      player.placeBlock(); 

      if (data.action == ItemActionType::placeBlock && map.isNotSolid(mouseX, mouseY) && map.blockNear(mouseX, mouseY)) {
         map.setBlock(mouseX, mouseY, data.block);
         inventory.useSelectedItem();
      }
      else if (data.action == ItemActionType::placeWall && map.isWall(mouseX, mouseY, BlockType::empty) && map.blockNear(mouseX, mouseY)) {
         map.setWall(mouseX, mouseY, data.wall);
         inventory.useSelectedItem();
      }
      else if (data.action == ItemActionType::placeFurniture || data.action == ItemActionType::seedMix) {
         furnitureid_t id = (data.action == ItemActionType::seedMix ? seedMixPick : data.furniture);
         Furniture furniture = getFurniture(mouseX, mouseY, map, id, player.flipX);

         if (furniture.id != 0) {
            map.addFurniture(furniture);
            inventory.useSelectedItem();
            seedMixPick = 0;
         }
      }
      else if (data.action == ItemActionType::placeLiquid && (map.getBlock(mouseX, mouseY).tile != TileType::root || map.isEmpty(mouseX, mouseY))) {
         map.setLiquid(mouseX, mouseY, data.liquid, MAX_LIQUID_LAYERS);
         inventory.useSelectedItem();
      }
      else if (data.action == ItemActionType::bucket && map.isAnyLiquid(mouseX, mouseY) && map.getLiquidHeight(mouseX, mouseY) == MAX_LIQUID_LAYERS) {
         // Do not give any room here for liquid height threshold or else people will dupe.
         liquidid_t liquid = map.getLiquidId(mouseX, mouseY);

         // Don't feel like creating a whole map just for a single item. So we do this
         // instead. Documented in liquids.txt
         std::string name = Liquids.getName(liquid) + "_bucket";
         if (Items.isNameValid(name)) {
            map.setLiquid(mouseX, mouseY, 0, 0);
            inventory.useSelectedItem();
            Item item = {1, Items.getID(name)};
            inventory.placeItemOrDrop(item);
         }
      }
   }
   else if (actionPossible && isMouseDownOutsideUI(MOUSE_BUTTON_LEFT)) {
      const ItemData &item = (inventory.anyItemSelected() ? inventory.getSelectedItem() : ItemData{});
      player.itemTexture = inventory.getSelectedItemID();

      const Block &block = map.getBlock(mouseX, mouseY);
      bool breakingFurniture = (block.tile == TileType::ghost);
      bool breakingWall = (!breakingFurniture && map.isNotSolid(mouseX, mouseY) && map.getWall(mouseX, mouseY).id != 0);
      float breakSpeed = 0.0f;
      bool canBreak = false, optimalTool = false;

      if (breakingFurniture) {
         const FurnitureData &data = Furnit.get(block.id);
         breakSpeed = data.tool.breakMultiplier;
         canBreak = (item.tool.type == data.tool.type || item.tool.type == ToolType::none);
         optimalTool = (data.tool.powerRequired && item.tool.power >= data.tool.power) || !data.tool.powerRequired;
      }
      else if (breakingWall) {
         const BlockData &data = Blocks.get(map.getWall(mouseX, mouseY).id);
         breakSpeed = data.wallTool.breakMultiplier;
         canBreak = (item.tool.type == data.wallTool.type || item.tool.type == ToolType::none);
         optimalTool = (data.wallTool.powerRequired && item.tool.power >= data.wallTool.power) || !data.wallTool.powerRequired;
      }
      else {
         const BlockData &data = Blocks.get(block.id);
         breakSpeed = data.tool.breakMultiplier;
         canBreak = (item.tool.type == data.tool.type || item.tool.type == ToolType::none);
         optimalTool = (data.tool.powerRequired && item.tool.power >= data.tool.power) || !data.tool.powerRequired;
      }

      if (!optimalTool || !canBreak || mouseX != player.lastBreakingX || mouseY != player.lastBreakingY || breakingFurniture != player.breakingFurniture || breakingWall != player.breakingWall) {
         player.breakTime = 0.0f;
      }
      else {
         player.breakTime += (canBreak && optimalTool ? dt * item.tool.breakMultiplier : dt);
      }

      player.breakSpeed = breakSpeed;
      player.lastBreakingX = mouseX;
      player.lastBreakingY = mouseY;
      player.breakingFurniture = breakingFurniture;
      player.breakingWall = breakingWall;
      player.breakingBlock = true;

      if (player.breakTime >= breakSpeed && canBreak && optimalTool) {
         if (breakingFurniture) {
            pushDropTable(inventory, Furnit.get(block.id).tool.drop);
            map.furniture[block.ghostId].destroy(map);
         }
         else if (breakingWall) {
            pushDropTable(inventory, Blocks.get(map.getWall(mouseX, mouseY).id).wallTool.drop);
            map.deleteWall(mouseX, mouseY);
         }
         else {
            pushDropTable(inventory, Blocks.get(block.id).tool.drop);
            map.deleteBlockWithoutDeletingLiquids(mouseX, mouseY);
         }
      }

      if (player.breakTime >= breakSpeed) {
         player.breakTime = 0.0f;
      }
   }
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

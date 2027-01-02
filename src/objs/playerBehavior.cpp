#include "objs/playerBehavior.hpp"
#include "objs/inventory.hpp"
#include "objs/player.hpp"
#include <SRU/assets.hpp>
#include <SRU/input.hpp>
#include <SRU/random.hpp>
#include <SRU/render.hpp>
#include <SRU/util.hpp>
#include <raymath.h>

// Helper functions

static void findMatchingSaplings(std::vector<furnitureid_t> &matches, const Map &map, const ItemData &data, int x, int y) {
   blockid_t soil = map.getRootBlockId(x, y + 1);
   matches.clear();
   for (int i = data.seedMixStart; i < data.seedMixStart + data.seedMixCount; ++i) {
      if (isSaplingSoilCompatible(soil, SeedMixSaplings[i])) {
         matches.push_back(SeedMixSaplings[i]);
      }
   }
}

static ToolData findBestTool(const Inventory &inventory, const ToolData &target) {
   // 1 if hands are enough, else 0
   ToolData best {.breakMultiplier = (!target.powerRequired || target.power <= 0 ? 1.0f : 0.0f)};

   for (int i = 0; i < REAL_INVENTORY_SLOTS; ++i) {
      if (inventory.items[i].id == 0) {
         continue;
      }

      const ToolData &tool = Items.get(inventory.items[i].id).tool;
      if (tool.type == target.type && (!target.powerRequired || tool.power >= target.power) && tool.breakMultiplier > best.breakMultiplier) {
         best = tool;
      }
   }
   return best;
}

static ToolData getTargetToolData(const Map &map, BreakTarget target, int x, int y) {
   switch (target) {
   case BreakTarget::furniture: return Furnit.get(map.getBlock(x, y).id).tool;
   case BreakTarget::block:     return Blocks.get(map.getBlock(x, y).id).tool;
   case BreakTarget::wall:      return Blocks.get(map.getWall(x, y).id).wallTool;
   default: return {};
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
      handleRightClick(map, player, inventory, mouseX, mouseY, dt);
   }
   else if (actionPossible && isMouseDownOutsideUI(MOUSE_BUTTON_LEFT)) {
      handleLeftClick(map, player, inventory, mouseX, mouseY, dt);
   }
}

bool PlayerBehavior::handleLeftClick(Map &map, Player &player, Inventory &inventory, int x, int y, float dt) {
   const ItemData &item = (inventory.anyItemSelected() ? inventory.getSelectedItem() : ItemData{});
   player.itemTexture = inventory.getSelectedItemID();

   const Block &block = map.getBlock(x, y);
   BreakTarget target = BreakTarget::none;

   if (block.tile == TileType::ghost && (item.tool.type == ToolType::none || item.tool.type == getTargetToolData(map, BreakTarget::furniture, x, y).type)) {
      target = BreakTarget::furniture;
   }
   else if (block.tile == TileType::root && block.id != 0 && (item.tool.type == ToolType::none || item.tool.type == getTargetToolData(map, BreakTarget::block, x, y).type)) {
      target = BreakTarget::block;
   }
   else if (!map.isWall(x, y, BlockType::empty) && (item.tool.type == ToolType::none || item.tool.type == getTargetToolData(map, BreakTarget::wall, x, y).type)) {
      target = BreakTarget::wall;
   }
   return breakTile(map, player, inventory, item.tool, target, x, y, dt);
}

bool PlayerBehavior::handleRightClick(Map &map, Player &player, Inventory &inventory, int x, int y, float dt) {
   const ItemData &data = inventory.getSelectedItem();
   player.itemTexture = inventory.getSelectedItemID();

   BreakTarget obstruction = BreakTarget::none;
   if (data.action == ItemActionType::placeBlock) {
      const Block &block = map.getBlock(x, y);
      if (block.tile == TileType::ghost) {
         obstruction = BreakTarget::furniture;
      }
      else if (block.id != 0 && block.id != data.block) {
         obstruction = BreakTarget::block;
      }
   }
   else if (data.action == ItemActionType::placeWall) {
      blockid_t wall = map.getWall(x, y).id;
      if (wall != 0 && wall != data.wall) {
         obstruction = BreakTarget::wall;
      }
   }

   if (obstruction != BreakTarget::none) {
      ToolData tool = findBestTool(inventory, getTargetToolData(map, obstruction, x, y));
      if (!breakTile(map, player, inventory, tool, obstruction, x, y, dt)) {
         return false;
      }
   }
   const float toolBreakMultiplier = (1.0f / (player.blockPlacementSpeed == 0.0f ? 1.0f : player.blockPlacementSpeed)) * 0.2f;
   player.placeBlock(data.action == ItemActionType::placeWall, toolBreakMultiplier);

   if (data.action == ItemActionType::placeBlock && map.isNotSolid(x, y) && (obstruction != BreakTarget::none || map.blockNear(x, y))) {
      map.setBlock(x, y, data.block);
      inventory.useSelectedItem();
      return true;
   }
   else if (data.action == ItemActionType::placeWall && map.isWall(x, y, BlockType::empty) && (obstruction != BreakTarget::none || map.blockNear(x, y))) {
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

bool PlayerBehavior::breakTile(Map &map, Player &player, Inventory &inventory, const ToolData &item, BreakTarget target, int x, int y, float dt) {
   ToolData tool = getTargetToolData(map, target, x, y);
   float breakSpeed = tool.breakMultiplier;
   bool canBreak = (target != BreakTarget::none);
   bool optimalTool = (tool.powerRequired && item.power >= tool.power) || !tool.powerRequired;

   if (!optimalTool || !canBreak || x != lastBreakingX || y != lastBreakingY || target != lastBreakTarget) {
      player.breakTime = 0.0f;
   }
   else {
      player.breakTime += dt * item.breakMultiplier;
   }

   lastBreakingX = x;
   lastBreakingY = y;
   lastBreakTarget = target;
   player.breakSpeed = breakSpeed;
   player.breakingBlock = true;
   player.toolBreakMultiplier = item.breakMultiplier;

   if (player.breakTime >= breakSpeed && canBreak && optimalTool) {
      pushDropTable(inventory, tool);
      player.breakTime = 0.0f;

      if (target == BreakTarget::furniture) {
         map.furniture[map.getBlock(x, y).ghostId].destroy(map);
      }
      else if (target == BreakTarget::wall) {
         map.deleteWall(x, y);
      }
      else {
         map.deleteBlockWithoutDeletingLiquids(x, y);
      }
      return true;
   }

   if (player.breakTime >= breakSpeed) {
      player.breakTime = 0.0f;
   }
   return false;
}

void PlayerBehavior::pushDropTable(Inventory &inventory, const ToolData &tool) {
   if (tool.drop != 0) {
      Item item {1, tool.drop};
      inventory.placeItemOrDrop(item);
   }

   if (tool.dropTableCount <= 0) {
      return;
   }

   for (int i = tool.dropTableStart; i < tool.dropTableStart + tool.dropTableCount; ++i) {
      const Drop &drop = DropTables[i];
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

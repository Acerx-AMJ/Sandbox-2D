#include "objs/item.hpp"
#include "SRU/util.hpp"
#include "SRU/render.hpp"
#include "objs/map.hpp"
#include <raylib.h>
#include <raymath.h>
#include <cmath>
#include <unordered_map>

// constants

constexpr int droppedItemLifetime      = 60.0f * 15.0f;
constexpr float droppedItemFloatSpeed  = 1.5f;
constexpr float droppedItemFloatHeight = 0.25f;
constexpr Vector2 droppedItemSize      = {0.8f, 0.8f};

// do not add 'tool' to this map. That is an automatically assigned action
static const std::unordered_map<std::string, ItemActionType> itemActionTypeStrings {{
   {"none", ItemActionType::none}, {"place_block", ItemActionType::placeBlock}, {"place_wall", ItemActionType::placeWall},
   {"place_furniture", ItemActionType::placeFurniture}, {"place_liquid", ItemActionType::placeLiquid}
}};

static const std::unordered_map<std::string, ToolType> toolTypeStrings {{
   {"pickaxe", ToolType::pickaxe}, {"axe", ToolType::axe}, {"hammer", ToolType::hammer}
}};

static const std::unordered_map<std::string, CraftingStationType> craftingStationTypeStrings {{
   {"none", CraftingStationType::none}, {"workbench", CraftingStationType::workbench},
   {"furnace", CraftingStationType::furnace}, {"anvil", CraftingStationType::anvil},
   {"sawmill", CraftingStationType::sawmill}
}};

// registries

Registry<ItemData, itemid_t> Items;
Registry<DropTable, droptableid_t> DropTables;
Registry<RecipeData, recipeid_t> Recipes;
size_t MaterialCount = 0;

const ToolType *getToolTypeFromString(const std::string &type) {
   if (auto it = toolTypeStrings.find(type); it != toolTypeStrings.end()) {
      return &it->second;
   }
   return nullptr;
}

const ItemActionType *getItemActionTypeFromString(const std::string &action) {
   if (auto it = itemActionTypeStrings.find(action); it != itemActionTypeStrings.end()) {
      return &it->second;
   }
   return nullptr;
}

const CraftingStationType *getCraftingStationTypeFromString(const std::string &type) {
   if (auto it = craftingStationTypeStrings.find(type); it != craftingStationTypeStrings.end()) {
      return &it->second;
   }
   return nullptr;
}

Vector2 getItemSize(itemid_t id, Vector2 size) {
   Texture &texture = Items.get(id).texture;
   float ratioX = fminf(1.0f, (float)texture.width / texture.height);
   float ratioY = fminf(1.0f, (float)texture.height / texture.width);
   return size * V2(ratioX, ratioY);
}

// dropped items

DroppedItem::DroppedItem(int count, itemid_t id, float lifetime, int tileX, int tileY)
   : count(count), id(id), lifetime(lifetime), tileX(tileX), tileY(tileY) {}

DroppedItem::DroppedItem(Item &item, int tileX, int tileY)
   : count(item.count), id(item.id), lifetime(0.0f), tileX(tileX), tileY(tileY) {}

void DroppedItem::update(const Rectangle &cameraBounds, float dt) {
   lifetime += dt;
   inBounds = (tileX >= cameraBounds.x && tileX <= cameraBounds.width && tileY >= cameraBounds.y && tileY <= cameraBounds.height);

   if (lifetime >= droppedItemLifetime) {
      flagForDeletion = true;
   }
}

void DroppedItem::render() const {
   if (!inBounds) {
      return;
   }

   const ItemData &data = Items.get(id);
   float offsetY = std::sin(lifetime * droppedItemFloatSpeed) * droppedItemFloatHeight;
   Vector2 position = V2(tileX, tileY - offsetY);
   Vector2 size = getItemSize(id, droppedItemSize);
   Color tint = (data.action == ItemActionType::placeWall && data.wall != 0 ? wallTint : WHITE);
   drawTexture(data.texture, position, size, TOP_LEFT, tint);

   if (count > 1) {
      Vector2 textPosition = position + V2(0.0f, 0.7f);
      drawText("andy", textPosition, TextFormat("%d", count), 0.75f);
   }
}

Rectangle DroppedItem::getBounds() const {
   return {(float)tileX, (float)tileY, 1.0f, 1.0f};
}

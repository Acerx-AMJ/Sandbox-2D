#include "objs/item.hpp"
#include "SRU/util.hpp"
#include "SRU/render.hpp"
#include "mngr/data.hpp"
#include "objs/map.hpp"
#include <raylib.h>
#include <raymath.h>
#include <cmath>

// Constants

constexpr static int DROPPED_ITEM_LIFETIME = 60.0f * 15.0f;
constexpr static float DROPPED_ITEM_FLOAT_SPEED = 1.5f;
constexpr static float DROPPED_ITEM_FLOAT_HEIGHT = 0.25f;
constexpr static Vector2 DROPPED_ITEM_SIZE = {0.8f, 0.8f};

// do not add 'tool' to this map. That is an automatically assigned action
const std::unordered_map<std::string, ItemActionType> ItemActionTypes {{
   {"none", ItemActionType::none}, {"place_block", ItemActionType::placeBlock}, {"place_wall", ItemActionType::placeWall},
   {"place_furniture", ItemActionType::placeFurniture}, {"place_liquid", ItemActionType::placeLiquid},
   {"seed_mix", ItemActionType::seedMix}, {"bucket", ItemActionType::bucket}
}};

const std::unordered_map<std::string, ToolType> ToolTypes {{
   {"pickaxe", ToolType::pickaxe}, {"axe", ToolType::axe}, {"hammer", ToolType::hammer}
}};

const std::unordered_map<std::string, CraftingStationType> CraftingStationTypes {{
   {"none", CraftingStationType::none}, {"workbench", CraftingStationType::workbench},
   {"furnace", CraftingStationType::furnace}, {"anvil", CraftingStationType::anvil},
   {"sawmill", CraftingStationType::sawmill}
}};

// Registries

Registry<ItemData, itemid_t> Items;
Registry<DropTable, droptableid_t> DropTables;
Registry<RecipeData, recipeid_t> Recipes;
std::vector<furnitureid_t> SeedMixSaplings;
size_t MaterialCount = 0;

// Get item size

Vector2 getItemSize(itemid_t id, Vector2 size) {
   Texture &texture = Items.get(id).texture;
   float ratioX = fminf(1.0f, (float)texture.width / texture.height);
   float ratioY = fminf(1.0f, (float)texture.height / texture.width);
   return size * V2(ratioX, ratioY);
}

// Dropped items

DroppedItem::DroppedItem(int count, itemid_t id, float lifetime, int tileX, int tileY)
   : count(count), id(id), lifetime(lifetime), tileX(tileX), tileY(tileY) {}

DroppedItem::DroppedItem(Item &item, int tileX, int tileY)
   : count(item.count), id(item.id), lifetime(0.0f), tileX(tileX), tileY(tileY) {}

void DroppedItem::update(const Rectangle &cameraBounds, float dt) {
   lifetime += dt;
   inBounds = (tileX >= cameraBounds.x && tileX <= cameraBounds.width && tileY >= cameraBounds.y && tileY <= cameraBounds.height);

   if (lifetime >= DROPPED_ITEM_LIFETIME) {
      flagForDeletion = true;
   }
}

void DroppedItem::render() const {
   if (!inBounds) {
      return;
   }

   const ItemData &data = Items.get(id);
   float offsetY = std::sin(lifetime * DROPPED_ITEM_FLOAT_SPEED) * DROPPED_ITEM_FLOAT_HEIGHT;
   Vector2 position = V2(tileX, tileY - offsetY);
   Vector2 size = getItemSize(id, DROPPED_ITEM_SIZE);
   Color tint = (data.action == ItemActionType::placeWall && data.wall != 0 ? WALL_TINT : WHITE);
   drawTexture(data.texture, position, size, TOP_LEFT, tint);

   if (count > 1) {
      Vector2 textPosition = position + V2(0.0f, 0.7f);
      drawText(ChewyFont, textPosition, TextFormat("%d", count), 0.75f);
   }
}

Rectangle DroppedItem::getBounds() const {
   return R4(V2(tileX, tileY), getItemSize(id, DROPPED_ITEM_SIZE));
}

#pragma once
#include "mngr/registry.hpp"
#include <raylib.h>
#include <string>
#include <vector>

// item data

enum class ItemActionType: unsigned char {
   none,
   placeBlock,
   placeWall,
   placeFurniture,
   placeLiquid,
   tool
};

enum class ToolType: unsigned char {
   none,
   pickaxe,
   axe,
   hammer,
};

struct ToolData {
   droptableid_t drop = 0;
   ToolType type = ToolType::none;
   bool powerRequired = false;
   int power = 0;
   float breakMultiplier = 0.0f;
};

struct ItemData {
   ToolData tool {.breakMultiplier = 1.0f};
   Texture texture {0};
   blockid_t block = 0;
   blockid_t wall = 0;
   furnitureid_t furniture = 0;
   liquidid_t liquid = 0;
   ItemActionType action = ItemActionType::none;
   bool isMaterial = false;
   int stackSize = 9999;
   float actionSizeMultiplier = 1.0f;
};

// drop data

struct Drop {
   Drop(itemid_t item, float dropChance, int dropMin, int dropMax)
      : item(item), dropChance(dropChance), dropMin(dropMin), dropMax(dropMax) {}

   itemid_t item = 0;
   float dropChance = 1.0f;
   int dropMin = 1;
   int dropMax = 1;
};

struct DropTable {
   std::vector<Drop> drops;
};

// recipes

enum class CraftingStationType: unsigned char {
   none,
   workbench,
   furnace,
   anvil,
   sawmill,
   count
};

struct RecipeInput {
   itemid_t item = 0;
   int count = 1;
};

struct RecipeData {
   CraftingStationType station = CraftingStationType::none;
   std::vector<RecipeInput> inputs;
   itemid_t result = 0;
   int count = 1;
};

// registries

extern Registry<ItemData, itemid_t> Items;
extern Registry<DropTable, droptableid_t> DropTables;
extern Registry<RecipeData, recipeid_t> Recipes;
extern size_t MaterialCount;

const ToolType *getToolTypeFromString(const std::string &type);
const ItemActionType *getItemActionTypeFromString(const std::string &action);
const CraftingStationType *getCraftingStationTypeFromString(const std::string &type);
Vector2 getItemSize(itemid_t id, Vector2 size);

// items

struct Item {
   int count = 0;
   itemid_t id = 0;
   bool favorite = false;
};

struct SelectedItem {
   Item item {};
   int lastSelection = 0;
   bool selected = false;
   bool swapable = true;
};

struct DroppedItem {
   int count = 0;
   itemid_t id = 0;
   float lifetime = 0.0f;
   int tileX = 0;
   int tileY = 0;

   bool inBounds = false;
   bool flagForDeletion = false;

   DroppedItem() = default;
   DroppedItem(int count, itemid_t id, float lifetime, int tileX, int tileY);
   DroppedItem(Item &item, int tileX, int tileY);

   void update(const Rectangle &cameraBounds, float dt);
   void render() const;

   Rectangle getBounds() const;
};

// recipe data things

struct RecipeItemPosition {
   int index;
   int count;
};

struct RecipeItemData {
   std::vector<RecipeItemPosition> indexes;
   int count = 0;
};

struct DisplayRecipe {
   recipeid_t recipe;
   int count;
};

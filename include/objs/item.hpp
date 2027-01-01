#pragma once
#include "mngr/registry.hpp"
#include <raylib.h>
#include <vector>

// Enumerations

enum class ItemActionType: unsigned char {
   none,
   placeBlock,
   placeWall,
   placeFurniture,
   placeLiquid,
   tool,
   seedMix,
   bucket,
};

enum class ToolType: unsigned char {
   none,
   pickaxe,
   axe,
   hammer,
};

enum class CraftingStationType: unsigned char {
   none,
   workbench,
   furnace,
   anvil,
   sawmill,
   count
};

extern const std::unordered_map<std::string, ItemActionType> ItemActionTypes;
extern const std::unordered_map<std::string, ToolType> ToolTypes;
extern const std::unordered_map<std::string, CraftingStationType> CraftingStationTypes;

// Item data

struct ToolData {
   int dropTableStart = 0; // Drop table and drop are two different things. Drop is 100% guaranteed
   int dropTableCount = 0; // single item whereas drop table contains multiple items with their own
   itemid_t drop = 0;      // chances and amounts.
   ToolType type = ToolType::none;
   bool powerRequired = false;
   int power = 0;
   float breakMultiplier = 0.0f;
};

struct ItemData {
   Texture texture {0};
   ToolData tool {.breakMultiplier = 1.0f};
   ItemActionType action = ItemActionType::none;
   float actionSizeMultiplier = 1.0f;
   blockid_t block = 0;
   blockid_t wall = 0;
   furnitureid_t furniture = 0;
   liquidid_t liquid = 0;
   int stackSize = 9999;
   bool isMaterial = false;
   bool infiniteUses = false;
   itemid_t giveOnUse = 0;
   int giveOnUseCount = 1;
   int seedMixStart = 0;
   int seedMixCount = 0;
};

struct Item {
   int count = 0;
   itemid_t id = 0;
   bool favorite = false;
};

struct SelectedItem {
   Item item {};
   int lastSelection = 0;
   bool selected = false;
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

Vector2 getItemSize(itemid_t id, Vector2 size);

// Drop table data

struct Drop {
   Drop(itemid_t item, float dropChance, int dropMin, int dropMax)
      : item(item), dropChance(dropChance), dropMin(dropMin), dropMax(dropMax) {}

   itemid_t item = 0;
   float dropChance = 1.0f;
   int dropMin = 1;
   int dropMax = 1;
};

// Recipe data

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

// Registries

extern Registry<ItemData, itemid_t> Items;
extern Registry<RecipeData, recipeid_t> Recipes;
extern std::vector<furnitureid_t> SeedMixSaplings;
extern std::vector<Drop> DropTables;
extern size_t MaterialCount;

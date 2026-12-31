#pragma once
#include "objs/item.hpp"
#include <vector>

// Constants

constexpr inline int INVENTORY_WIDTH = 10;
constexpr inline int INVENTORY_HEIGHT = 4;
constexpr inline int ITEM_MENU_WIDTH = 15;
constexpr inline int ITEM_MENU_HEIGHT = 10;
constexpr inline int CRAFTING_SLOTS = 5; // don't change
constexpr inline int MAX_CRAFTING_INPUTS = 5;

constexpr inline int INVENTORY_SLOTS = INVENTORY_WIDTH * INVENTORY_HEIGHT + 1; // trash included
constexpr inline int REAL_INVENTORY_SLOTS = INVENTORY_SLOTS - 1; // trash excluded
constexpr inline int TRASH_SLOT = INVENTORY_SLOTS - 1;

// Inventory

struct Inventory {
   Inventory();

   // Update
   
   void update(float dt, const std::vector<char> &nearStations, bool canSwitchOnScroll);
   void toggleInventoryOpen();
   void switchOnKeyPress(int key, int hotbarX);
   void switchOnMouseWheel();
   void updateMouseDown(float dt);

   // Recipe functions

   Item attemptToCraft(const std::vector<char> &nearStations, recipeid_t recipe, int craftCount);
   void constructCraftableRecipes(const std::vector<char> &nearStations);
   void constructRecipeData();

   // Item functions

   void discardSelection();
   void placeItemOrDrop(Item &item);
   void dropItem(Item &item);
   bool placeItem(Item &item);
   int addItemCount(Item &item1, Item &item2);
   void pickItem(blockid_t blockId, blockid_t wallId, furnitureid_t furnitureId, liquidid_t liquidId);

   bool anyItemSelected();
   ItemData &getSelectedItem();
   size_t getSelectedItemID();
   void useSelectedItem();

   // Frame functions

   Texture getFrameTexture(int i);
   Color getItemColor(itemid_t id);

   // Render
   
   void renderFrame(float fontSize, Vector2 position, Vector2 size, Item item, int i, bool externalSlot);
   void render();

   // Members

   std::unordered_map<itemid_t, RecipeItemData> recipeData;
   std::unordered_map<recipeid_t, RecipeItemPosition> craftableRecipes;
   std::vector<DisplayRecipe> displayRecipes;
   std::vector<char> lastNearStations;
   std::vector<Item> pendingDrops;

   Item items[INVENTORY_SLOTS];
   SelectedItem selection;
   recipeid_t lastRecipe = 0;
   int selected = 0;
   int selectedRecipe = 0;
   bool open = false;
   bool wasOpen = false;
   bool changed = false;

   bool craftLock = false;
   bool mouseInValidPosition = false;
   bool mouseDown = false;
   float mouseTimer = 0.0f;
   float mouseInterval = 0.0f;

   bool isCreativeEnabled = false;
   bool creativeMenuOpen = false;
   bool craftingMenuOpen = false;
   bool mouseOnCraftingMenu = false;
   int lastCreativeSelected = -1;
   int creativeMenuPage = 0;

   Texture frame, frameSelected, frameTrash, frameFavorite, frameFavoriteSelected,
           craftingMenuIcon, creativeModeIcon;
};

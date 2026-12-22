#pragma once
#include "objs/item.hpp"
#include <vector>

constexpr inline int inventoryWidth = 10;
constexpr inline int inventoryHeight = 4;
constexpr inline int craftingSlots = 5; // don't change
constexpr inline int maxCraftingInputs = 5;

constexpr inline int inventorySlots = inventoryWidth * inventoryHeight + 1; // trash included
constexpr inline int realInventorySlots = inventorySlots - 1; // trash excluded
constexpr inline int trashSlot = inventorySlots - 1;

struct Inventory {
   Inventory();

   // update
   
   void update(float dt, const std::vector<char> &nearStations, bool canSwitchOnScroll);
   void toggleInventoryOpen();
   void switchOnKeyPress(int key, int hotbarX);
   void switchOnMouseWheel();
   void updateMouseDown(float dt);

   // recipe functions

   Item attemptToCraft(const std::vector<char> &nearStations, recipeid_t recipe, int craftCount);
   void constructCraftableRecipes(const std::vector<char> &nearStations);
   void constructRecipeData();

   // item functions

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

   // frame functions

   Texture getFrameTexture(int i);
   Color getItemColor(itemid_t id);

   // render
   
   void renderFrame(float fontSize, Vector2 position, Vector2 size, Item item, int i, bool externalSlot);
   void render();

   // members

   std::unordered_map<itemid_t, RecipeItemData> recipeData;
   std::unordered_map<recipeid_t, RecipeItemPosition> craftableRecipes;
   std::vector<DisplayRecipe> displayRecipes;
   std::vector<char> lastNearStations;
   std::vector<Item> pendingDrops;

   Item items[inventorySlots];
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

   // assets

   Font font;
   Texture frame, frameSelected, frameTrash, frameFavorite, frameFavoriteSelected;
};

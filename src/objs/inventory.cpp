#include "SRU/util.hpp"
#include "objs/inventory.hpp"
#include "mngr/data.hpp"
#include "objs/map.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/input.hpp"
#include "SRU/render.hpp"
#include "SRU/text.hpp"
#include <raymath.h>
#include <algorithm>

// Constants

constexpr static Vector2 INVENTORY_GRID_POSITION = {0.01f, 0.01f};
constexpr static Vector2 INVENTORY_GRID_SIZE = {0.35f * (INVENTORY_WIDTH / float(INVENTORY_HEIGHT + 1)), 0.35f};
constexpr static Vector2 CRAFTING_GRID_POSITION = {0.01f, 0.4f};
constexpr static Vector2 CRAFTING_GRID_SIZE = {0.07f, 0.07f * CRAFTING_SLOTS};
constexpr static Vector2 ITEM_GRID_POSITION = {0.5f, 0.6f};
constexpr static Vector2 ITEM_GRID_SIZE = {0.55f * (float)ITEM_MENU_WIDTH / ITEM_MENU_HEIGHT, 0.55f};

constexpr static float SLOT_SCALE = 0.95f;
constexpr static float ITEM_SCALE = 0.5f;
constexpr static float ITEM_FONT_SIZE = 25.0f;
constexpr static float CRAFTING_SLOT_SCALE_DECAY = 0.075f;

constexpr static float ICON_SCALE = 0.45f;
constexpr static float ICON_PADDING = 1.3f;

constexpr static float INITIAL_MOUSE_INTERVAL = 0.4f;
constexpr static float MOUSE_INTERVAL_MULTIPLIER = 0.8f;
constexpr static float MIN_MOUSE_INTERVAL = 0.005f;
constexpr static int RIGHT_CRAFT_AMOUNT = 5;

// Constructor

Inventory::Inventory() {
   frame = getTexture("small_frame");
   frameSelected = getTexture("small_frame_selected");
   frameTrash = getTexture("small_frame_trash");
   frameFavorite = getTexture("small_frame_favorite");
   frameFavoriteSelected = getTexture("small_frame_favorite_selected");
   craftingMenuIcon = getTexture("craftingmenu_icon");
   creativeModeIcon = getTexture("creativemode_icon");
   recipeData.reserve(MaterialCount);
}

// Update functions

void Inventory::update(float dt, const std::vector<char> &nearStations, bool canSwitchOnScroll) {
   int lastSelected = selected;
   int lastSelectedRecipe = selectedRecipe;

   toggleInventoryOpen();
   switchOnKeyPress(KEY_ONE,   0);
   switchOnKeyPress(KEY_TWO,   1);
   switchOnKeyPress(KEY_THREE, 2);
   switchOnKeyPress(KEY_FOUR,  3);
   switchOnKeyPress(KEY_FIVE,  4);
   switchOnKeyPress(KEY_SIX,   5);
   switchOnKeyPress(KEY_SEVEN, 6);
   switchOnKeyPress(KEY_EIGHT, 7);
   switchOnKeyPress(KEY_NINE,  8);
   switchOnKeyPress(KEY_ZERO,  9);
   updateMouseDown(dt);

   if (canSwitchOnScroll) {
      switchOnMouseWheel();
   }

   if (selected != lastSelected || lastSelectedRecipe != selectedRecipe) {
      playSound("hover");
   }

   // Handle item operations
   Rectangle grid = mapRatioToArea(R4(INVENTORY_GRID_POSITION, INVENTORY_GRID_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);
   Vector2 mousePos = GetMousePosition();
   Vector2 inventoryCell = getGridCell(grid, INVENTORY_WIDTH, INVENTORY_HEIGHT + 1, mousePos);
   int inventorySlot = inventoryCell.y * INVENTORY_WIDTH + inventoryCell.x;
   int totalSlots = (open ? INVENTORY_SLOTS : INVENTORY_WIDTH);

   if (inventoryCell != GRID_CELL_INVALID && inventorySlot < totalSlots) {
      Item &item = items[inventorySlot];
      setMouseOnUI(true);

      bool mousePressed = isMousePressedUI(MOUSE_BUTTON_LEFT);
      bool isTrash = (inventorySlot == TRASH_SLOT);
      bool isValid = (open && item.id != 0);

      // Select frames while inventory is closed
      if (mousePressed && inventorySlot < INVENTORY_WIDTH) {
         if (!open) playSound("click");
         if (!open && selection.selected) {
            discardSelection();
         }
         selected = inventorySlot;
      }

      // Favoriting
      if (mousePressed && areModifiersDown(MODIFIER_ALT) && isValid && !isTrash) {
         playSound("click");
         item.favorite = !item.favorite;
      }
      // Quick-trashing
      else if (mousePressed && areModifiersDown(MODIFIER_CTRL) && isValid && !isTrash && !item.favorite) {
         playSound("trash");
         items[TRASH_SLOT] = item;
         item = {};
         changed = true;
      }
      // Shift-clicking from trash
      else if (mousePressed && areModifiersDown(MODIFIER_SHIFT) && open && isTrash) {
         placeItem(item);
         playSound("click");
         changed = true;
      }
      // Swap/discard items
      else if (mousePressed && open && selection.selected) {
         playSound(isTrash ? "trash" : "click");
         changed = true;

         if (inventorySlot == selection.lastSelection) {
            discardSelection();
         }
         else if (item.id == 0 || isTrash) {
            item = selection.item;
            selection = {};
         }
         else if (item.id == selection.item.id) {
            addItemCount(item, selection.item);
            if (selection.item.count <= 0) {
               selection = {};
            }
         }
         else {
            std::swap(item, selection.item);
         }
      }
      // Handle selection
      else if (mousePressed && !selection.selected && isValid) {
         playSound("click");
         selection.lastSelection = inventorySlot;
         selection.selected = true;
         selection.item = item;
         item = {};
         changed = true;
      }
      // Handle right-click picking
      else if (isValid && isMousePressedUI(MOUSE_BUTTON_RIGHT)) {
         int amount = (areModifiersDown(MODIFIER_SHIFT) ? std::ceil(item.count / 2.0f) : 1);
         if (!selection.selected) {
            selection.lastSelection = inventorySlot;
            selection.selected = true;
            selection.item = {amount, item.id, item.favorite};

            item.count -= amount;
            if (item.count <= 0) item = {};
         }
         else if (item.id == selection.item.id && Items.get(selection.item.id).stackSize > selection.item.count) {
            int free = std::min(amount, Items.get(selection.item.id).stackSize - selection.item.count);
            selection.item.count += free;

            item.count -= free;
            if (item.count <= 0) item = {};
         }
         playSound("click");
         changed = true;
      }
   }

   // Update crafting
   Rectangle craftingGrid = mapRatioToArea(R4(CRAFTING_GRID_POSITION, CRAFTING_GRID_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);
   Vector2 craftingCell = getGridCell(craftingGrid, 1, CRAFTING_SLOTS, mousePos);
   int craftingSlot = craftingCell.y;
   int craftingSelected = craftingSlot + selectedRecipe - 2;

   if (craftingCell != GRID_CELL_INVALID && craftingSelected >= 0 && craftingSelected < (int)displayRecipes.size()) {
      setMouseOnUI(true);
      bool mousePressed = isMousePressedUI(MOUSE_BUTTON_LEFT);
      bool rightPressed = isMousePressedUI(MOUSE_BUTTON_RIGHT);
      bool isSelected = (craftingSlot == 2);
      mouseInValidPosition = isSelected;

      // Switch to the frame if it isn't the selected one
      if (mousePressed && !isSelected) {
         selectedRecipe += (craftingSlot - 2);
         lastRecipe = displayRecipes[selectedRecipe].recipe;
         playSound("hover");
      }
      // Craft if it is the selected frame
      else if ((mousePressed || rightPressed || mouseDown) && isSelected) {
         int craftAmount = (rightPressed || IsMouseButtonDown(MOUSE_BUTTON_RIGHT) ? RIGHT_CRAFT_AMOUNT : 1);
         Item item = attemptToCraft(nearStations, displayRecipes[selectedRecipe].recipe, craftAmount);

         if (!selection.selected && !areModifiersDown(MODIFIER_SHIFT)) {
            selection.selected = true;
            selection.item = item;
            selection.lastSelection = -1;
         }
         else if (selection.selected && item.id == selection.item.id && !areModifiersDown(MODIFIER_SHIFT)) {
            if (addItemCount(selection.item, item) > 0) {
               placeItemOrDrop(item);
            }
         }
         else {
            placeItemOrDrop(item);
         }
         playSound("click");
         changed = true;
      }
   }

   // Update item menu
   Vector2 iconStart = gridPosition(grid, INVENTORY_WIDTH, INVENTORY_HEIGHT + 1, 1, INVENTORY_HEIGHT);
   Vector2 iconSize = getGridCellSize(grid, INVENTORY_WIDTH, INVENTORY_HEIGHT + 1) * ICON_SCALE;
   Vector2 iconPadding = V2(iconSize.x * ICON_PADDING, 0.0f);
   int itemCount = (creativeMenuOpen ? Items.count - 1 : displayRecipes.size());

   // Recipe button
   if (open && !displayRecipes.empty() && CheckCollisionPointRec(mousePos, R4(iconStart - iconSize * 0.5f, iconSize))) {
      setMouseOnUI(true);
      if (isMousePressedUI(MOUSE_BUTTON_LEFT)) {
         playSound("click");
         craftingMenuOpen = !craftingMenuOpen;
         creativeMenuOpen = false;
      }
   }

   // Creative menu button
   if (open && isCreativeEnabled && CheckCollisionPointRec(mousePos, R4((iconStart + iconPadding) - iconSize * 0.5f, iconSize))) {
      setMouseOnUI(true);
      if (isMousePressedUI(MOUSE_BUTTON_LEFT)) {
         playSound("click");
         creativeMenuOpen = !creativeMenuOpen;
         craftingMenuOpen = false;
      }
   }

   if (isCreativeEnabled && isKeyPressed(KEY_C)) {
      playSound("click");
      creativeMenuOpen = !creativeMenuOpen;
      craftingMenuOpen = false;
      if (!open) {
         open = creativeMenuOpen = true;
      }
   }

   // Item menu
   creativeMenuPage = std::min(creativeMenuPage, std::max(0, (itemCount / ITEM_MENU_WIDTH) - (ITEM_MENU_HEIGHT - 1)));
   mouseOnCraftingMenu = false;

   if (open && itemCount > 0 && (creativeMenuOpen || craftingMenuOpen)) {
      Rectangle itemGrid = mapRatioToArea(R4(ITEM_GRID_POSITION, ITEM_GRID_SIZE), CENTER, WINDOW_AREA, CUBIC_RATIO);
      Vector2 itemCell = getGridCell(itemGrid, ITEM_MENU_WIDTH, ITEM_MENU_HEIGHT, mousePos);
      int itemSlot = (itemCell.y * ITEM_MENU_WIDTH + itemCell.x) + creativeMenuPage * ITEM_MENU_WIDTH;
      mouseInValidPosition = true;

      if (itemCell != GRID_CELL_INVALID && itemSlot < itemCount) {
         setMouseOnUI(true);
         if (lastCreativeSelected != itemSlot) {
            craftLock = true;
         }
         else if (creativeMenuOpen && (mouseDown || isMousePressedUI(MOUSE_BUTTON_LEFT) || isMousePressedUI(MOUSE_BUTTON_RIGHT))) {
            playSound("click");
            bool right = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
            itemid_t item = itemSlot + 1;
            int count = (right ? 1 : Items.get(item).stackSize);

            if (areModifiersDown(MODIFIER_SHIFT)) {
               Item givenItem {count, item};
               placeItemOrDrop(givenItem);
            }
            else if (selection.selected && selection.item.id == item && right) {
               selection.item.count = std::min(Items.get(item).stackSize, selection.item.count + 1);
            }
            else {
               selection.lastSelection = -1;
               selection.selected = true;
               selection.item = {count, item};
            }
         }
         else if (craftingMenuOpen && isMousePressedUI(MOUSE_BUTTON_LEFT)) {
            playSound("click");
            selectedRecipe = itemSlot;
            lastRecipe = displayRecipes[itemSlot].recipe;
            craftLock = true;
            craftingMenuOpen = false;
         }
         mouseOnCraftingMenu = true;
         lastCreativeSelected = itemSlot;
      }
   }

   if (!open && selection.selected && selection.lastSelection < INVENTORY_WIDTH) {
      discardSelection();
   }

   // Pressed outside of the inventory
   if (open && itemCount > 0 && (creativeMenuOpen || craftingMenuOpen) && isMousePressedOutsideUI(MOUSE_BUTTON_LEFT)) {
      playSound("click");
      creativeMenuOpen = craftingMenuOpen = false;
   }
   else if (selection.selected && !selection.item.favorite && open && isMousePressedOutsideUI(MOUSE_BUTTON_LEFT)) {
      playSound("click");
      dropItem(selection.item);
      selection = {};
      changed = true;
   }

   if (((changed || nearStations != lastNearStations) && open) || (!wasOpen && open)) {
      constructCraftableRecipes(nearStations);
      lastNearStations = nearStations;
   }
   wasOpen = open;
   changed = false;
}

void Inventory::toggleInventoryOpen() {
   if (isKeyPressed(KEY_E)) {
      playSound(open ? "ui_open_inventory" : "ui_close_inventory");
      open = !open;
   }
}

void Inventory::switchOnKeyPress(int key, int hotbarX) {
   if (isKeyPressed(key)) {
      if (!open && selection.selected && selection.lastSelection != selected) {
         discardSelection();
      }
      selected = hotbarX;
   }
}

void Inventory::switchOnMouseWheel() {
   float wheel = GetMouseWheelMove();
   if (wheel <= -0.5f) {
      if (!open && selection.selected && selection.lastSelection != selected) {
         selected = 0;
         discardSelection();
      }
      else if (!open) {
         selected = (selected + 1) % INVENTORY_WIDTH;
      }
      else if (open && mouseOnCraftingMenu) {
         int itemCount = (creativeMenuOpen ? Items.count - 1 : displayRecipes.size());
         int maxPage = std::max(0, (itemCount / ITEM_MENU_WIDTH) - (ITEM_MENU_HEIGHT - 1));
         creativeMenuPage = std::min(creativeMenuPage + 1, maxPage);
      }
      else if (!displayRecipes.empty()) {
         selectedRecipe = std::min<int>(displayRecipes.size() - 1, selectedRecipe + 1);
         lastRecipe = displayRecipes[selectedRecipe].recipe;
         craftLock = true;
      }
   }
   else if (wheel >= 0.5f) {
      if (!open && selection.selected && selection.lastSelection != selected) {
         selected = INVENTORY_WIDTH - 1;
         discardSelection();
      }
      else if (!open) {
         selected = (selected <= 0 ? INVENTORY_WIDTH -1 : selected - 1);
      }
      else if (open && mouseOnCraftingMenu) {
         creativeMenuPage = std::max(0, creativeMenuPage - 1);
      }
      else if (!displayRecipes.empty()) {
         selectedRecipe = std::max(0, selectedRecipe - 1);
         lastRecipe = displayRecipes[selectedRecipe].recipe;
         craftLock = true;
      }
   }
}

void Inventory::updateMouseDown(float dt) {
   bool down = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
   if (!mouseInValidPosition || !down || craftLock) {
      // Release the button to unlock crafting
      if (craftLock && !down) craftLock = false;
      mouseDown = false;
      mouseTimer = mouseInterval = INITIAL_MOUSE_INTERVAL;
      return;
   }

   mouseTimer -= dt;
   if (mouseTimer <= 0.0f) {
      mouseInterval = std::max(MIN_MOUSE_INTERVAL, mouseInterval * MOUSE_INTERVAL_MULTIPLIER);
      mouseTimer += mouseInterval;
      mouseDown = true;
   }
   else {
      mouseDown = false;
   }
}

// Recipe functions

Item Inventory::attemptToCraft(const std::vector<char> &nearStations, recipeid_t recipe, int craftCount) {
   auto it = craftableRecipes.find(recipe);
   if (it == craftableRecipes.end()) {
      return Item{};
   }

   const RecipeData &data = Recipes.get(recipe);
   if (data.station != CraftingStationType::none && !nearStations[(int)data.station]) {
      return Item{}; // No crafting station
   }

   int count = std::min(craftCount, it->second.count);
   for (const RecipeInput &input: data.inputs) {
      RecipeItemData &available = recipeData[input.item];
      int needed = input.count * count;

      for (size_t i = 0; i < available.indexes.size() && needed != 0; ++i) {
         RecipeItemPosition &pos = available.indexes[i];
         if (pos.count <= needed) {
            items[pos.index] = {};
            available.count -= pos.count;
            needed -= pos.count;
            pos.count = 0;
         }
         else {
            items[pos.index].count -= needed;
            available.count -= needed;
            pos.count -= needed;
            needed = 0;
         }
      }
   }
   return Item{data.count * count, data.result};
}

void Inventory::constructCraftableRecipes(const std::vector<char> &nearStations) {
   constructRecipeData();
   craftableRecipes.clear();
   displayRecipes.clear();

   for (recipeid_t i = 1; i < Recipes.count; ++i) {
      const RecipeData &data = Recipes.get(i);
      if (data.station != CraftingStationType::none && !nearStations[(int)data.station]) {
         continue;
      }

      int count = std::numeric_limits<int>::max();
      bool canCraft = true;

      for (const RecipeInput &input: data.inputs) {
         auto it = recipeData.find(input.item);
         if (it == recipeData.end() || it->second.count < input.count) {
            canCraft = false;
            break;
         }
         // Input count should never be zero. But I ran into this bug myself because
         // I put a semicolon instead of a comma, so just keep it here
         count = std::min(count, input.count == 0 ? 1 : it->second.count / input.count);
      }

      if (canCraft && !data.inputs.empty()) {
         craftableRecipes[i] = {(int)displayRecipes.size(), count};
         displayRecipes.push_back({i, count});
      }
   }

   // Try to save the last crafting recipe and don't jump around. That'd be annoying.
   if (auto it = craftableRecipes.find(lastRecipe); it != craftableRecipes.end()) {
      selectedRecipe = it->second.index;
   }
   else {
      selectedRecipe = std::min<int>(selectedRecipe, displayRecipes.empty() ? 0 : displayRecipes.size() - 1);
      craftLock = true; // When we run out of materials for a recipe, do not
                        // go full super Saiyan crafting the next one
   }

   if (!displayRecipes.empty()) {
      lastRecipe = displayRecipes[selectedRecipe].recipe;
   }
}

void Inventory::constructRecipeData() {
   recipeData.clear();
   for (int i = 0; i < REAL_INVENTORY_SLOTS; ++i) {
      const itemid_t id = items[i].id;
      const ItemData &data = Items.get(id);
      if (data.isMaterial) {
         recipeData[id].count += items[i].count;
         recipeData[id].indexes.push_back({i, items[i].count});
      }
   }
}

// Item functions

void Inventory::discardSelection() {
   if (!selection.selected) return;

   if (selection.lastSelection == -1) {
      placeItemOrDrop(selection.item);
      selection = {};
      return;
   }

   Item &target = items[selection.lastSelection];
   if (target.id == 0) {
      target = selection.item;
   }
   else if (addItemCount(target, selection.item) > 0) {
      placeItemOrDrop(selection.item);
   }
   selection = {};
}

void Inventory::placeItemOrDrop(Item &item) {
   if (!placeItem(item)) {
      dropItem(item);
   }
}

void Inventory::dropItem(Item &item) {
   pendingDrops.push_back(item);
   item = {};
}

bool Inventory::placeItem(Item &item2) {
   int firstAvailableSpot = INVENTORY_SLOTS;
   for (int i = 0; i < REAL_INVENTORY_SLOTS; ++i) {
      Item &item1 = items[i];

      if (item1.id == item2.id && addItemCount(item1, item2) <= 0) {
         changed = true;
         return true;
      }
      else if (firstAvailableSpot == INVENTORY_SLOTS && item1.id == 0) {
         firstAvailableSpot = i;
      }
   }

   if (firstAvailableSpot != INVENTORY_SLOTS) {
      items[firstAvailableSpot] = item2;
      item2 = {};
      changed = true;
      return true;
   }
   return false;
}

int Inventory::addItemCount(Item &item1, Item &item2) {
   int stackSize = Items.get(item1.id).stackSize;
   int total = item1.count + item2.count;
   int leftover = total - stackSize;
   int last = item1.count;

   item1.count = std::min(total, stackSize);
   item2.count -= item1.count - last;

   if (item2.count <= 0) {
      item2 = {};
   }
   return leftover;
}

void Inventory::pickItem(blockid_t blockId, blockid_t wallId, furnitureid_t furnitureId, liquidid_t liquidId) {
   itemid_t target = 0;

   for (itemid_t i = 1; i < Items.count; ++i) {
      ItemData &data = Items.get(i);
      if ((data.action == ItemActionType::placeBlock && data.block == blockId)
       || (data.action == ItemActionType::placeWall && data.wall == wallId)
       || (data.action == ItemActionType::placeFurniture && data.furniture == furnitureId)
       || (data.action == ItemActionType::placeLiquid && data.liquid == liquidId)) {
         target = i;
         break;
      }
   }

   if (target == 0) return;
   for (int i = 0; i < REAL_INVENTORY_SLOTS; ++i) {
      if (items[i].id == target && i < INVENTORY_WIDTH) {
         selected = i;
         break;
      }
      else if (items[i].id == target && i >= INVENTORY_WIDTH) {
         std::swap(items[selected], items[i]);
         break;
      }
   }
}

bool Inventory::anyItemSelected() {
   return selection.selected || items[selected].id != 0;
}

ItemData &Inventory::getSelectedItem() {
   return Items.get(selection.selected ? selection.item.id : items[selected].id);
}

size_t Inventory::getSelectedItemID() {
   return selection.selected ? selection.item.id : items[selected].id;
}

void Inventory::useSelectedItem() {
   changed = true;
   if (selection.selected) {
      selection.item.count -= 1;
      if (selection.item.count <= 0) {
         selection = {};
      }
   }
   else {
      items[selected].count -= 1;
      if (items[selected].count <= 0) {
         items[selected] = {};
      }
   }
}

// Frame functions

Texture Inventory::getFrameTexture(int i) {
   if (i == TRASH_SLOT) {
      return (items[TRASH_SLOT].id == 0 ? frameTrash : frame);
   }
   bool isSelected = (!open && selection.selected ? i == selection.lastSelection : i == selected);
   bool isFavorite = (!open && selection.selected && isSelected ? selection.item.favorite : items[i].favorite);
   return (isSelected && isFavorite ? frameFavoriteSelected : (isSelected ? frameSelected : (isFavorite ? frameFavorite : frame)));
}

Color Inventory::getItemColor(itemid_t id) {
   return (Items.get(id).action == ItemActionType::placeWall && Items.get(id).wall != 0 ? WALL_TINT : WHITE);
}

// Render

void Inventory::renderFrame(float fontSize, Vector2 position, Vector2 size, Item item, int i, bool externalSlot) {
   drawTexture(getFrameTexture(i), position, size);

   if (item.id != 0) {
      drawTexture(Items.get(item.id).texture, position, getItemSize(item.id, size * ITEM_SCALE), CENTER, getItemColor(item.id));
   }

   if (item.id != 0 && item.count > 1) {
      Vector2 textPosition = {position.x, position.y + size.y / 3.0f};
      drawText(ChewyFont, textPosition, TextFormat("%d", item.count), fontSize);
   }

   if (i < INVENTORY_WIDTH || externalSlot) {
      Vector2 textPosition = position - size / 3.0f;
      drawText(ChewyFont, textPosition, (i == TRASH_SLOT ? "BIN" : TextFormat("%d", i + 1)), fontSize);
   }
}

void Inventory::render() {
   // Inventory
   Rectangle grid = mapRatioToArea(R4(INVENTORY_GRID_POSITION, INVENTORY_GRID_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);
   int columns = INVENTORY_WIDTH;
   int rows = INVENTORY_HEIGHT + 1;

   float fontSize = getFontSizeScaled(ITEM_FONT_SIZE);
   Vector2 size = getGridCellSize(grid, columns, rows) * SLOT_SCALE;
   int amount = (open ? INVENTORY_SLOTS : INVENTORY_WIDTH);

   for (int i = 0; i < amount; ++i) {
      Vector2 position = gridPosition(grid, columns, rows, i % INVENTORY_WIDTH, i / INVENTORY_WIDTH);
      renderFrame(fontSize, position, size, items[i], i, false);
   }

   bool externalSlot = !open && selection.selected && selection.lastSelection >= INVENTORY_WIDTH;
   if (externalSlot) {
      Vector2 position = gridPosition(grid, columns, rows, INVENTORY_WIDTH, 0);
      renderFrame(fontSize, position, size, selection.item, selection.lastSelection, true);
   }

   // Icons under inventory
   if (open) {
      Color craftingIconTint = (displayRecipes.empty() ? GRAY : WHITE);
      Color creativeIconTint = (!isCreativeEnabled ? GRAY : WHITE);
      Vector2 start = gridPosition(grid, columns, rows, 1, INVENTORY_HEIGHT);
      Vector2 iconSize = getGridCellSize(grid, columns, rows) * ICON_SCALE;
      Vector2 padding = V2(iconSize.x * ICON_PADDING, 0.0f);
      drawTexture(craftingMenuIcon, start, iconSize, CENTER, craftingIconTint);
      drawTexture(creativeModeIcon, start + padding, iconSize, CENTER, creativeIconTint);
   }

   // Crafting UI
   int displayCount = displayRecipes.size();
   if (open && displayCount != 0) {
      Rectangle craftingGrid = mapRatioToArea(R4(CRAFTING_GRID_POSITION, CRAFTING_GRID_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);

      for (int i = 0, r = selectedRecipe - 2; i < CRAFTING_SLOTS; ++i, ++r) {
         Vector2 position = gridPosition(craftingGrid, 1, CRAFTING_SLOTS, 0, i);
         if (r < 0 || r >= displayCount) {
            drawTexture(frame, position, size * 0.75f, CENTER, Fade(WHITE, 0.5f));
            continue;
         }

         const DisplayRecipe &display = displayRecipes[r];
         const RecipeData &recipeData = Recipes.get(display.recipe);
         drawTexture((i == 2 ? frameSelected : frame), position, size - size * (std::abs(i - 2) * CRAFTING_SLOT_SCALE_DECAY));
         drawTexture(Items.get(recipeData.result).texture, position, getItemSize(recipeData.result, size * ITEM_SCALE), CENTER, getItemColor(recipeData.result));

         if (recipeData.count > 1) {
            Vector2 textPosition = {position.x, position.y + size.y / 3.0f};
            drawText(ChewyFont, textPosition, TextFormat("%d", recipeData.count), fontSize);
         }

         Vector2 textPosition = {position.x + size.x / 3.0f, position.y - size.y / 3.0f};
         drawText(ChewyFont, textPosition, TextFormat("%d", recipeData.count * display.count), fontSize);
      }

      recipeid_t recipe = displayRecipes[selectedRecipe].recipe;
      const RecipeData &recipeData = Recipes.get(recipe);
      std::string title = (recipeData.count == 1 ? toTitle(Recipes.getName(recipe)) : TextFormat("%s (%d)", toTitle(Recipes.getName(recipe)).c_str(), recipeData.count));

      drawText(ChewyFont, gridPosition(craftingGrid, 1, CRAFTING_SLOTS, 1, 1, TOP_CENTER), TextFormat("%d Recipes", displayCount), fontSize, TOP_LEFT);
      drawText(ChewyFont, gridPosition(craftingGrid, 1, CRAFTING_SLOTS, 1, 1), title.c_str(), fontSize, TOP_LEFT);

      // Crafing required materials
      for (size_t i = 0; i < MAX_CRAFTING_INPUTS && i < recipeData.inputs.size(); ++i) {
         const RecipeInput &input = recipeData.inputs[i];
         Vector2 position = gridPosition(craftingGrid, 1, CRAFTING_SLOTS, i + 1, 2);
         Vector2 textPosition = {position.x, position.y + size.y / 3.0f};
         drawTexture(frame, position, size * 0.75f);
         drawTexture(Items.get(input.item).texture, position, getItemSize(input.item, size * ITEM_SCALE * 0.75f), CENTER, getItemColor(input.item));
         drawText(ChewyFont, textPosition, TextFormat("%d", input.count), fontSize);
      }

      if (recipeData.inputs.size() > (size_t)MAX_CRAFTING_INPUTS) {
         drawText(ChewyFont, gridPosition(craftingGrid, 1, CRAFTING_SLOTS, MAX_CRAFTING_INPUTS, 2, CENTER_RIGHT), TextFormat("And %zu more...", recipeData.inputs.size() - (size_t)MAX_CRAFTING_INPUTS), fontSize, CENTER_LEFT);
      }
   }

   // Item menu (creative/crafting)
   size_t itemCount = (creativeMenuOpen ? Items.count - 1 : displayRecipes.size());
   size_t itemStart = std::max(0, creativeMenuPage * ITEM_MENU_WIDTH);
   size_t maxItemCount = std::min(itemCount, itemStart + (ITEM_MENU_WIDTH * ITEM_MENU_HEIGHT));

   if (open && itemCount > 0 && (creativeMenuOpen || craftingMenuOpen)) {
      Rectangle grid = mapRatioToArea(R4(ITEM_GRID_POSITION, ITEM_GRID_SIZE), CENTER, WINDOW_AREA, CUBIC_RATIO);
      drawText(ChewyFont, gridPosition(grid, 1, 25, 0, -1), (creativeMenuOpen ? "CREATIVE" : "CRAFTING"), fontSize);

      for (size_t i = itemStart; i < maxItemCount; ++i) {
         itemid_t item = (creativeMenuOpen ? i + 1 : Recipes.get(displayRecipes[i].recipe).result);
         Vector2 position = gridPosition(grid, ITEM_MENU_WIDTH, ITEM_MENU_HEIGHT, i % ITEM_MENU_WIDTH, i / ITEM_MENU_WIDTH - creativeMenuPage);
         drawTexture(frame, position, size * 0.75f);
         drawTexture(Items.get(item).texture, position, getItemSize(item, size * ITEM_SCALE * 0.75f), CENTER, getItemColor(item));
      }
   }

   // Selected item
   if (selection.selected && !externalSlot) {
      drawTexture(Items.get(selection.item.id).texture, GetMousePosition(), getItemSize(selection.item.id, size * ITEM_SCALE), CENTER, getItemColor(selection.item.id));
      if (selection.item.count > 1) {
         Vector2 textPosition = V2(GetMouseX(), GetMouseY() + size.y / 3.0f);
         drawText(ChewyFont, textPosition, TextFormat("%d", selection.item.count), fontSize);
      }
   }
}

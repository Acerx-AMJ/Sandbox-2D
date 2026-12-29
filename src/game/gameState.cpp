#include "game/gameState.hpp"
#include "game/menuState.hpp"
#include "mngr/fileio.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/input.hpp"
#include "SRU/particles.hpp"
#include "SRU/random.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"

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

// Constructors

GameState::GameState(const std::string &worldName) {
   font = getFont("andy");
   buttonTexture = getTexture("button");
   vignetteTexture = getTexture("vignette");
   breakingTexture = getTexture("break_animation");
   bubbleTexture = getTexture("bubble_icon");
   heartTexture = getTexture("heart_icon");
   grayscaleShader = getShader("grayscale");
   waterPreviewShader = getShader("water_preview");
   waterPreviewTimeLocation = GetShaderLocation(waterPreviewShader, "time");
   
   // Init world and camera
   this->worldName = worldName;
   loadWorldData(worldName, *this);
   background.init();

   camera.zoom = std::clamp(camera.zoom, minCameraZoom, maxCameraZoom);
   camera.target = player.getCenter();
   camera.offset = getWindowCenter();
   camera.rotation = 0.0f;
   calculateCameraBounds();

   // Init UI
   continueButton.init(font, buttonTexture, CENTER, "Continue");
   menuButton.init(font, buttonTexture, CENTER, "Save & Quit");
   pauseButton.init(font, {0}, CENTER, "Pause");
   console.init(*this);
   updateResponsiveness();
}

GameState::~GameState() {
   inventory.discardSelection();
   pushPendingDroppedItems();

   if (player.died) player.respawn(); // else we get a revive when we quit on death
   saveWorldData(worldName, player.spawnPos, player.position, player.creative, player.breath, player.hearts, player.maxHearts, camera.zoom, map, this);
}

// Update

void GameState::update() {
   const float delta = (phase != Phase::playing ? 0.0f : player.delta.x * dt);
   background.update(delta, delta, (phase == Phase::paused ? 0.0f : dt));

   if (phase != Phase::died && !console.input.typing) {
      pauseButton.update(dt);
      if (pauseButton.clicked || handleKeyPressWithSound(KEY_ESCAPE, "click")) {
         phase = (phase == Phase::paused ? Phase::playing : Phase::paused);
         calculateCameraBounds();
      }
   }

   switch (phase) {
   case Phase::playing: updatePlaying(); break;
   case Phase::paused:  updatePausing(); break;
   case Phase::died:    updateDying();   break;
   }
}

void GameState::fixedUpdate() {
   camera.target = Vector2Lerp(camera.target, player.getCenter(), cameraFollowSpeed);
   if (phase == Phase::paused) {
      calculateCameraBounds(); // Make sure the camera does not go out of bounds
      return;
   }

   if (player.hearts == 0) {
      Phase lastPhase = phase;
      phase = Phase::died;
      player.died = true;

      if (lastPhase != phase) {
         playSound("die");
         spawnParticles("dust", 0, nullptr, player.getCenter(), false);
      }
      calculateCameraBounds(); // Make sure the camera does not go out of bounds
   } else {
      player.updatePlayer(map);
   }
   physics.fixedUpdate(map, physicsBounds);
}

void GameState::updateResponsiveness() {
   camera.offset = getWindowCenter();
   console.updateResponsiveness();

   Vector2 padding = convertRatio(BUTTON_PADDING, CUBIC_RATIO, RATIO);
   Vector2 rawPadding = convertRatio(RAW_BUTTON_PADDING, CUBIC_RATIO, RATIO);

   continueButton.rect = mapRatioToArea(R4(V2(0.5f, 0.5f), BUTTON_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);
   menuButton.rect = mapRatioToArea(R4(V2(0.5f, 0.5f + padding.y), BUTTON_SIZE), TOP_LEFT, WINDOW_AREA, CUBIC_RATIO);
   pauseButton.rect = mapRatioToArea(R4(V2(1.0f, 1.0f) - rawPadding, BUTTON_SIZE), CENTER, WINDOW_AREA, CUBIC_RATIO);

   // must update map's lightmap due to the render texture being fixed to the screen size
   if (map.lightmap.id != 0) UnloadRenderTexture(map.lightmap);
   map.lightmap = LoadRenderTexture(GetScreenWidth() / 2, GetScreenHeight() / 2);
}

// Update playing

void GameState::updatePlaying() {
   const float zoomFactor = isKeyPressed(KEY_EQUAL) - isKeyPressed(KEY_MINUS);
   if (zoomFactor != 0.0f) {
      camera.zoom = std::clamp(std::exp(std::log(camera.zoom) + zoomFactor * CAMERA_ZOOM_FACTOR), minCameraZoom, maxCameraZoom);
   }

   // Console
   unblockInput();
   if (isKeyPressed(KEY_GRAVE)) {
      console.input.typing = !console.input.typing;
      console.ignoreCharsForThisFrame = true;
   }
   console.update(dt, *this);

   if (console.input.typing && IsKeyPressed(KEY_ESCAPE)) {
      console.input.typing = false;
   }
   setInputBlocking(console.input.typing);
   player.blockInput = console.input.typing;

   inventory.isCreativeEnabled = player.creative;
   inventory.update(dt, player.craftingStationsInRange, !console.input.typing);
   calculateCameraBounds();

   if (phase != Phase::playing) {
      return;
   }

   // Update furniture
   Vector2 mousePos = GetScreenToWorld2D(GetMousePosition(), camera);
   Vector2 playerCenter = player.getCenter();
   int mouseX = mousePos.x;
   int mouseY = mousePos.y;

   float furnitureDt = (physics.ticks <= 0 ? 1e30f : dt / physics.ticks / DEFAULT_PHYSICS_TICKS);
   map.updateFurniture(player, physicsBounds, mousePos, furnitureDt);

   // Place and destroy blocks
   bool actionPossible = map.isPositionValid(mouseX, mouseY) && Vector2Distance(mousePos, playerCenter) <= maxToolRange;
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
      else if (data.action == ItemActionType::placeFurniture) {
         Furniture furniture = getFurniture(mouseX, mouseY, map, data.furniture, player.flipX);
         if (furniture.id != 0) {
            map.addFurniture(furniture);
            inventory.useSelectedItem();
         }
      }
      else if (data.action == ItemActionType::placeLiquid && (map.getBlock(mouseX, mouseY).tile != TileType::root || map.isEmpty(mouseX, mouseY))) {
         map.setLiquid(mouseX, mouseY, data.liquid, MAX_LIQUID_LAYERS);
         inventory.useSelectedItem();
      }
      else if (data.action == ItemActionType::seedMix) {
         findMatchingSaplings(matchingSaplings, map, data, mouseX, mouseY);
         if (!matchingSaplings.empty()) {
            furnitureid_t chosen = randomElement(matchingSaplings);
            Furniture furniture = getFurniture(mouseX, mouseY, map, chosen, player.flipX);

            if (furniture.id != 0) {
               map.addFurniture(furniture);
               inventory.useSelectedItem();
            }
         }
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
         player.breakTime += (canBreak && optimalTool ? realDt * item.tool.breakMultiplier : realDt);
      }

      player.breakSpeed = breakSpeed;
      player.lastBreakingX = mouseX;
      player.lastBreakingY = mouseY;
      player.breakingFurniture = breakingFurniture;
      player.breakingWall = breakingWall;
      player.breakingBlock = true;

      if (player.breakTime >= breakSpeed && canBreak && optimalTool) {
         if (breakingFurniture) {
            pushDropTable(Furnit.get(block.id).tool.drop);
            map.furniture[block.ghostId].destroy(map);
         }
         else if (breakingWall) {
            pushDropTable(Blocks.get(map.getWall(mouseX, mouseY).id).wallTool.drop);
            map.deleteWall(mouseX, mouseY);
         }
         else {
            pushDropTable(Blocks.get(block.id).tool.drop);
            map.deleteBlockWithoutDeletingLiquids(mouseX, mouseY);
         }
      }

      if (player.breakTime >= breakSpeed) {
         player.breakTime = 0.0f;
      }
   }

   // Update dropped items
   pushPendingDroppedItems();

   for (auto &droppedItem: droppedItems) {
      droppedItem.update(cameraBounds, dt);

      if (!droppedItem.inBounds || Vector2Distance(playerCenter, {(float)droppedItem.tileX, (float)droppedItem.tileY}) > maxPickupRange) {
         continue;
      }
      int count = droppedItem.count;
      Item item {droppedItem.count, droppedItem.id, false};
      droppedItem.count = (inventory.placeItem(item) ? 0 : item.count);

      if (count != droppedItem.count) {
         playSound("pickup");
      }
   }

   droppedItems.erase(std::remove_if(droppedItems.begin(), droppedItems.end(), [](DroppedItem &i) -> bool {
      return i.flagForDeletion || i.count <= 0;
   }), droppedItems.end());
}

// Update pause screen

void GameState::updatePausing() {
   continueButton.update(dt);
   menuButton.update(dt);

   if (continueButton.clicked) {
      phase = Phase::playing;
   }

   if (menuButton.clicked) {
      fadingOut = true;
   }
}

// Update death screen

void GameState::updateDying() {
   deathTimer += realDt;
   if (deathTimer >= timeToRespawn) {
      player.respawn();
      phase = Phase::playing;
      deathTimer = 0.0f;
   }
}

// Render

void GameState::render() {
   background.render();

   BeginMode2D(camera);
   map.render(droppedItems, player, accumulator, background.fade, cameraBounds, camera);
   drawParticles();

   if (phase == Phase::died) {
      EndMode2D();
      drawTexture(vignetteTexture, getWindowArea(), TOP_LEFT);
      drawTextResponsive(font, V2(0.5f, 0.5f - 0.0278f), "YOU'VE DIED!", 120, CENTER, RED);
      drawTextResponsive(font, V2(0.5f, 0.5f + 0.0278f), TextFormat("RESPAWNING IN %d...", int(timeToRespawn - deathTimer) + 1), 50, CENTER, RED);
      return;
   }

   Vector2 mousePos = GetScreenToWorld2D(GetMousePosition(), camera);
   Vector2 playerCenter = player.getCenter();

   // Render block preview
   if (inventory.anyItemSelected() && Vector2Distance(mousePos, playerCenter) <= maxToolRange) {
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
            id = (matchingSaplings.empty() ? SeedMixSaplings[data.seedMixStart] : matchingSaplings.front());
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

   // Render block breaking preview
   if (player.breakTime != 0.0f) {
      int textureX = (player.breakTime / player.breakSpeed) * 5;
      int tsize = (breakingTexture.height);
      DrawTexturePro(breakingTexture, R4(textureX * tsize, 0, tsize, tsize), R4(player.lastBreakingX, player.lastBreakingY, 1, 1), V2(), 0, (player.breakingWall ? WALL_TINT : WHITE));
   }

   // Render breath dynamically
   if (!player.creative && player.breath != MAX_BREATH) {
      float size = 1.25f;
      float padding = size + 0.075f;
      int breathValue = 10;
      int bubbles = 10;
      float startingY = player.position.y - 1.25f;
      float startingX = player.getCenter().x - padding * 5;

      float static sineCounter = 0.0f;
      sineCounter += dt * 60.0f * (1.0f - float(player.breath) / MAX_BREATH);
      float sine = std::sin(sineCounter * 0.5f) / 20.0f;
      float halfSine = sine / 2.0f;

      for (int i = 0; i < bubbles; ++i) {
         float a = 1.0f - std::min(1.0f, float((i + 1) * breathValue - player.displayBreath) / breathValue);
         drawTexture(bubbleTexture, {startingX + padding * i - halfSine, startingY - halfSine}, {size + sine, size + sine}, TOP_LEFT, Fade(WHITE, a));
      }
   }
   EndMode2D();

   if (!player.creative && player.hearts != player.maxHearts) {
      drawTexture(vignetteTexture, getWindowArea(), TOP_LEFT, Fade(WHITE, 1.0f - float(player.hearts) / player.maxHearts));
   }

   // Render all of the hearts dynamically
   if (!player.creative) {
      float static sineCounter = 0.0f;
      sineCounter += dt * 60.0f * (1.0f - float(player.hearts) / player.maxHearts);
      float sine = std::sin(sineCounter * 0.5f);
   
      int heartValue = 20;
      int heartsPerRow = 10;
      int heartCount = player.maxHearts / heartValue;
      int rows = (heartCount / heartsPerRow) + 1;
      Rectangle area = mapRatioToArea(R4(0.99f, 0.035f, heartsPerRow * 0.025f, rows * 0.025f), TOP_RIGHT, WINDOW_AREA, CUBIC_RATIO);
      Vector2 size = mapRatioToArea(0.023f, 0.023f, WINDOW_AREA, CUBIC_RATIO) - V2(sine);

      BeginShaderMode(grayscaleShader);
      for (int i = 0; i < heartCount; ++i) {
         float a = 1.0f - std::min(1.0f, float((i + 1) * heartValue - player.displayHearts) / heartValue);
         drawTexture(heartTexture, gridPosition(area, heartsPerRow, rows, i % heartsPerRow, i / heartsPerRow, CENTER), size, CENTER, Fade(WHITE, a));
      }
      EndShaderMode();
      // bit of a grid hack. index out of bounds to get the preffered position. only works because there are no checks there
      drawText(font, gridPosition(area, heartsPerRow, rows, heartsPerRow / 2, -1, CENTER_LEFT), TextFormat("HP: %d/%d", player.hearts, player.maxHearts), getFontSizeScaled(20));
   }

   // Render other game UI
   inventory.render();
   if (phase != Phase::died) {
      console.render();
   }

   if (phase == Phase::paused) {
      continueButton.render();
      menuButton.render();
   }
   pauseButton.render();
}

// Change states

State* GameState::change() {
   return new MenuState();
}

// Helper functions

void GameState::calculateCameraBounds() {
   // formula I pulled out my ass that magically works
   camera.target.x = std::clamp(camera.target.x * camera.zoom, camera.offset.x, map.sizeX * camera.zoom - camera.offset.x) / camera.zoom;
   camera.target.y = std::clamp(camera.target.y * camera.zoom, camera.offset.y, map.sizeY * camera.zoom - camera.offset.y) / camera.zoom;

   Vector2 pos = GetScreenToWorld2D({0, 0}, camera);
   Vector2 size = getWindowSize() / camera.zoom;

   // camera bounds
   cameraBounds.x = std::max<int>(0, pos.x);
   cameraBounds.y = std::max<int>(0, pos.y);
   cameraBounds.width  = std::min<int>(map.sizeX - 1, pos.x + size.x + 1);
   cameraBounds.height = std::min<int>(map.sizeY - 1, pos.y + size.y + 1);

   // physics bounds
   physicsBounds.x = std::max<int>(0, pos.x - size.x * (PHYSICS_BOUNDS_SCALE - 1.0f));
   physicsBounds.y = std::max<int>(0, pos.y - size.y * (PHYSICS_BOUNDS_SCALE - 1.0f));
   physicsBounds.width  = std::min<int>(map.sizeX - 1, pos.x + size.x * PHYSICS_BOUNDS_SCALE);
   physicsBounds.height = std::min<int>(map.sizeY - 1, pos.y + size.y * PHYSICS_BOUNDS_SCALE);

}

void GameState::pushPendingDroppedItems() {
   Vector2 center = player.getCenter();
   Vector2 dropPosition = {std::clamp<float>(center.x + (player.flipX ? ITEM_DROP_RANGE : -ITEM_DROP_RANGE), 0, map.sizeX - 1), center.y};
   for (Item &item: inventory.pendingDrops) {
      droppedItems.emplace_back(item, dropPosition.x, dropPosition.y);
   }
   inventory.pendingDrops.clear();
}

void GameState::pushDropTable(droptableid_t id) {
   DropTable &table = DropTables.get(id);
   for (Drop &drop: table.drops) {
      if (drop.dropChance == 1.0f || chancePrecise(drop.dropChance)) {
         Item item {randomInt(drop.dropMin, drop.dropMax), drop.item};
         inventory.placeItemOrDrop(item);
      }
   }
}

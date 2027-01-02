#include "game/gameState.hpp"
#include "game/menuState.hpp"
#include "mngr/data.hpp"
#include "mngr/fileio.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/input.hpp"
#include "SRU/particles.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"

// Constructors

GameState::GameState(const std::string &worldName) {
   buttonTexture = getTexture("button");
   vignetteTexture = getTexture("vignette");
   breakingTexture = getTexture("break_animation");
   bubbleTexture = getTexture("bubble_icon");
   heartTexture = getTexture("heart_icon");
   grayscaleShader = getShader("grayscale");
   playerBehavior.init();
   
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
   continueButton.init(buttonTexture, CENTER, "Continue");
   menuButton.init(buttonTexture, CENTER, "Save & Quit");
   pauseButton.init({0}, CENTER, "Pause");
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
   background.update(delta, delta, (phase == Phase::paused ? 0.0f : dt * timeSpeed * 0.66f));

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

   if (renderUI) {
      inventory.isCreativeEnabled = player.creative;
      inventory.update(dt, player.craftingStationsInRange, !console.input.typing);
   }
   calculateCameraBounds();

   if (phase != Phase::playing) {
      return;
   }

   // Update furniture
   Vector2 mousePos = GetScreenToWorld2D(GetMousePosition(), camera);
   Vector2 playerCenter = player.getCenter();

   float furnitureDt = (physics.ticks <= 0 ? 1e30f : dt / ((float)physics.ticks / DEFAULT_PHYSICS_TICKS));
   map.updateFurniture(player, physicsBounds, mousePos, furnitureDt);

   // Place and destroy blocks
   playerBehavior.update(map, player, inventory, mousePos, playerCenter, maxToolRange, dt);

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
   map.render(droppedItems, player, accumulator, background.fade, cameraBounds);
   drawParticles();

   if (phase == Phase::died) {
      EndMode2D();
      drawTexture(vignetteTexture, getWindowArea(), TOP_LEFT);
      drawTextResponsive(ChewyFont, V2(0.5f, 0.5f - 0.0278f), "YOU'VE DIED!", 120, CENTER, RED);
      drawTextResponsive(ChewyFont, V2(0.5f, 0.5f + 0.0278f), TextFormat("RESPAWNING IN %d...", int(timeToRespawn - deathTimer) + 1), 50, CENTER, RED);
      return;
   }

   // Render block preview
   Vector2 mousePos = GetScreenToWorld2D(GetMousePosition(), camera);
   playerBehavior.renderPreview(map, player, inventory, mousePos, player.getCenter(), maxToolRange);

   // Render block breaking preview
   if (player.breakTime != 0.0f) {
      int textureX = (player.breakTime / player.breakSpeed) * 5;
      int tsize = (breakingTexture.height);
      DrawTexturePro(breakingTexture, R4(textureX * tsize, 0, tsize, tsize), R4(playerBehavior.lastBreakingX, playerBehavior.lastBreakingY, 1, 1), V2(), 0, WHITE);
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
   if (!player.creative && renderUI) {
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
      drawText(ChewyFont, gridPosition(area, heartsPerRow, rows, heartsPerRow / 2, -1, CENTER_LEFT), TextFormat("HP: %d/%d", player.hearts, player.maxHearts), getFontSizeScaled(20));
   }

   // Render other game UI
   if (renderUI) {
      inventory.render();
   }

   if (phase != Phase::died) {
      console.render();
   }

   if (phase == Phase::paused) {
      continueButton.render();
      menuButton.render();
   }
   else if (renderUI) {
      pauseButton.render();
   }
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

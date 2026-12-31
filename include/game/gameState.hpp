#pragma once
#include "game/state.hpp"
#include "objs/console.hpp"
#include "objs/inventory.hpp"
#include "objs/parallax.hpp"
#include "objs/physics.hpp"
#include "objs/player.hpp"
#include "ui/button.hpp"

// Constants

constexpr inline float CAMERA_FOLLOW_SPEED = 0.416f;
constexpr inline float CAMERA_MIN_ZOOM = 12.5f;
constexpr inline float CAMERA_MAX_ZOOM = 200.0f;
constexpr inline float CAMERA_ZOOM_FACTOR = 0.2f;

constexpr inline float TIME_TO_RESPAWN = 10.0f;
constexpr inline float DEFAULT_PICKUP_RANGE = 2.0f;
constexpr inline float DEFAULT_TOOL_RANGE = 8.0f;
constexpr inline float ITEM_DROP_RANGE = 3.0f;

constexpr inline float PHYSICS_BOUNDS_SCALE = 1.5f;

// Gamestate

struct GameState: public State {
   GameState(const std::string &worldName);
   ~GameState();

   // Game state phases

   enum class Phase: unsigned char {playing, paused, died};

   // Update

   void update() override;
   void fixedUpdate() override;
   void updateResponsiveness() override;

   void updatePlaying();
   void updatePausing();
   void updateDying();

   // Other

   void render() override;
   State* change() override;

   void calculateCameraBounds();
   void pushDropTable(droptableid_t id);
   void pushPendingDroppedItems();

   // Members

   Map map;
   Player player;
   PhysicsHandler physics;
   Background background;

   Camera2D camera;
   Rectangle cameraBounds, physicsBounds;
   float cameraFollowSpeed = CAMERA_FOLLOW_SPEED;
   float minCameraZoom = CAMERA_MIN_ZOOM;
   float maxCameraZoom = CAMERA_MAX_ZOOM;

   Console console;
   Inventory inventory;
   Button continueButton, menuButton, pauseButton;

   std::vector<furnitureid_t> matchingSaplings;
   std::vector<DroppedItem> droppedItems;
   std::string worldName;
   Phase phase = Phase::playing;

   Furniture furniturePreview;
   furnitureid_t seedMixPick = 0;
   blockid_t oldBlockBelowPreview = 0;
   int previewOffsetX = 0;
   int previewOffsetY = 0;
   bool flippedPreviewX = false;

   float deathTimer = 0.0f;
   float timeToRespawn = TIME_TO_RESPAWN;
   float maxPickupRange = DEFAULT_PICKUP_RANGE;
   float maxToolRange = DEFAULT_TOOL_RANGE;
   float timeSpeed = 1.0f;

   // Assets

   Texture buttonTexture, vignetteTexture, breakingTexture, bubbleTexture, heartTexture;
   Shader grayscaleShader, waterPreviewShader;
   int waterPreviewTimeLocation = 0;
};

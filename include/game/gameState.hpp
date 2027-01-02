#pragma once
#include "game/state.hpp"
#include "objs/console.hpp"
#include "objs/inventory.hpp"
#include "objs/parallax.hpp"
#include "objs/physics.hpp"
#include "objs/player.hpp"
#include "objs/playerBehavior.hpp"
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
   void pushPendingDroppedItems();

   // Members

   Map map;
   Player player;
   PhysicsHandler physics;
   Background background;
   PlayerBehavior playerBehavior;

   Camera2D camera;
   Rectangle cameraBounds, physicsBounds;
   float cameraFollowSpeed = CAMERA_FOLLOW_SPEED;
   float minCameraZoom = CAMERA_MIN_ZOOM;
   float maxCameraZoom = CAMERA_MAX_ZOOM;

   Console console;
   Inventory inventory;
   Button continueButton, menuButton, pauseButton;

   std::vector<DroppedItem> droppedItems;
   std::string worldName;
   Phase phase = Phase::playing;

   float deathTimer = 0.0f;
   float timeToRespawn = TIME_TO_RESPAWN;
   float maxPickupRange = DEFAULT_PICKUP_RANGE;
   float maxToolRange = DEFAULT_TOOL_RANGE;
   float timeSpeed = 1.0f;
   bool renderUI = true;

   // Assets

   Texture buttonTexture, vignetteTexture, breakingTexture, bubbleTexture, heartTexture;
   Shader grayscaleShader;
};

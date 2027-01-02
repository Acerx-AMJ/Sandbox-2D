#pragma once
#include "objs/map.hpp"
#include <limits>

// Constants

constexpr inline int MAX_BREATH = 100;
constexpr inline int STARTING_HEALTH = 100;
constexpr inline float DEFAULT_BLOCK_PLACEMENT_SPEED = 0.1f;
constexpr inline float WALL_PLACEMENT_SPEED_MULTIPLIER = 0.75f; // the less the faster

// Player

struct Player {
   void init();
   void respawn();

   // Update

   void update(Map &map, float dt);
   void updateStep(Map &map, float dt);
   float updateMovement(float dt);
   void updateCollisions(Map &map, float dt, float gravityGain);
   void updateAnimation(float dt);

   // Interaction

   void takeDamage(int damage, int critChance = 0, float critDamage = 0.0f);
   void handleRegeneration(float dt);
   void placeBlock(bool placingWall, float placeSpeed);

   // Render

   void render() const;

   // Getters

   Vector2 getCenter() const;
   Rectangle getBounds() const;

   // Members

   std::vector<int> liquidCounts;
   std::vector<char> craftingStationsInRange;

   Vector2 position, spawnPos, velocity, previousPosition, delta;
   bool blockInput = false;
   bool feetCollision = false;
   bool torsoCollision = false;
   int feetCollisionY = 0;

   bool onGround = false;
   bool shouldBounce = false;
   float coyoteTimer = 0.0f;
   float foxTimer = 0.0f;
   float maximumY = std::numeric_limits<float>::max();

   float waterMultiplier = 1.0f;
   float iceMultiplier = 1.0f;

   float fallTimer = 0.0f;
   float walkTimer = 0.0f;
   float jumpTimer = 0.0f;

   int walkFrame = 6;
   int frameX = 0;
   bool flipX = false;
   bool ignoreCollision = false;

   int breath = MAX_BREATH;
   int maxHearts = STARTING_HEALTH;
   float breathTimer = 0;
   float displayBreath = MAX_BREATH;
   float displayHearts = STARTING_HEALTH;
   int lastHearts = STARTING_HEALTH;
   int hearts = STARTING_HEALTH;

   float regenerationTimer = 0;
   float immunityFrame = 0.0f;
   float timeSinceLastDamage = 0.0f;
   float timeSpentRegenerating = 0.0f;
   float regenSpeedMultiplier = 1.0f;
   float regeneration = 15.0f;

   bool placedBlockAnimation = false;
   bool canPlaceBlock = true;
   float blockPlacementSpeed = DEFAULT_BLOCK_PLACEMENT_SPEED;
   float blockPlacementTimer = 0.0f;

   int breakAnimation = 0;
   bool breakingBlock = false;
   float breakTime = 0.0f;
   float breakSpeed = 0.0f;
   float toolBreakMultiplier = 1.0f;
   float breakAnimationTimer = 0.0f;
   itemid_t itemTexture = 0;

   bool creative = false;
   bool died = false;
};

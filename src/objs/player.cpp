#include "mngr/assets.hpp"
#include "objs/player.hpp"
#include "SRU/audio.hpp"
#include "SRU/random.hpp"
#include <SRU/render.hpp>
#include <SRU/util.hpp>
#include <raymath.h>
#include <cmath>

// Player's keybinds shouldn't overlap with any other keybinds in GameState. It
// should be non-blocking, so our input manager is not used here.

// Constants

constexpr static Vector2 PLAYER_SIZE = {1.8f, 2.7f};
constexpr static float PLAYER_FRAME_SIZE_X = 32;
constexpr static float PLAYER_FRAME_SIZE_Y = 48;

constexpr static float PLAYER_SPEED = 21.84f;
constexpr static float FLY_SPEED = 36.0f;
constexpr static float FAST_FLY_SPEED = 72.0f;
constexpr static float AIR_SPEED_MULTIPLIER = 0.6f;
constexpr static float JUMP_POWER = 45.24f;
constexpr static float GRAVITY = 100.8f;
constexpr static float MAX_GRAVITY = 80.0f;
constexpr static float GROUND_STICK_SPEED = 1.0f;
constexpr static float BOUNCE_MIN_SPEED = 30.0f;

constexpr static float ACCELERATION = 5.2f;
constexpr static float DECELERATION = 10.97f;
constexpr static float DISPLAY_SMOOTHING = 21.4f;

constexpr static float COYOTE_TIME = 0.1f;
constexpr static float FOX_TIME = 0.1f;
constexpr static float JUMP_TIME = 0.25f;

constexpr static float IMMUNITY_TIME = 0.4f;
constexpr static float TIME_TO_START_REGENERATING = 15.0f;
constexpr static float TIME_TO_RAMP_UP_REGENERATION = 10.0f;
constexpr static float REGENERATION_INTERVAL = 1.0f / 3.0f;
constexpr static float BREATH_INTERVAL = 1.0f / 6.0f;

constexpr static float MINIMUM_FALL_HEIGHT = 35.0f;
constexpr static float MAXIMUM_FALL_HEIGHT = 110.0f;
constexpr static float MAXIMUM_FALL_DAMAGE = 500.0f;
constexpr static float FIXED_UPDATE_DT = 1.0f / 60.0f;

// Helper functions

static float approach(float value, float target, float rate, float drag, float dt) {
   float keep = std::exp(-rate * FIXED_UPDATE_DT);
   float kept = drag * keep;
   if (kept >= 1.0f) {
      return value;
   }
   float goal = drag * (1.0f - keep) * target / (1.0f - kept);
   return goal + (value - goal) * std::pow(kept, dt / FIXED_UPDATE_DT);
}

// Constructors

void Player::init() {
   lastHearts = displayHearts = hearts = maxHearts;
   displayBreath = breath = MAX_BREATH;

   timeSinceLastDamage = IMMUNITY_TIME; // Prevent player from spawning in red
   delta = velocity = {0, 0};
   previousPosition = position;

   liquidCounts.resize(Liquids.count);
   craftingStationsInRange.resize((int)CraftingStationType::count);
}

void Player::respawn() {
   Vector2 oldSpawnPos = spawnPos;
   int oldMaxHearts = maxHearts;
   bool wasCreative = creative;
   *this = Player{};
   maxHearts = oldMaxHearts;
   init();
   timeSinceLastDamage = immunityFrame = 1.2f; // Give the player a second of immunity
   spawnPos = position = previousPosition = oldSpawnPos;
   creative = wasCreative;
}

// Update

void Player::update(Map &map, float dt) {
   lastHearts = hearts;
   Vector2 startPosition = position;
   int steps = std::max(1, (int)std::ceil(dt / FIXED_UPDATE_DT - 0.001f));

   for (int i = 0; i < steps; ++i) {
      updateStep(map, dt / steps);
   }
   delta = {position.x - startPosition.x, position.y - startPosition.y};
}

void Player::updateStep(Map &map, float dt) {
   std::fill(liquidCounts.begin(), liquidCounts.end(), 0);

   float gravityGain = updateMovement(dt);
   updateCollisions(map, dt, gravityGain);
   updateAnimation(dt);
   handleRegeneration(dt);
   previousPosition = position;

   immunityFrame -= dt;
   timeSinceLastDamage += dt * regenSpeedMultiplier;

   blockPlacementTimer -= dt;
   canPlaceBlock = (blockPlacementTimer <= 0.0f);

   displayHearts = damp(displayHearts, hearts, DISPLAY_SMOOTHING, dt);
   displayBreath = damp(displayBreath, breath, DISPLAY_SMOOTHING, dt);
}

float Player::updateMovement(float dt) {
   if (creative) {
      maximumY = position.y;

      float dirx = (!blockInput && IsKeyDown(KEY_D)) - (!blockInput && IsKeyDown(KEY_A));
      float diry = (!blockInput && IsKeyDown(KEY_S)) - (!blockInput && IsKeyDown(KEY_W));
      float speed = (IsKeyDown(KEY_LEFT_SHIFT) ? FAST_FLY_SPEED : FLY_SPEED);
      Vector2 normalized = Vector2Normalize({dirx, diry});

      // Do not give a fuck about ice while flying
      velocity.x = approach(velocity.x, normalized.x * speed, (dirx != 0 ? ACCELERATION : DECELERATION), waterMultiplier, dt);
      velocity.y = approach(velocity.y, normalized.y * speed, (diry != 0 ? ACCELERATION : DECELERATION), waterMultiplier, dt);

      if (dirx != 0) {
         flipX = (dirx == 1);
      }
      return 0.0f;
   }

   int directionX = (!blockInput && IsKeyDown(KEY_D)) - (!blockInput && IsKeyDown(KEY_A));

   // Handle gravity
   float gravityGain = 0.0f;
   if (!onGround) {
      float maxWaterMultiplier = (waterMultiplier != 1.0f ? waterMultiplier * 0.2f : waterMultiplier);
      float lastVelocity = velocity.y;
      velocity.y = std::min(velocity.y + GRAVITY * dt, MAX_GRAVITY * maxWaterMultiplier);
      gravityGain = std::max(0.0f, velocity.y - lastVelocity); // Not when liquids slow the fall
   } else if (!shouldBounce) {
      velocity.y = GROUND_STICK_SPEED;
   }

   // Handle movement
   float speedX = (onGround ? PLAYER_SPEED : PLAYER_SPEED * AIR_SPEED_MULTIPLIER);
   float rate = (directionX != 0 ? ACCELERATION : DECELERATION) * iceMultiplier;
   velocity.x = approach(velocity.x, directionX * speedX, rate, waterMultiplier, dt);

   // Handle jumping
   if (!onGround && (!blockInput && IsKeyDown(KEY_SPACE))) {
      foxTimer = FOX_TIME;
   } else {
      foxTimer -= dt;
   }

   if (onGround) {
      coyoteTimer = COYOTE_TIME;
   } else {
      coyoteTimer -= dt;
   }

   jumpTimer -= dt;
   if ((((!blockInput && IsKeyDown(KEY_SPACE)) && coyoteTimer > 0) || (onGround && foxTimer > 0)) && jumpTimer <= 0) {
      playSound("jump");
      coyoteTimer = 0.f;
      jumpTimer = JUMP_TIME;

      if (shouldBounce) {
         velocity.y += JUMP_POWER * 0.5f;
         gravityGain = 0.0f;
      } else {
         gravityGain = GRAVITY * dt;
         velocity.y = -JUMP_POWER + gravityGain;
      }
   }

   if (shouldBounce) {
      shouldBounce = false;
      velocity.y = std::abs(velocity.y) * -0.8f;
      gravityGain = 0.0f;
   }

   if (directionX != 0 ) {
      flipX = (directionX == 1);
   }
   return gravityGain;
}

// Update collisions

void Player::updateCollisions(Map &map, float dt, float gravityGain) {
   if (ignoreCollision) {
      ignoreCollision = false;
      return;
   }
   position.y += (velocity.y - gravityGain * 0.5f) * dt;

   bool wasOnGround = onGround;
   bool collisionY = false;
   bool canGoUpSlopes = true;
   int liquidsAboveHead = 0;
   int blocksInHeadX1 = 0;
   int blocksInHeadX2 = 0;
   int honeyTileCount = 0;
   int iceTileCount = 0;

   if (position.y < 0) {
      velocity.y = std::max(0.f, velocity.y);
      position.y = 0;
      canGoUpSlopes = onGround = false;
      collisionY = true;
   } else if (position.y > map.sizeY - PLAYER_SIZE.y) {
      position.y = map.sizeY - PLAYER_SIZE.y;
      onGround = collisionY = true;
   }

   int maxX = std::min(map.sizeX, int(position.x + PLAYER_SIZE.x) + 1);
   int maxY = std::min(map.sizeY, int(position.y + PLAYER_SIZE.y) + 1);

   for (int y = std::max(0, (int)position.y); y < maxY; ++y) {
      for (int x = std::max(0, (int)position.x); x < maxX; ++x) {
         if (map.isAnyLiquid(x, y) && map.getLiquidHeight(x, y) > PLAYER_LIQUID_TRESHOLD) {
            liquidCounts[map.getLiquidId(x, y)] += 1;
            liquidsAboveHead += (y <= position.y + 1.0f);
         }
         honeyTileCount += map.is(x, y, BlockType::sticky);

         bool isPlatform = (map.getBlock(x, y).platformOverride || map.is(x, y, BlockType::platform));
         if (isPlatform ? (!blockInput && IsKeyDown(KEY_S)) : !map.is(x, y, BlockType::solid)) {
            continue;
         }

         // Not necessary in both loops
         if (!isPlatform && y <= position.y + 1.0f) {
            blocksInHeadX1 += (x >= position.x + PLAYER_SIZE.x / 2.0f);
            blocksInHeadX2 += (x <  position.x + PLAYER_SIZE.x / 2.0f);
         }

         if (!CheckCollisionRecs({position.x, position.y, PLAYER_SIZE.x, PLAYER_SIZE.y}, {(float)x, (float)y, 1.f, 1.f})) {
            continue;
         }

         if (previousPosition.y >= y + 1.f && !isPlatform) {
            velocity.y = std::max(0.f, velocity.y);
            position.y = y + 1.f;
            collisionY = true;
            onGround = false;
         }

         if (previousPosition.y + PLAYER_SIZE.y <= y) {
            shouldBounce = (!onGround && map.is(x, y, BlockType::bouncy) && std::abs(velocity.y) > BOUNCE_MIN_SPEED);
            iceTileCount += map.is(x, y, BlockType::ice);

            position.y = y - PLAYER_SIZE.y;
            onGround = true;
            collisionY = true;
         }
      }
   }

   if (!torsoCollision && feetCollision && !(!blockInput && IsKeyDown(KEY_S))) {
      position.y = feetCollisionY - PLAYER_SIZE.y;
   }

   position.x += velocity.x * dt;

   Rectangle torso {position.x, position.y - 1.f, PLAYER_SIZE.x, PLAYER_SIZE.y};
   Rectangle feet {position.x, position.y + (PLAYER_SIZE.y - 1.f), PLAYER_SIZE.x, 1.f};
   torsoCollision = feetCollision = false;
   feetCollisionY = 0;

   position.x = Clamp(position.x, 0.f, map.sizeX - PLAYER_SIZE.x);
   maxX = std::min(map.sizeX, int(position.x + PLAYER_SIZE.x) + 1);
   maxY = std::min(map.sizeY, int(position.y + PLAYER_SIZE.y) + 1);

   for (int y = std::max(0, (int)position.y - 1); y < maxY; ++y) {
      for (int x = std::max(0, (int)position.x); x < maxX; ++x) {
         // Necessary to count in both loops for making the player stick to sticky walls
         if (map.isAnyLiquid(x, y) && map.getLiquidHeight(x, y) > PLAYER_LIQUID_TRESHOLD) {
            liquidCounts[map.getLiquidId(x, y)] += 1;
            liquidsAboveHead += (y <= position.y + 1.0f);
         }
         honeyTileCount += map.is(x, y, BlockType::sticky);

         if (!map.is(x, y, BlockType::solid) || map.is(x, y, BlockType::platform) || map.getBlock(x, y).platformOverride) {
            continue;
         }

         if (canGoUpSlopes && !feetCollision && CheckCollisionRecs(feet, {(float)x, (float)y, 1.f, 1.f})) {
            feetCollision = true;
            feetCollisionY = y;
         }

         if (!torsoCollision && (CheckCollisionRecs(torso, {(float)x, (float)y, 1.f, 1.f}) || position.y <= 0.f)) {
            torsoCollision = true;
         }

         if (!CheckCollisionRecs({position.x, position.y, PLAYER_SIZE.x, PLAYER_SIZE.y}, {(float)x, (float)y, 1.f, 1.f})) {
            continue;
         }

         if (previousPosition.x >= x + 1.f) {
            position.x = x + 1.f;
         }

         if (previousPosition.x + PLAYER_SIZE.x <= x) {
            position.x = x - PLAYER_SIZE.x;
         }
      }
   }

   position.x = Clamp(position.x, 0.f, map.sizeX - PLAYER_SIZE.x);
   position.y = Clamp(position.y, 0.f, map.sizeY - PLAYER_SIZE.y);

   // Apply damage to the player

   if (honeyTileCount > 0 && !onGround) {
      maximumY = std::min(maximumY, position.y);
   }

   bool inAnyLiquid = false;
   for (liquidid_t i = 1; i < liquidCounts.size(); ++i) {
      int count = liquidCounts[i];
      LiquidData &data = Liquids.get(i);
      
      if (count > 0) {
         inAnyLiquid = true;
         waterMultiplier = std::min(waterMultiplier, data.moveSpeedMultiplier);
      }

      if (count > 0 && !creative && data.damagePlayer) {
         takeDamage(randomInt(data.damageMin, data.damageMax), 25, 1.2f);
      }
   }

   if (!inAnyLiquid) {
      waterMultiplier = 1.0f;
   }

   // Ignore fall damage if player is touching liquids or didn't fall
   // from that great of a height
   if (!creative && !wasOnGround && onGround && !shouldBounce && !inAnyLiquid && position.y - maximumY >= MINIMUM_FALL_HEIGHT) {
      takeDamage(std::min(1.0f, ((position.y - maximumY) - MINIMUM_FALL_HEIGHT) / (MAXIMUM_FALL_HEIGHT - MINIMUM_FALL_HEIGHT)) * MAXIMUM_FALL_DAMAGE, 0, 0.0f);
   }

   bool breathTick = (breathTimer >= BREATH_INTERVAL);
   breathTimer += dt;
   if (breathTick) {
      breathTimer -= BREATH_INTERVAL;
   }

   if (!creative && breathTick) {
      if (liquidsAboveHead || (blocksInHeadX1 && blocksInHeadX2)) {
         breath = std::max(0, breath - 2);
      } else {
         breath = std::min(MAX_BREATH, breath + 1);
      }

      if (breath == 0) {
         takeDamage(randomInt(1, 6), 0, 0.0f);
      }
   }

   // Get other things right
   if (!collisionY) {
      onGround = false;
   }

   if (onGround) {
      iceMultiplier = (iceTileCount > 0 ? 0.2f : 1.0f);
      maximumY = std::numeric_limits<float>::max();
   } else {
      maximumY = std::min(maximumY, position.y);
      iceMultiplier = 1.0f;
   }
}

void Player::updateAnimation(float dt) {
   if (breakingBlock || placedBlockAnimation) {
      float breakTime = 0.2f / (toolBreakMultiplier == 0.0f ? 1.0f : toolBreakMultiplier);
      breakAnimationTimer += dt;

      while (breakAnimationTimer >= breakTime) {
         breakAnimationTimer -= breakTime;
         breakAnimation = (breakAnimation + 1) % 3;
         placedBlockAnimation = placedBlockAnimation && breakAnimation != 0;
      }
   } else {
      breakAnimation = 0;
   }

   if (creative) {
      frameX = 1;
      return;
   }

   if (!onGround) {
      fallTimer += dt;
      if (fallTimer >= 0.05f) {
         frameX = 1;
      }
      return;
   }

   fallTimer = 0.0f;
   if (position.x == previousPosition.x) {
      frameX = 0;
      return;
   }

   walkTimer += Clamp(std::abs(velocity.x) / PLAYER_SPEED, 0.1f, 1.5f) * dt;
   if (walkTimer >= 0.08f) {
      walkTimer -= 0.08f;

      int lastFrameX = frameX;
      frameX = (frameX + 1) % 10;

      if (frameX < 2) {
         frameX = 2;
      }

      if (frameX != lastFrameX && (frameX == 4 || frameX == 8)) {
         playSound("footstep", randomFloat(0.8f, 1.2f), 0.7f);
      }
   }
}

// Interaction

void Player::takeDamage(int damage, int critChance, float critDamage) {
   if (immunityFrame > 0.0f) {
      return;
   }
   playSound("hurt");
   bool critical = chance(critChance);
   int damageApplied = damage * (critical ? critDamage : 1.0f);

   hearts = std::max(0, hearts - damageApplied);
   immunityFrame = IMMUNITY_TIME;
   timeSinceLastDamage = timeSpentRegenerating = 0.0f;
}

void Player::handleRegeneration(float dt) {
   if (hearts == maxHearts) {
      return;
   }

   if (timeSinceLastDamage < TIME_TO_START_REGENERATING) {
      return;
   }

   timeSpentRegenerating += dt * regenSpeedMultiplier;
   regenerationTimer += dt;
   if (regenerationTimer < REGENERATION_INTERVAL) {
      return;
   }
   regenerationTimer -= REGENERATION_INTERVAL;

   hearts = std::min<int>(maxHearts, hearts + regeneration * std::min(1.0f, timeSpentRegenerating / TIME_TO_RAMP_UP_REGENERATION));
}

void Player::placeBlock(bool placingWall, float placeSpeed) {
   if (canPlaceBlock) {
      const float multiplier = (placingWall ? WALL_PLACEMENT_SPEED_MULTIPLIER : 1.0f);
      placedBlockAnimation = true;
      canPlaceBlock = false;
      blockPlacementTimer = blockPlacementSpeed * multiplier;
      toolBreakMultiplier = placeSpeed / multiplier;
   }
}

// Render

void Player::render() const {
   const Color drawColor = (timeSinceLastDamage <= 0.3f ? RED : WHITE);
   const float flippedFrameX = (flipX ? -PLAYER_FRAME_SIZE_X : PLAYER_FRAME_SIZE_X);

   // render the player
   drawTexture(Assets.playerTexture, position, PLAYER_SIZE, TOP_LEFT, drawColor, {frameX * PLAYER_FRAME_SIZE_X, 0.f, flippedFrameX, PLAYER_FRAME_SIZE_Y});
   drawTexture(Assets.playerTexture, position, PLAYER_SIZE, TOP_LEFT, drawColor, {PLAYER_FRAME_SIZE_X * (breakingBlock || placedBlockAnimation ? 10 + breakAnimation : frameX), PLAYER_FRAME_SIZE_Y, flippedFrameX, PLAYER_FRAME_SIZE_Y});

   // offset X, offset Y, rotation
   constexpr static Vector3 toolData[] = {
      {6.5f / 8, 5.5f  / 8,  45.0f},
      {5.0f / 8, 8.0f  / 8,  0.0f},
      {3.5f / 8, 16.0f / 8, -45.0f},
   };

   if ((placedBlockAnimation || breakingBlock) && Items.isIDValid(itemTexture)) {
      const ItemData &item = Items.get(itemTexture);
      const float flip = (flipX ? -1.0f : 1.0f);
      const Vector2 toolSize = getItemSize(itemTexture, V2(item.actionSizeMultiplier));
      const Vector3 tool = toolData[breakAnimation];
      const Vector2 toolPos = {position.x + PLAYER_SIZE.x * 0.5f + tool.x * flip, position.y + tool.y};
      drawTexture(item.texture, toolPos, toolSize, V2(!flipX, 1.0f), WHITE, R4(0, 0, flip * item.texture.width, item.texture.height), flip * tool.z);
   }
}

// Getters

Vector2 Player::getCenter() const {
   return {position.x + PLAYER_SIZE.x / 2.0f, position.y + PLAYER_SIZE.y / 2.0f};
}

Rectangle Player::getBounds() const {
   return {position.x, position.y, PLAYER_SIZE.x, PLAYER_SIZE.y};
}

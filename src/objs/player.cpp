#include "game/state.hpp"
#include "objs/player.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/random.hpp"
#include <SRU/render.hpp>
#include <SRU/util.hpp>
#include <raymath.h>

// Player's keybinds shouldn't overlap with any other keybinds in GameState. It
// should be non-blocking, so our input manager is not used here.

// Constants

constexpr static Vector2 PLAYER_SIZE = {1.8f, 2.7f};
constexpr static float PLAYER_FRAME_SIZE_X = 32;
constexpr static float PLAYER_FRAME_SIZE_Y = 48;

constexpr static float PLAYER_SPEED = 0.364f;
constexpr static float FLY_SPEED = 0.6f;
constexpr static float FAST_FLY_SPEED = 1.2f;
constexpr static float AIR_SPEED_MULTIPLIER = 0.600f;
constexpr static float JUMP_POWER = 0.740f;
constexpr static float GRAVITY = 0.028f;
constexpr static float MAX_GRAVITY = 1.333f;
constexpr static float ACCELERATION = 0.083f;
constexpr static float DECELERATION = 0.167f;

constexpr static float COYOTE_TIME = 0.1f;
constexpr static float FOX_TIME = 0.1f;
constexpr static float JUMP_TIME = 0.25f;

constexpr static float IMMUNITY_TIME = 0.4f;
constexpr static float TIME_TO_START_REGENERATING = 15.0f;
constexpr static float TIME_TO_RAMP_UP_REGENERATION = 10.0f;
constexpr static int FRAMES_TO_REGENERATE_ONCE = 20;
constexpr static int FRAMES_TO_UPDATE_BREATH = 10;

constexpr static float MINIMUM_FALL_HEIGHT = 35.0f;
constexpr static float MAXIMUM_FALL_HEIGHT = 110.0f;
constexpr static float MAXIMUM_FALL_DAMAGE = 500.0f;

// Constructors

void Player::init() {
   lastHearts = displayHearts = hearts = maxHearts;
   displayBreath = breath = MAX_BREATH;

   timeSinceLastDamage = IMMUNITY_TIME; // Prevent player from spawning in red
   delta = velocity = {0, 0};
   previousPosition = position;

   texture = getTexture("player");
   liquidCounts.resize(Liquids.count);
   craftingStationsInRange.resize((int)CraftingStationType::count);
}

void Player::respawn() {
   Vector2 oldSpawnPos = spawnPos;
   int oldMaxHearts = maxHearts;
   *this = Player{};
   maxHearts = oldMaxHearts;
   init();
   timeSinceLastDamage = immunityFrame = 1.2f; // Give the player a second of immunity
   spawnPos = position = previousPosition = oldSpawnPos;
}

// Update

void Player::updatePlayer(Map &map) {
   lastHearts = hearts;
   std::fill(liquidCounts.begin(), liquidCounts.end(), 0);

   updateMovement();
   updateCollisions(map);
   updateAnimation();
   handleRegeneration();

   delta = {position.x - previousPosition.x, position.y - previousPosition.y};
   previousPosition = position;

   immunityFrame -= FIXED_UPDATE_DT;
   timeSinceLastDamage += FIXED_UPDATE_DT * regenSpeedMultiplier;

   blockPlacementTimer -= FIXED_UPDATE_DT;
   canPlaceBlock = (blockPlacementTimer <= 0.0f);

   displayHearts = Lerp(displayHearts, float(hearts), 0.3f);
   displayBreath = Lerp(displayBreath, float(breath), 0.3f);
}

void Player::updateMovement() {
   if (creative) {
      maximumY = position.y;

      float dirx = (!blockInput && IsKeyDown(KEY_D)) - (!blockInput && IsKeyDown(KEY_A));
      float diry = (!blockInput && IsKeyDown(KEY_S)) - (!blockInput && IsKeyDown(KEY_W));
      float speed = (IsKeyDown(KEY_LEFT_SHIFT) ? FAST_FLY_SPEED : FLY_SPEED);
      Vector2 normalized = Vector2Normalize({dirx, diry});

      // Do not give a fuck about ice while flying
      if (dirx != 0) {
         velocity.x = Lerp(velocity.x, normalized.x * speed, ACCELERATION);
      } else {
         velocity.x = Lerp(velocity.x, 0.0f, DECELERATION);
      }

      if (diry != 0) {
         velocity.y = Lerp(velocity.y, normalized.y * speed, ACCELERATION);
      } else {
         velocity.y = Lerp(velocity.y, 0.0f, DECELERATION);
      }

      // Do everything else
      velocity.x *= waterMultiplier;
      velocity.y *= waterMultiplier;

      if (dirx != 0) {
         flipX = (dirx == 1);
      }
      return;
   }

   int directionX = (!blockInput && IsKeyDown(KEY_D)) - (!blockInput && IsKeyDown(KEY_A));

   // Handle gravity
   if (!onGround) {
      float maxWaterMultiplier = (waterMultiplier != 1.0f ? waterMultiplier * 0.2f : waterMultiplier);
      velocity.y += GRAVITY;

      if (velocity.y >= MAX_GRAVITY * maxWaterMultiplier) {
         velocity.y = MAX_GRAVITY * maxWaterMultiplier;
      }
   } else if (!shouldBounce) {
      velocity.y = 0.001f; // Needed. Why?
   }

   // Handle movement
   if (directionX != 0) {
      float speedX = (onGround ? PLAYER_SPEED : PLAYER_SPEED * AIR_SPEED_MULTIPLIER);
      velocity.x = Lerp(velocity.x, directionX * speedX, ACCELERATION * iceMultiplier);
   } else {
      velocity.x = Lerp(velocity.x, 0.f, DECELERATION * iceMultiplier);
   }

   // Handle jumping
   if (!onGround && (!blockInput && IsKeyDown(KEY_SPACE))) {
      foxTimer = FOX_TIME;
   } else {
      foxTimer -= FIXED_UPDATE_DT;
   }

   if (onGround) {
      coyoteTimer = COYOTE_TIME;
   } else {
      coyoteTimer -= FIXED_UPDATE_DT;
   }

   jumpTimer -= FIXED_UPDATE_DT;
   if ((((!blockInput && IsKeyDown(KEY_SPACE)) && coyoteTimer > 0) || (onGround && foxTimer > 0)) && jumpTimer <= 0) {
      playSound("jump");
      coyoteTimer = 0.f;
      jumpTimer = JUMP_TIME;

      if (shouldBounce) {
         velocity.y += JUMP_POWER * 0.5f;
      } else {
         velocity.y = -JUMP_POWER;
      }
   }

   if (shouldBounce) {
      shouldBounce = false;
      velocity.y = std::abs(velocity.y) * -0.8f;
   }

   // Do everything else
   velocity.x *= waterMultiplier;
   // velocity.y *= std::min(1.0f, waterMultiplier * 1.6f);

   if (directionX != 0 ) {
      flipX = (directionX == 1);
   }
}

// Update collisions

void Player::updateCollisions(Map &map) {
   if (ignoreCollision) {
      ignoreCollision = false;
      return;
   }

   position.y += velocity.y;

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
            shouldBounce = (!onGround && map.is(x, y, BlockType::bouncy) && std::abs(velocity.y) > 0.5f);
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

   position.x += velocity.x;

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

   breathFrameCounter = (breathFrameCounter + 1) % FRAMES_TO_UPDATE_BREATH;
   if (!creative && breathFrameCounter == 0) {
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

void Player::updateAnimation() {
   if (breakingBlock || placedBlockAnimation) {
      float breakTime = 0.2f / (toolBreakMultiplier == 0.0f ? 1.0f : toolBreakMultiplier);
      breakAnimationTimer += FIXED_UPDATE_DT;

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
      fallTimer += FIXED_UPDATE_DT;
      if (fallTimer >= .05f) {
         frameX = 1;
      }
      return;
   }

   fallTimer = 0.f;
   if (position.x == previousPosition.x) {
      frameX = 0;
      return;
   }

   walkTimer += Clamp(std::abs(velocity.x) / PLAYER_SPEED, 0.1f, 1.5f) * FIXED_UPDATE_DT;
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

void Player::handleRegeneration() {
   if (hearts == maxHearts) {
      return;
   }

   if (timeSinceLastDamage < TIME_TO_START_REGENERATING) {
      return;
   }

   timeSpentRegenerating += FIXED_UPDATE_DT * regenSpeedMultiplier;
   regenerationFrameCounter = (regenerationFrameCounter + 1) % FRAMES_TO_REGENERATE_ONCE;
   if (regenerationFrameCounter != 0) {
      return;
   }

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

void Player::render(float accumulator) const {
   const Vector2 drawPos = Vector2Lerp(previousPosition, position, accumulator / FIXED_UPDATE_DT);
   const Color drawColor = (timeSinceLastDamage <= 0.3f ? RED : WHITE);
   const float flippedFrameX = (flipX ? -PLAYER_FRAME_SIZE_X : PLAYER_FRAME_SIZE_X);

   // render the player
   drawTexture(texture, drawPos, PLAYER_SIZE, TOP_LEFT, drawColor, {frameX * PLAYER_FRAME_SIZE_X, 0.f, flippedFrameX, PLAYER_FRAME_SIZE_Y});
   drawTexture(texture, drawPos, PLAYER_SIZE, TOP_LEFT, drawColor, {PLAYER_FRAME_SIZE_X * (breakingBlock || placedBlockAnimation ? 10 + breakAnimation : frameX), PLAYER_FRAME_SIZE_Y, flippedFrameX, PLAYER_FRAME_SIZE_Y});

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
      const Vector2 toolPos = {drawPos.x + PLAYER_SIZE.x * 0.5f + tool.x * flip, drawPos.y + tool.y};
      drawTexture(item.texture, toolPos, toolSize, V2(!flipX, 1.0f), WHITE, R4(0, 0, flip * item.texture.width, item.texture.height), flip * tool.z);
   }
}

// Getters

Vector2 Player::getCenter() const {
   return {position.x + PLAYER_SIZE.x / 2.f, position.y + PLAYER_SIZE.y / 2.f};
}

Rectangle Player::getBounds() const {
   return {position.x, position.y, PLAYER_SIZE.x, PLAYER_SIZE.y};
}

#include "objs/parallax.hpp"
#include "SRU/assets.hpp"
#include "SRU/random.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"
#include <array>
#include <cmath>
#include <string>
#include <vector>

// Constants

constexpr static float BACKGROUND_SPEED = 75.0f;
constexpr static float FOREGROUND_SPEED = 100.0f;

constexpr static int MOON_PHASE_COUNT = 8;
constexpr static float STAR_SIZE_MIN = 20.0f;
constexpr static float STAR_SIZE_MAX = 50.0f;
constexpr static Vector2 SUN_SIZE = {0.083f, 0.083f};
constexpr static Vector2 MOON_SIZE = {0.056f, 0.056f};

constexpr static Color SKY_COLOR_NIGHT = {30, 30, 30, 255};
constexpr static Color SKY_COLOR_DAY = {255, 255, 255, 255};
constexpr static Color BACKGROUND_TINT_NIGHT = {35, 35, 35, 255};
constexpr static Color BACKGROUND_TINT_DAY = {190, 190, 170, 255};
constexpr static Color FOREGROUND_TINT_NIGHT = {40, 40, 40, 255};
constexpr static Color FOREGROUND_TINT_DAY = {210, 210, 190, 255};

typedef std::vector<std::string> s;
static const std::array<s, (size_t)MapGenerator::Biome::count> BIOME_BACKGROUND_TEXTURES {
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // plains
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // forest
   s{"mountains_m1", "mountains_m2", "mountains_m3"},                             // mountains
   s{"mountains_sand1", "mountains_sand2", "mountains_sand3", "mountains_sand4"}, // oasis
   s{"mountains_sand1", "mountains_sand2", "mountains_sand3", "mountains_sand4"}, // desert
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // tundra
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // jungle
};

static const std::array<s, (size_t)MapGenerator::Biome::count> BIOME_FOREGROUND_TEXTURES {
   s{"bg_trees1", "bg_trees2", "bg_trees3", "bg_trees4"},   // plains
   s{"bg_trees1", "bg_trees2", "bg_trees3", "bg_trees4"},   // forest
   s{"bg_trees1", "bg_trees2"},                             // mountains
   s{"bg_trees_sand1", "bg_trees_sand2", "bg_trees_sand3"}, // oasis
   s{"bg_trees_sand1", "bg_trees_sand2", "bg_trees_sand3"}, // desert
   s{"bg_trees1", "bg_trees2", "bg_trees3", "bg_trees4"},   // tundra
   s{"bg_trees1", "bg_trees2", "bg_trees3", "bg_trees4"},   // jungle
};

// Constructor

void Background::init() {
   sunTexture = getTexture("sun");
   moonTexture = getTexture("moon");
   starsTexture = getTexture("stars");
   skyTexture = getTexture("sky");

   setBackground(MapGenerator::Biome(randomIndex((size_t)MapGenerator::Biome::count)));
   update(0, 0, 0);
}

// Update

float Background::getFadeStrengthBasedOnTime() const {
   if (currentTime >= 45.0f && currentTime <= 135.0f) {
      return 0.0f;
   } else if (currentTime >= 225.0f && currentTime <= 315.0f) {
      return 1.0f;
   } else if (currentTime >= 315.0f) {
      return 1.0f - (currentTime - 315.0f) / 90.0f;
   } else if (currentTime <= 45.0f) {
      return 1.0f - (currentTime + 45.0f) / 90.0f;
   } else if (currentTime >= 135.0f && currentTime <= 225.0f) {
      return (currentTime - 135.0f) / 90.f;
   }
   return 1.0f;
}

void Background::setBackground(MapGenerator::Biome biome) {
   if (biome != this->biome || !IsTextureValid(bgTexture) || !IsTextureValid(fgTexture)) {
      bgTexture = getTexture(randomElement(BIOME_BACKGROUND_TEXTURES[(size_t)biome]));
      fgTexture = getTexture(randomElement(BIOME_FOREGROUND_TEXTURES[(size_t)biome]));   
   }
   this->biome = biome;
}

void Background::update(float bgSpeed, float fgSpeed, float daySpeed) {
   float screenWidth = GetScreenWidth();
   bool wasNight = isNight;
   int prevMoonPhase = moonPhase;

   // Update parallax backgrounds
   bgProgress -= bgSpeed * BACKGROUND_SPEED;
   fgProgress -= fgSpeed * FOREGROUND_SPEED;
   
   if (bgProgress <= -screenWidth) {
      bgProgress = 0.f;
   }
   if (bgProgress > 0.f) {
      bgProgress = -screenWidth;
   }

   if (fgProgress <= -screenWidth) {
      fgProgress = 0.f;
   }
   if (fgProgress > 0.f) {
      fgProgress = -screenWidth;
   }

   // Update night
   currentTime = std::fmod(currentTime + daySpeed, 360.0f);
   isNight = (currentTime >= 180.0f);

   if ((wasNight && !isNight) || moonPhase < 0) {
      moonPhase = (moonPhase + 1) % MOON_PHASE_COUNT;
   }

   fade = getFadeStrengthBasedOnTime();

   // Create stars
   if (prevMoonPhase != moonPhase) {
      starCount = randomInt(STAR_COUNT_MIN, STAR_COUNT_MAX);
      for (int i = 0; i < starCount; ++i) {
         BackgroundStar &star = stars[i];
         star.size = randomV2Value(STAR_SIZE_MIN, STAR_SIZE_MAX);
         star.position = V2(randomFloat(0.0f, 1.0f), randomFloat(0.0f, 0.5f));
         star.frameX = randomInt(0, 7);
      }
   }
}

// Render

void Background::render() {
   Vector2 screenSize = getWindowSize();
   Vector2 origin = getOrigin(screenSize);

   // Draw the sky
   drawTexture(skyTexture, getWindowArea(), TOP_LEFT, ColorLerp(SKY_COLOR_DAY, SKY_COLOR_NIGHT, fade));

   for (int i = 0; i < starCount; ++i) {
      BackgroundStar &star = stars[i];
      drawTexture(starsTexture, R4(star.position * screenSize, star.size), TOP_LEFT, Fade(WHITE, 0.5f - (1.0f - fade)), R4(star.frameX * starsTexture.height, 0.0f, starsTexture.height, starsTexture.height));
   }

   // Draw either moon or sun based on the time
   if (isNight) {
      Vector2 position = {origin.x, screenSize.y};
      Vector2 size = mapRatioToArea(MOON_SIZE, WINDOW_AREA, CUBIC_RATIO);
      drawTexture(moonTexture, R4(position, size), origin / size, WHITE, R4(moonPhase * moonTexture.height, 0.0f, moonTexture.height, moonTexture.height), currentTime - 180.0f);
   } else {
      Vector2 position = {origin.x, screenSize.y};
      Vector2 size = mapRatioToArea(SUN_SIZE, WINDOW_AREA, CUBIC_RATIO);
      drawTexture(sunTexture, R4(position, size), origin / size, WHITE, FULL_SOURCE, currentTime);
   }

   // Draw backgrounds
   if (IsTextureValid(bgTexture)) {
      Color bgColor = ColorLerp(BACKGROUND_TINT_DAY, BACKGROUND_TINT_NIGHT, fade);
      drawTexture(bgTexture, {bgProgress, 0.0f}, screenSize, TOP_LEFT, bgColor);
      drawTexture(bgTexture, {screenSize.x + bgProgress, 0}, screenSize, TOP_LEFT, bgColor);
   }

   if (IsTextureValid(fgTexture)) {
      Color fgColor = ColorLerp(FOREGROUND_TINT_DAY, FOREGROUND_TINT_NIGHT, fade);
      drawTexture(fgTexture, {fgProgress, 0}, screenSize, TOP_LEFT, fgColor);
      drawTexture(fgTexture, {screenSize.x + fgProgress, 0}, screenSize, TOP_LEFT, fgColor);
   }
}

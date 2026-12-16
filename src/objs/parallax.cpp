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

typedef std::vector<std::string> s;
static inline const std::array<s, (size_t)MapGenerator::Biome::count> biomeBackgroundTextures {
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // plains
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // forest
   s{"mountains_m1", "mountains_m2", "mountains_m3"},                             // mountains
   s{"mountains_sand1", "mountains_sand2", "mountains_sand3", "mountains_sand4"}, // oasis
   s{"mountains_sand1", "mountains_sand2", "mountains_sand3", "mountains_sand4"}, // desert
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // tundra
   s{"mountains1", "mountains2", "mountains3", "mountains4", "mountains5"},       // jungle
};

static inline const std::array<s, (size_t)MapGenerator::Biome::count> biomeForegroundTextures {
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
      bgTexture = getTexture(randomElement(biomeBackgroundTextures[(size_t)biome]));
      fgTexture = getTexture(randomElement(biomeForegroundTextures[(size_t)biome]));   
   }
   this->biome = biome;
}

void Background::update(float bgSpeed, float fgSpeed, float daySpeed) {
   float screenWidth = GetScreenWidth();
   bool wasNight = isNight;
   int prevMoonPhase = moonPhase;

   // Update parallax backgrounds
   bgProgress -= bgSpeed * parallaxBgSpeed;
   fgProgress -= fgSpeed * parallaxFgSpeed;
   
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
      moonPhase = (moonPhase + 1) % moonPhaseCount;
   }

   fade = getFadeStrengthBasedOnTime();

   // Create stars
   if (prevMoonPhase != moonPhase) {
      starCount = randomInt(starCountMin, starCountMax);
      for (int i = 0; i < starCount; ++i) {
         BackgroundStar &star = stars[i];
         star.size = randomV2Value(starSizeMin, starSizeMax);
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
   drawTexture(skyTexture, getWindowArea(), TOP_LEFT, ColorLerp(skyColorDay, skyColorNight, fade));

   for (int i = 0; i < starCount; ++i) {
      BackgroundStar &star = stars[i];
      drawTexture(starsTexture, R4(star.position * screenSize, star.size), TOP_LEFT, Fade(WHITE, 0.5f - (1.0f - fade)), R4(star.frameX * starsTexture.height, 0.0f, starsTexture.height, starsTexture.height));
   }

   // Draw either moon or sun based on the time
   if (isNight) {
      Vector2 position = {origin.x, screenSize.y};
      Vector2 size = mapRatioToArea(moonSize, WINDOW_AREA, CUBIC_RATIO);
      drawTexture(moonTexture, R4(position, size), origin / size, WHITE, R4(moonPhase * moonTexture.height, 0.0f, moonTexture.height, moonTexture.height), currentTime - 180.0f);
   } else {
      Vector2 position = {origin.x, screenSize.y};
      Vector2 size = mapRatioToArea(sunSize, WINDOW_AREA, CUBIC_RATIO);
      drawTexture(sunTexture, R4(position, size), origin / size, WHITE, FULL_SOURCE, currentTime);
   }

   // Draw backgrounds
   if (IsTextureValid(bgTexture)) {
      Color bgColor = ColorLerp(backgroundTintDay, backgroundTintNight, fade);
      drawTexture(bgTexture, {bgProgress, 0.0f}, screenSize, TOP_LEFT, bgColor);
      drawTexture(bgTexture, {screenSize.x + bgProgress, 0}, screenSize, TOP_LEFT, bgColor);
   }

   if (IsTextureValid(fgTexture)) {
      Color fgColor = ColorLerp(foregroundTintDay, foregroundTintNight, fade);
      drawTexture(fgTexture, {fgProgress, 0}, screenSize, TOP_LEFT, fgColor);
      drawTexture(fgTexture, {screenSize.x + fgProgress, 0}, screenSize, TOP_LEFT, fgColor);
   }
}

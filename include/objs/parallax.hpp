#pragma once
#include "objs/generation.hpp"
#include <raylib.h>

// Constants

constexpr inline float parallaxBgSpeed = 75.0f;
constexpr inline float parallaxFgSpeed = 100.0f;

constexpr int starCountMin = 10;
constexpr int starCountMax = 50;
constexpr int moonPhaseCount = 8;
constexpr float starSizeMin = 20.0f;
constexpr float starSizeMax = 50.0f;
constexpr Vector2 sunSize = {0.083f, 0.083f};
constexpr Vector2 moonSize = {0.056f, 0.056f};

constexpr Color skyColorNight = {30, 30, 30, 255};
constexpr Color skyColorDay = {255, 255, 255, 255};
constexpr Color backgroundTintNight = {35, 35, 35, 255};
constexpr Color backgroundTintDay = {190, 190, 170, 255};
constexpr Color foregroundTintNight = {40, 40, 40, 255};
constexpr Color foregroundTintDay = {210, 210, 190, 255};

// Parallax background

struct BackgroundStar {
   Vector2 size, position;
   int frameX = 0;
};

struct Background {
   void init();

   // Update

   float getFadeStrengthBasedOnTime() const;
   void setBackground(MapGenerator::Biome biome);
   void update(float bgSpeed, float fgSpeed, float daySpeed);

   // Render

   void render();

   BackgroundStar stars[starCountMax];
   int starCount = 0; // stars range from starCountMin to starCountMax
   float fgProgress = 0.0f;
   float bgProgress = 0.0f;
   float currentTime = 0.0f;
   float fade = 0.0f;
   int moonPhase = -1;
   bool isNight = false;
   MapGenerator::Biome biome;
   Texture bgTexture = {0};
   Texture fgTexture = {0};
   Texture sunTexture, moonTexture, starsTexture, skyTexture;
};

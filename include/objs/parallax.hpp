#pragma once
#include "objs/generation.hpp"
#include <raylib.h>

// Constants

constexpr inline int STAR_COUNT_MIN = 10;
constexpr inline int STAR_COUNT_MAX = 50;

// Parallax background

struct BackgroundStar {
   Vector2 size, position;
   int frameX = 0;
};

struct Background {
   void init();

   float getFadeStrengthBasedOnTime() const;
   void setBackground(MapGenerator::Biome biome);
   void update(float bgSpeed, float fgSpeed, float daySpeed);

   void render();

   // Members

   BackgroundStar stars[STAR_COUNT_MAX];
   int starCount = 0; // Stars range from STAR_COUNT_MIN to STAR_COUNT_MAX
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

#pragma once
#include "objs/generation.hpp"
#include <raylib.h>

void initBackground();
void resetBackground();
void drawBackground(float bgSpeed, float fgSpeed, float daySpeed);

int getMoonPhase();
float getTimeOfDay();

void setMoonPhase(int moonPhase);
void setTimeOfDay(float timeOfDay);

Color getLightBasedOnTime();
void setCurrentBackgroundBiome(MapGenerator::Biome biome);

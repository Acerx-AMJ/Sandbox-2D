#pragma once
#include "SRU/random.hpp"
#include "objs/map.hpp"
#include <atomic>
#include <mutex>
#include <string>

struct MapGenerator {
   enum class Biome { plains, forest, mountains, desert_oasis, desert, tundra, jungle, count };
   enum class BiomeWarmth { cold, warm, hot };

   MapGenerator(const std::string &name, int sizeX, int sizeY, std::mutex &infoTextMutex, std::string &infoText, float &progress);

   // Generation functions

   void generate();
   void generateTerrain();
   void generateWater();
   void generateDebri();
   void generateTrees();

   // Find a perfect spawn location for the player

   Vector2 findPlayerSpawnLocation();

   // Getter functions

   Biome getBiome(int x);

   // Other functions

   void setInfo(const std::string &text, float progress);

   // Members

   std::mutex &infoTextMutex;
   std::string &infoText;
   float &progress;

   std::vector<int> rockStartHeights;
   std::string name;
   Map map;

   std::atomic<bool> isCompleted = false;

   Noise biomeTemperatureNoise;
   Noise biomeMoistureNoise;
   Noise heightNoise;
   Noise sandDebriNoise;
   Noise dirtDebriNoise;
   Noise oreNoise1;
   Noise oreNoise2;
};

// This is so cheap that it is useless to do it in a different thread
void generateFlatWorld(const std::string &name, int sizeX, int sizeY);

#include "mngr/fileio.hpp"
#include "objs/generation.hpp"
#include "SRU/audio.hpp"
#include "SRU/random.hpp"
#include <array>
#include <raymath.h>
#include <thread>

// Constants

constexpr static float START_Y = 0.5f;
constexpr static float SEA_LEVEL = 0.475f;
constexpr static float TIER_2_ORE_START = 0.55f;

constexpr static int ROCK_OFFSET_START = 12;
constexpr static int ROCK_OFFSET_MIN = 5;
constexpr static int ROCK_OFFSET_MAX = 25;
constexpr static int MAX_WATER_LENGTH = 60;

// Biome data

struct BiomeData {
   int hmin[5];
   int hmax[5];
   int rng;
   float highestPoint, lowestPoint;
   int treeRate;
   std::string top;
   std::string bottom;
   MapGenerator::BiomeWarmth wamth;
};

static const std::array<BiomeData, (size_t)MapGenerator::Biome::count> BIOME_DATA {{
   {{-2, -1, 0, 0, 0},   {0, 0, 0, 1, 2}, 20, .3f,  .45f, 2,  "grass",        "dirt",  MapGenerator::BiomeWarmth::warm}, // Plains
   {{-3, -2, -1, 0, 0},  {0, 0, 1, 2, 3}, 80, .2f,  .5f,  90, "grass",        "dirt",  MapGenerator::BiomeWarmth::warm}, // Forest
   {{-7, -5, -3, -2, 0}, {0, 2, 3, 5, 7}, 80, .05f, .45f, 1,  "stone",        "stone", MapGenerator::BiomeWarmth::cold}, // Mountains
   {{-1, -1, 0, 0, 0},   {0, 0, 1, 1, 1}, 15, .3f,  .45f, 60, "sand",         "sand",  MapGenerator::BiomeWarmth::hot},  // Desert oasis
   {{-1, -1, 0, 0, 0},   {0, 0, 1, 1, 1},  5, .3f,  .45f, 2,  "sand",         "sand",  MapGenerator::BiomeWarmth::hot},  // Desert
   {{-3, -2, -1, 0, 0},  {0, 0, 1, 2, 3}, 80, .2f,  .5f,  80, "snow",         "snow",  MapGenerator::BiomeWarmth::cold}, // Tundra
   {{-3, -2, -1, 0, 0},  {0, 0, 1, 2, 3}, 80, .2f,  .5f,  95, "jungle_grass", "mud",   MapGenerator::BiomeWarmth::hot},  // Jungle
}};

// Constructors

MapGenerator::MapGenerator(const std::string &name, int sizeX, int sizeY, std::mutex &infoTextMutex, std::string &infoText, float &progress)
   : infoTextMutex(infoTextMutex), infoText(infoText), progress(progress), name(name) {
   map.sizeX = sizeX;
   map.sizeY = sizeY;
   map.initThreadSafe();
   setInfo("Initializing...", 0.0f);
}

// Generation functions

void MapGenerator::generate() {
   map.initContainers(); // Do expensive initialization in a thread
   rockStartHeights.resize(map.sizeX);

   generateTerrain();
   generateDebri();
   generateWater();
   generateTrees();

   const Vector2 spawnLocation = findPlayerSpawnLocation();

   setInfo("Saving to File...", 0.95f);
   saveWorldData(name, spawnLocation, spawnLocation, false, 100, 100, 100, 50.f, map, nullptr);

   setInfo("Generating Completed!", 1.0f);
   playSound("success");
   std::this_thread::sleep_for(std::chrono::milliseconds(500));
   isCompleted = true;
}

void MapGenerator::generateTerrain() {
   setInfo("Generating Terrain...", 0.1f);

   Biome current = Biome::plains, last = Biome::plains;
   int y = START_Y * map.sizeY;
   int rockOffset = ROCK_OFFSET_START, waterLength = 0;

   for (int x = 0; x < map.sizeX; ++x) {
      float value = Noise::contrast(heightNoise.fbm(4, 0.01f, x, y), 1.8f);
      last = current;
      current = getBiome(x);

      // Get different height increase/decrease based on the noise and the biome,
      // normal 2D perlin noise is better for top-down generation.

      const BiomeData &data = BIOME_DATA.at((int)current);
      const BiomeData &lastData = BIOME_DATA.at((int)last);

      int height = std::min(4, int(value * 5.0f));
      y += randomInt(data.hmin[height], data.hmax[height]);

      // 2 is the middle point in our data
      if ((height == 2 && chance(data.rng)) || height != 2) {
         y += randomInt(-1, 1);
      }

      if (y > map.sizeY * SEA_LEVEL) {
         waterLength += 1;
      } else {
         waterLength = 0;
      }

      if (y < map.sizeY * data.highestPoint) {
         y += data.hmax[4];
      }

      if (y > map.sizeY * data.lowestPoint || waterLength >= MAX_WATER_LENGTH) {
         y += data.hmin[randomInt(0, 2)];
      }

      y = std::clamp(y, 0, map.sizeY - 1);
      rockOffset = std::clamp(rockOffset, ROCK_OFFSET_MIN, ROCK_OFFSET_MAX);

      // Generate grass, dirt and stone

      map.setBlock(x, y, (last != current && chance(50) ? lastData.top : data.top));
      for (int yy = y + 1; yy < map.sizeY; ++yy) {
         if (yy - y < rockOffset) {
            const std::string &block = (last != current && chance(50) ? lastData.bottom : data.bottom);
            map.setBlock(x, yy, block);

            if (block != "sand" && block != "snow") {
               map.setWall(x, yy, block);
            }
         } else {
            rockStartHeights[x] = yy;
            map.setColumnFromPoint(x, yy, "stone");
            break;
         }
      }
   }
}

void MapGenerator::generateWater() {
   setInfo("Filling Water...", 0.75f);

   int seaY = map.sizeY * SEA_LEVEL;
   blockid_t iceid = Blocks.getID("ice");
   liquidid_t waterid = Liquids.getID("water");

   for (int x = 0; x < map.sizeX; ++x) {
      for (int y = seaY; y < map.sizeY && map.isEmpty(x, y); ++y) {
         if (y == seaY && BIOME_DATA[(int)getBiome(x)].wamth == BiomeWarmth::cold) {
            map.setBlock(x, y, iceid);
         } else {
            map.setLiquid(x, y, waterid, MAX_LIQUID_LAYERS);
         }
      }
   }
}

void MapGenerator::generateDebri() {
   setInfo("Generating Debri and Ores...", 0.5f);

   blockid_t clayid = Blocks.getID("clay");
   blockid_t dirtid = Blocks.getID("dirt");
   blockid_t sandid = Blocks.getID("sand");
   blockid_t rockid = Blocks.getID("rock");
   blockid_t coalid = Blocks.getID("coal_ore");
   blockid_t ironid = Blocks.getID("iron_ore");
   blockid_t goldid = Blocks.getID("gold_ore");
   blockid_t mythid = Blocks.getID("mythril_ore");

   int tier2OreY = TIER_2_ORE_START * map.sizeY;

   for (int x = 0; x < map.sizeX; ++x) {
      for (int y = rockStartHeights[x]; y < map.sizeY; ++y) {
         float value = Noise::contrast(dirtDebriNoise.fbm(3, 0.05f, x, y), 1.8f);
         float t = y / float(map.sizeY - 1);
         float debrisScale = Lerp(1.0f, 0.4f, t);
         float oreScale = Lerp(1.0f, 1.75f, t);

         // Debris
         if (value >= 1.0f - 0.4f * debrisScale) {
            map.setBlock(x, y, dirtid);
         } else if (value <= 0.3f * debrisScale) {
            map.setBlock(x, y, clayid);
         } else {

         // Sand and rock
         float value = Noise::contrast(sandDebriNoise.fbm(3, 0.05f, x, y), 1.8f);
         if (value >= 1.0f - 0.3f * debrisScale) {
            map.setBlock(x, y, sandid);
         } else if (value <= 0.25f * oreScale) {
            map.setBlock(x, y, rockid);
         } else {

         // Tier 1 ores (coal, iron)
         float value = Noise::contrast(oreNoise1.fbm(3, 0.1f, x, y), 1.8f);
         if (value >= 1.0f - 0.15f * oreScale) {
            map.setBlock(x, y, coalid);
         } else if (value <= 0.15f * oreScale) {
            map.setBlock(x, y, ironid);
         } else if (y >= tier2OreY) {

         // Tier 2 ores (gold, mythril)
         float value = Noise::contrast(oreNoise2.fbm(3, 0.125f, x, y), 1.8f);
         if (value >= 1.0f - 0.1f * oreScale) {
            map.setBlock(x, y, goldid);
         } else if (value <= 0.1f * oreScale) {
            map.setBlock(x, y, mythid);
         }

         }}} // Formatting
      }
   }
   rockStartHeights.clear();
}

void MapGenerator::generateTrees() {
   setInfo("Growing Trees...", 0.85f);

   float y = START_Y * map.sizeY + 1;
   int counter = 0, counterThreshold = 0;
   
   for (int x = 0; x < map.sizeX; ++x) {
      while (y < map.sizeY - 1 && (map.isEmpty(x, y + 1) || map.isFurniture(x, y + 1))) { y++; }
      while (y > 0 && !map.isEmpty(x, y)) { y--; }

      if (counter < counterThreshold || !chance(BIOME_DATA[(int)getBiome(x)].treeRate)) {
         counter++;
         continue;
      }
      blockid_t soilId = map.getRootBlockId(x, y + 1);
      bool sapling = (isSaplingSoil(soilId) && chance(5)) || (isSaplingSoil(soilId) && !isTreeSoil(soilId));
   
      if (sapling || isTreeSoil(soilId)) {
         furnitureid_t id = randomElement(sapling ? getSaplingsFromSoil(soilId) : getTreesFromSoil(soilId));
         generateFurniture(x, y - sapling * (Furnit.get(id).furnitureSize.y - 1), map, id, false);
      }
      counter = 0;
      counterThreshold = randomInt(1, 4);
   }
}

// Find a perfect spawn location for the player

Vector2 MapGenerator::findPlayerSpawnLocation() {
   setInfo("Finding Player Spawn Location...", 0.9f);
   float y = START_Y * map.sizeY + 1;
   int offset = 0;

   for (int x = map.sizeX / 2; x < map.sizeX && x >= 0; x = map.sizeX / 2 + offset) {
      while (y < map.sizeY - 1 && (map.isEmpty(x, y + 1) || map.isFurniture(x, y + 1))) { y++; }
      while (y > 0 && !map.isEmpty(x, y)) { y--; }

      bool valid = (map.isStable(x, y + 1) && map.isStable(x + 1, y + 1));
      for (int yy = 0; yy < 3; ++yy) {
         for (int xx = 0; xx < 2; ++xx) {
            if (!map.isEmpty(x + xx, y - yy)) {
               valid = false;
               goto breakOut;
            }
         }
      }
   breakOut:

      if (map.isLiquid(x, y + 1) || map.isLiquid(x + 1, y + 1)) {
         valid = false;
      }

      if (valid) {
         return {(float)x, y - 2}; // To avoid spawning the player in ground
      }
      offset = -offset + (offset > 0 ? -1 : 1); // Search for the closest spawn point to center
   }
   return {map.sizeX / 2.0f, 0.0f}; // Just drop the player down from the sky if no spawn points were found
}

// Other functions

MapGenerator::Biome MapGenerator::getBiome(int x) {
   float temperature = Noise::contrast(biomeTemperatureNoise.fbm(4, 0.004f, x), 1.8f);
   float moisture = Noise::contrast(biomeMoistureNoise.fbm(4, 0.004f, x), 1.8f);

   if (temperature < .35f) {
      // Cold biomes
      if (moisture < .5f) {
         return Biome::mountains;
      } else {
         return Biome::tundra;
      }
   } else if (temperature < .55f) {
      // Warm biomes
      if (moisture < .5f) {
         return Biome::plains;
      } else {
         return Biome::forest;
      }
   } else {
      // Hot biomes
      if (moisture < .35f) {
         return Biome::desert;
      } else if (moisture < .55f) {
         return Biome::desert_oasis;
      } else {
         return Biome::jungle;
      }
   }
}

void MapGenerator::setInfo(const std::string &text, float progress) {
   std::lock_guard<std::mutex> lock(infoTextMutex);
   infoText = text;
   this->progress = progress;
}

// Generate flat world

void generateFlatWorld(const std::string &name, int sizeX, int sizeY) {
   Map map;
   map.sizeX = sizeX;
   map.sizeY = sizeY;
   map.init();
   
   int startingPointY = START_Y * sizeY;
   int dirtEndY = (startingPointY + ROCK_OFFSET_START + 1) * sizeX;

   blockid_t grass = Blocks.getID("grass");
   blockid_t dirt = Blocks.getID("dirt");
   blockid_t stone = Blocks.getID("stone");

   map.fill(startingPointY * sizeX, sizeX, grass);
   map.fill((startingPointY + 1) * sizeX, sizeX * ROCK_OFFSET_START, dirt);
   map.fill(dirtEndY, (sizeX * sizeY) - dirtEndY, stone);

   map.fillWalls((startingPointY + 1) * sizeX, sizeX * ROCK_OFFSET_START, dirt);
   map.fillWalls(dirtEndY, (sizeX * sizeY) - dirtEndY, stone);

   Vector2 spawnLocation = {sizeX / 2.0f, startingPointY - 3.0f};
   saveWorldData(name, spawnLocation, spawnLocation, false, 100, 100, 100, 50.f, map, nullptr);
}

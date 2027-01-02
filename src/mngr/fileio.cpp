#include "mngr/fileio.hpp"
#include "mngr/data.hpp"
#include "game/gameState.hpp"
#include <filesystem>
#include <fstream>

// Please increment after any breaking changes to warn players about corrupted worlds
constexpr static int FILE_VERSION = 15;

// Save and load functions must follow the same data arrangement. save here takes in optional arguments since world generator
// does not have them
void saveWorldData(const std::string &name, const Vector2 &playerSpawnPosition, const Vector2 &position, bool creative, int breath, int hearts, int maxHearts, float zoom, const Map &map, const GameState *state) {
   auto begin = std::chrono::steady_clock::now();
   std::string filename = "data/worlds/" + name + ".s2d";
   std::ofstream file (filename, std::ios::binary);

   if (!file.is_open()) {
      log(ERROR, "saveWorldData: Failed to save world '%s'.\n", filename.c_str());
      return;
   }

   // Write basic data. we check for inventory here since freshly generated maps don't pass it. and there's no reason
   // to save the time and moon phase of the main menu.
   float timeOfDay = 37.5f; // 9.5 in console time
   int moonPhase = 0;
   float respawnTime = TIME_TO_RESPAWN;
   float pickupRange = DEFAULT_PICKUP_RANGE;
   float toolRange = DEFAULT_TOOL_RANGE;
   float blockPlacementSpeed = DEFAULT_BLOCK_PLACEMENT_SPEED;
   int physicsTicks = DEFAULT_PHYSICS_TICKS;
   float timeSpeed = 1.0f;
   bool lightingEnabled = true;
   bool liquidShaderEnabled = true;

   if (state) {
      timeOfDay = state->background.currentTime;
      moonPhase = state->background.moonPhase;
      respawnTime = state->timeToRespawn;
      pickupRange = state->maxPickupRange;
      toolRange = state->maxToolRange;
      blockPlacementSpeed = state->player.blockPlacementSpeed;
      physicsTicks = state->physics.ticks;
      timeSpeed = state->timeSpeed;
      lightingEnabled = state->map.lightingEnabled;
      liquidShaderEnabled = state->map.liquidShaderEnabled;
   }

   file.write(reinterpret_cast<const char*>(&FILE_VERSION), sizeof(FILE_VERSION));
   file.write(reinterpret_cast<const char*>(&playerSpawnPosition.x), sizeof(playerSpawnPosition.x));
   file.write(reinterpret_cast<const char*>(&playerSpawnPosition.y), sizeof(playerSpawnPosition.y));
   file.write(reinterpret_cast<const char*>(&position.x), sizeof(position.x));
   file.write(reinterpret_cast<const char*>(&position.y), sizeof(position.y));
   file.write(reinterpret_cast<const char*>(&creative), sizeof(creative));
   file.write(reinterpret_cast<const char*>(&breath), sizeof(breath));
   file.write(reinterpret_cast<const char*>(&hearts), sizeof(hearts));
   file.write(reinterpret_cast<const char*>(&maxHearts), sizeof(maxHearts));
   file.write(reinterpret_cast<const char*>(&map.sizeX), sizeof(map.sizeX));
   file.write(reinterpret_cast<const char*>(&map.sizeY), sizeof(map.sizeY));
   file.write(reinterpret_cast<const char*>(&zoom), sizeof(zoom));
   file.write(reinterpret_cast<const char*>(&timeOfDay), sizeof(timeOfDay));
   file.write(reinterpret_cast<const char*>(&moonPhase), sizeof(moonPhase));
   file.write(reinterpret_cast<const char*>(&respawnTime), sizeof(respawnTime));
   file.write(reinterpret_cast<const char*>(&pickupRange), sizeof(pickupRange));
   file.write(reinterpret_cast<const char*>(&toolRange), sizeof(toolRange));
   file.write(reinterpret_cast<const char*>(&blockPlacementSpeed), sizeof(blockPlacementSpeed));
   file.write(reinterpret_cast<const char*>(&physicsTicks), sizeof(physicsTicks));
   file.write(reinterpret_cast<const char*>(&timeSpeed), sizeof(timeSpeed));
   file.write(reinterpret_cast<const char*>(&lightingEnabled), sizeof(lightingEnabled));
   file.write(reinterpret_cast<const char*>(&liquidShaderEnabled), sizeof(liquidShaderEnabled));

   // Write inventory
   if (state) {
      file.write(reinterpret_cast<const char*>(state->inventory.items), REAL_INVENTORY_SLOTS * sizeof(Item));
   } else {
      Item item [REAL_INVENTORY_SLOTS];
      file.write(reinterpret_cast<const char*>(item), REAL_INVENTORY_SLOTS * sizeof(Item));
   }

   // Write console history
   size_t consoleHistorySize = (state ? state->console.history.size() : 0);
   file.write(reinterpret_cast<const char*>(&consoleHistorySize), sizeof(consoleHistorySize));
   if (state) {
      for (const std::string &string : state->console.history) {
         size_t size = string.size();
         file.write(reinterpret_cast<const char*>(&size), sizeof(size));
         file.write(reinterpret_cast<const char*>(string.data()), string.size());
      }
   }

   // Write the map
   int mapBlockCount = map.sizeX * map.sizeY;
   std::vector<blockid_t> blocks, walls;
   blocks.reserve(mapBlockCount);
   walls.reserve(mapBlockCount);

   // my dead ass simple compression algorithm that groups blocks together and writes the count and the ID. we then have
   // a super nice map.fill function to nicely fill these chunks after reading. since blockid_t is unsigned short and can
   // only hold a value up to 65k, we need to check against max. went from 9MB to ~250KB for a fresh world. a flat world
   // at creation is now under 1KB in size
   blockid_t lastBlock = (map.blocks.empty() ? 0 : map.blocks.front().id);
   blockid_t blockCount = 0;
   blockid_t blockMax = std::numeric_limits<blockid_t>::max();
   
   for (const Block &tile: map.blocks) {
      // basically set ID to 0 for ghost tiles (furniture). or get a corrupted world
      blockid_t id = (tile.tile == TileType::root) * tile.id;

      if (id == lastBlock && blockCount != blockMax) {
         blockCount += 1;
      }
      else {
         blocks.push_back(blockCount);
         blocks.push_back(lastBlock);
         lastBlock = id;
         blockCount = 1;
      }
   }
   blocks.push_back(blockCount);
   blocks.push_back(lastBlock);

   // do the same for walls...
   blockid_t lastWall = (map.walls.empty() ? 0 : map.walls.front().id);
   blockid_t wallCount = 0;
   blockid_t wallMax = std::numeric_limits<blockid_t>::max();

   for (const Wall &tile: map.walls) {
      if (tile.id == lastWall && wallCount != wallMax) {
         wallCount += 1;
      }
      else {
         walls.push_back(wallCount);
         walls.push_back(lastWall);
         lastWall = tile.id;
         wallCount = 1;
      }
   }
   walls.push_back(wallCount);
   walls.push_back(lastWall);

   // write size too since we have no idea how many chunks we'll get
   size_t blockSize = blocks.size();
   size_t wallSize = walls.size();
   file.write(reinterpret_cast<const char*>(&blockSize), sizeof(blockSize));
   file.write(reinterpret_cast<const char*>(&wallSize), sizeof(wallSize));
   file.write(reinterpret_cast<const char*>(blocks.data()), blocks.size() * sizeof(blockid_t));
   file.write(reinterpret_cast<const char*>(walls.data()), walls.size() * sizeof(blockid_t));

   // liquids are relatively scarce in the world, so 255 liquids per chunk is miniscule. we can optimize this just by saving
   // them as integers. flat maps will just save a single chunk of liquids, since they don't have any.
   std::vector<int> liquidHeights, liquidTypes;
   liquidHeights.reserve(mapBlockCount / 1000); // absurd to allocate all 1,5 million spots
   liquidTypes.reserve(mapBlockCount / 1000);

   // unlike we did for walls and blocks, we won't check for max here as 2 billion blocks is kind of a huge number. 2000x750
   // maps for comparison only have 1,5 million blocks. and they're pretty big.
   int lastLiquid = (map.liquidTypes.empty() ? 0 : map.liquidTypes.front());
   int liquidCount = 0;

   for (liquidid_t id: map.liquidTypes) {
      if (id == lastLiquid) {
         liquidCount += 1;
      }
      else {
         liquidTypes.push_back(liquidCount);
         liquidTypes.push_back(lastLiquid);
         lastLiquid = id;
         liquidCount = 1;
      }
   }
   liquidTypes.push_back(liquidCount);
   liquidTypes.push_back(lastLiquid);

   // do the same for liquid height...
   int lastLiquidHeight = (map.liquidHeights.empty() ? 0 : map.liquidHeights.front());
   int liquidHeightCount = 0;

   for (liquidlayer_t h: map.liquidHeights) {
      if (h == lastLiquidHeight) {
         liquidHeightCount += 1;
      }
      else {
         liquidHeights.push_back(liquidHeightCount);
         liquidHeights.push_back(lastLiquidHeight);
         lastLiquidHeight = h;
         liquidHeightCount = 1;
      }
   }
   liquidHeights.push_back(liquidHeightCount);
   liquidHeights.push_back(lastLiquidHeight);

   // and again write the size with the data.
   size_t liquidTypeSize = liquidTypes.size();
   size_t liquidHeightSize = liquidHeights.size();
   file.write(reinterpret_cast<const char*>(&liquidTypeSize), sizeof(liquidTypeSize));
   file.write(reinterpret_cast<const char*>(&liquidHeightSize), sizeof(liquidHeightSize));
   file.write(reinterpret_cast<const char*>(liquidTypes.data()), liquidTypes.size() * sizeof(int));
   file.write(reinterpret_cast<const char*>(liquidHeights.data()), liquidHeights.size() * sizeof(int));

   // Write the furniture

   // count how much furniture is actually valid
   size_t furnitureCount = 0;
   for (const Furniture &obj: map.furniture) furnitureCount += (obj.id != 0);
   file.write(reinterpret_cast<const char*>(&furnitureCount), sizeof(furnitureCount));

   for (const Furniture &obj: map.furniture) {
      if (obj.id == 0) continue; // we don't want any deleted furniture here.
      file.write(reinterpret_cast<const char*>(&obj.id), sizeof(obj.id));
      file.write(reinterpret_cast<const char*>(&obj.x), sizeof(obj.x));
      file.write(reinterpret_cast<const char*>(&obj.y), sizeof(obj.y));
      file.write(reinterpret_cast<const char*>(&obj.width), sizeof(obj.width));
      file.write(reinterpret_cast<const char*>(&obj.height), sizeof(obj.height));
      file.write(reinterpret_cast<const char*>(&obj.flipped), sizeof(obj.flipped));
      file.write(reinterpret_cast<const char*>(&obj.ivalue1), sizeof(obj.ivalue1));
      file.write(reinterpret_cast<const char*>(&obj.ivalue2), sizeof(obj.ivalue2));
      file.write(reinterpret_cast<const char*>(&obj.fvalue1), sizeof(obj.fvalue1));
      file.write(reinterpret_cast<const char*>(&obj.fvalue2), sizeof(obj.fvalue2));
      file.write(reinterpret_cast<const char*>(obj.pieces.data()), obj.pieces.size() * sizeof(FurniturePiece));
   }

   // Write dropped items
   size_t droppedItemCount = (state ? state->droppedItems.size() : 0);
   file.write(reinterpret_cast<const char*>(&droppedItemCount), sizeof(droppedItemCount));
   if (state) {
      file.write(reinterpret_cast<const char*>(state->droppedItems.data()), state->droppedItems.size() * sizeof(DroppedItem));
   }

   // everything's done
   auto end = std::chrono::steady_clock::now();
   file.close();
   size_t writeSize = std::filesystem::file_size(filename);
   log(INFO, "Successfully wrote %zuB (%zuKB) to '%s'. Took %ldms.\n", writeSize, writeSize / 1000, filename.c_str(), std::chrono::duration_cast<std::chrono::milliseconds>(end - begin).count());
}

void loadWorldData(const std::string &name, GameState &state) {
   auto begin = std::chrono::steady_clock::now();
   std::string filename = "data/worlds/" + name + ".s2d";
   std::ifstream file (filename, std::ios::binary);

   if (!file.is_open()) {
      log(ERROR, "loadWorldData: Failed to load world '%s'.\n", filename.c_str());
      return;
   }

   // Read basic data
   int versionOfFile = 0;
   file.read(reinterpret_cast<char*>(&versionOfFile), sizeof(versionOfFile));
   file.read(reinterpret_cast<char*>(&state.player.spawnPos.x), sizeof(state.player.spawnPos.x));
   file.read(reinterpret_cast<char*>(&state.player.spawnPos.y), sizeof(state.player.spawnPos.y));
   file.read(reinterpret_cast<char*>(&state.player.position.x), sizeof(state.player.position.x));
   file.read(reinterpret_cast<char*>(&state.player.position.y), sizeof(state.player.position.y));
   file.read(reinterpret_cast<char*>(&state.player.creative), sizeof(state.player.creative));
   file.read(reinterpret_cast<char*>(&state.player.breath), sizeof(state.player.breath));
   file.read(reinterpret_cast<char*>(&state.player.hearts), sizeof(state.player.hearts));
   file.read(reinterpret_cast<char*>(&state.player.maxHearts), sizeof(state.player.maxHearts));
   file.read(reinterpret_cast<char*>(&state.map.sizeX), sizeof(state.map.sizeX));
   file.read(reinterpret_cast<char*>(&state.map.sizeY), sizeof(state.map.sizeY));
   file.read(reinterpret_cast<char*>(&state.camera.zoom), sizeof(state.camera.zoom));
   file.read(reinterpret_cast<char*>(&state.background.currentTime), sizeof(state.background.currentTime));
   file.read(reinterpret_cast<char*>(&state.background.moonPhase), sizeof(state.background.moonPhase));
   file.read(reinterpret_cast<char*>(&state.timeToRespawn), sizeof(state.timeToRespawn));
   file.read(reinterpret_cast<char*>(&state.maxPickupRange), sizeof(state.maxPickupRange));
   file.read(reinterpret_cast<char*>(&state.maxToolRange), sizeof(state.maxToolRange));
   file.read(reinterpret_cast<char*>(&state.player.blockPlacementSpeed), sizeof(state.player.blockPlacementSpeed));
   file.read(reinterpret_cast<char*>(&state.physics.ticks), sizeof(state.physics.ticks));
   file.read(reinterpret_cast<char*>(&state.timeSpeed), sizeof(state.timeSpeed));
   file.read(reinterpret_cast<char*>(&state.map.lightingEnabled), sizeof(state.map.lightingEnabled));
   file.read(reinterpret_cast<char*>(&state.map.liquidShaderEnabled), sizeof(state.map.liquidShaderEnabled));
   state.map.init();

   // Read inventory
   file.read(reinterpret_cast<char*>(&state.inventory.items), REAL_INVENTORY_SLOTS * sizeof(Item));

   // Read console
   size_t historySize = 0;
   file.read(reinterpret_cast<char*>(&historySize), sizeof(historySize));
   state.console.history.resize(historySize);

   for (size_t i = 0; i < historySize; ++i) {
      size_t lineSize = 0;
      file.read(reinterpret_cast<char*>(&lineSize), sizeof(lineSize));
      
      std::string line;
      line.resize(lineSize);
      file.read(reinterpret_cast<char*>(line.data()), lineSize);
      state.console.history[i] = line;
   }

   // read map. check saveWorldData for the compression algorithm in use
   size_t blockSize = 0;
   size_t wallSize = 0;
   file.read(reinterpret_cast<char*>(&blockSize), sizeof(size_t));
   file.read(reinterpret_cast<char*>(&wallSize), sizeof(size_t));

   std::vector<blockid_t> blocks, walls;
   blocks.resize(blockSize);
   walls.resize(wallSize);

   file.read(reinterpret_cast<char*>(blocks.data()), blocks.size() * sizeof(blockid_t));
   file.read(reinterpret_cast<char*>(walls.data()), walls.size() * sizeof(blockid_t));

   int blockCounter = 0;
   for (size_t i = 0; i < blockSize; i += 2) {
      blockid_t count = blocks[i];
      blockid_t id = blocks[i+1];
      state.map.fill(blockCounter, count, id);
      blockCounter += count;
   }

   int wallCounter = 0;
   for (size_t i = 0; i < wallSize; i += 2) {
      blockid_t count = walls[i];
      blockid_t id = walls[i+1];
      state.map.fillWalls(wallCounter, count, id);
      wallCounter += count;
   }

   // do the same with liquids...
   size_t liquidTypeSize = 0;
   size_t liquidHeightSize = 0;
   file.read(reinterpret_cast<char*>(&liquidTypeSize), sizeof(size_t));
   file.read(reinterpret_cast<char*>(&liquidHeightSize), sizeof(size_t));

   std::vector<int> liquidTypes, liquidHeights;
   liquidTypes.resize(liquidTypeSize);
   liquidHeights.resize(liquidHeightSize);

   file.read(reinterpret_cast<char*>(liquidTypes.data()), liquidTypes.size() * sizeof(int));
   file.read(reinterpret_cast<char*>(liquidHeights.data()), liquidHeights.size() * sizeof(int));

   int liquidTypeCounter = 0;
   for (size_t i = 0; i < liquidTypeSize; i += 2) {
      int count = liquidTypes[i];
      int id = liquidTypes[i+1];
      state.map.fillLiquids(liquidTypeCounter, count, id);
      liquidTypeCounter += count;
   }

   int liquidHeightCounter = 0;
   for (size_t i = 0; i < liquidHeightSize; i += 2) {
      int count = liquidHeights[i];
      int height = liquidHeights[i+1];
      state.map.fillLiquidHeights(liquidHeightCounter, count, height);
      liquidHeightCounter += count;
   }

   // Read furniture
   size_t furnitureCount = 0;
   file.read(reinterpret_cast<char*>(&furnitureCount), sizeof(furnitureCount));

   for (size_t i = 0; i < furnitureCount; ++i) {
      Furniture obj;
      file.read(reinterpret_cast<char*>(&obj.id), sizeof(obj.id));
      file.read(reinterpret_cast<char*>(&obj.x), sizeof(obj.x));
      file.read(reinterpret_cast<char*>(&obj.y), sizeof(obj.y));
      file.read(reinterpret_cast<char*>(&obj.width), sizeof(obj.width));
      file.read(reinterpret_cast<char*>(&obj.height), sizeof(obj.height));
      file.read(reinterpret_cast<char*>(&obj.flipped), sizeof(obj.flipped));
      file.read(reinterpret_cast<char*>(&obj.ivalue1), sizeof(obj.ivalue1));
      file.read(reinterpret_cast<char*>(&obj.ivalue2), sizeof(obj.ivalue2));
      file.read(reinterpret_cast<char*>(&obj.fvalue1), sizeof(obj.fvalue1));
      file.read(reinterpret_cast<char*>(&obj.fvalue2), sizeof(obj.fvalue2));

      obj.pieces.resize(obj.width * obj.height);
      file.read(reinterpret_cast<char*>(obj.pieces.data()), obj.pieces.size() * sizeof(FurniturePiece));
      state.map.addFurniture(obj);
   }

   // and read dropped items
   size_t droppedItemCount = 0;
   file.read(reinterpret_cast<char*>(&droppedItemCount), sizeof(droppedItemCount));
   state.droppedItems.resize(droppedItemCount);

   if (droppedItemCount > 0) {
      file.read(reinterpret_cast<char*>(state.droppedItems.data()), droppedItemCount * sizeof(DroppedItem));
   }
   state.player.init();

   // and that's done
   auto end = std::chrono::steady_clock::now();
   file.close();
   size_t writeSize = std::filesystem::file_size(filename);
   log(INFO, "Successfully read %zuB (%zuKB) from '%s'. Took %ldms.\n", writeSize, writeSize / 1000, filename.c_str(), std::chrono::duration_cast<std::chrono::milliseconds>(end - begin).count());
}

// Delete a world
bool deleteWorld(const std::string &name) {
   std::string filename = "data/worlds/" + name + ".s2d";
   size_t size = std::filesystem::file_size(filename);
   uintmax_t deleteCount = std::filesystem::remove_all(filename);

   if (deleteCount > 0) {
      log(INFO, "Successfully deleted world '%s' (%zuKB).\n", filename.c_str(), size / 1000);
      return true;
   }
   log(ERROR, "Failed to delete world '%s'.\n", filename.c_str());
   return false;
}

int getFileVersion(const std::string &name) {
   std::ifstream file ("data/worlds/" + name + ".s2d", std::ios::binary);
   if (!file.is_open()) {
      log(ERROR, "getFileVersion: Failed to load world 'data/worlds/%s.s2d'.\n", name.c_str());
      return 0;
   }

   int versionOfFile = 0;
   file.read(reinterpret_cast<char*>(&versionOfFile), sizeof(versionOfFile));
   return versionOfFile;
}

int getLatestFileVersion() {
   return FILE_VERSION;
}

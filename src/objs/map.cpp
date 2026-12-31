#include "objs/map.hpp"
#include "SRU/assets.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"
#include "objs/player.hpp"
#include <unordered_map>

// Registries

const std::unordered_map<std::string, BlockType> BlockTypes {{
   {"empty", BlockType::empty}, {"grass", BlockType::grass}, {"dirt", BlockType::dirt}, {"sand", BlockType::sand},
   {"ice", BlockType::ice}, {"solid", BlockType::solid}, {"platform", BlockType::platform}, {"translucent", BlockType::translucent},
   {"torch", BlockType::torch}, {"flowable", BlockType::flowable}, {"sticky", BlockType::sticky}, {"bouncy", BlockType::bouncy},
}};

Registry<BlockData, blockid_t> Blocks ("air", {.attributes = BlockType::empty | BlockType::translucent | BlockType::flowable});
Registry<LiquidData, liquidid_t> Liquids ("none", {});

// Map constructors

void Map::init() {
   initThreadSafe();
   initContainers();
}

void Map::initThreadSafe() {
   waterTimeShaderLocation = GetShaderLocation(getShader("water"), "time");
}

void Map::initContainers() {
   const int area = sizeX * sizeY;
   blocks = std::vector<Block>(area, Block{});
   walls = std::vector<Wall>(area, Wall{});
   liquidHeights = std::vector<unsigned char>(area, 0);
   liquidTypes = std::vector<liquidid_t>(area, 0);
   lightBlocks.clear();
   lightKeys.clear();
}

Map::~Map() {
   if (lightmap.id != 0) UnloadTexture(lightmap);
}

// Setters

void Map::setRow(int y, const std::string &name) {
   blockid_t id = Blocks.getID(name);
   Block block = {id, 0, Blocks.get(id).attributes, TileType::root};
   std::fill_n(&blocks[y * sizeX], sizeX, block);
}

void Map::setWallRow(int y, const std::string &name) {
   blockid_t id = Blocks.getID(name);
   Wall wall = {id, Blocks.get(id).attributes};
   std::fill_n(&walls[y * sizeX], sizeX, wall);
}

void Map::setColumnFromPoint(int x, int y, const std::string &name) {
   blockid_t id = Blocks.getID(name);
   BlockType type = Blocks.get(id).attributes;

   Block block {id, 0, type, TileType::root};
   Wall wall {id, type};

   int start = y * sizeX + x;
   int end = sizeX * sizeY;

   for (int i = start; i < end; i += sizeX) {
      blocks[i] = block;
      walls[i] = wall;
   }
}

void Map::fill(int i, int n, blockid_t id) {
   Block block = {id, 0, Blocks.get(id).attributes, TileType::root};
   std::fill_n(&blocks[i], n, block);
   updateLights(i, n);
}

void Map::fillWalls(int i, int n, blockid_t id) {
   Wall wall = {id, Blocks.get(id).attributes};
   std::fill_n(&walls[i], n, wall);
   updateLights(i, n);
}

void Map::fillLiquids(int i, int n, liquidid_t id) {
   std::fill_n(&liquidTypes[i], n, id);
   updateLights(i, n);
}

void Map::fillLiquidHeights(int i, int n, liquidlayer_t height) {
   std::fill_n(&liquidHeights[i], n, height);
   updateLights(i, n);
}

void Map::setBlock(int x, int y, const std::string &name) {
   setBlock(x, y, Blocks.getID(name));
}

void Map::setBlock(int x, int y, blockid_t id) {
   int i = y * sizeX + x;
   Block &block = blocks[i];
   block.id = id;
   block.ghostId = 0;
   block.tile = TileType::root;
   block.type = Blocks.get(id).attributes;
   block.value = 0;
   block.value2 = 0;
   block.platformOverride = false;

   if (!BlockTypeHas(block.type, BlockType::flowable)) {
      liquidHeights[i] = 0;
      liquidTypes[i] = 0;
   }
   updateLight(x, y);
}

void Map::setWall(int x, int y, const std::string &name) {
   setWall(x, y, Blocks.getID(name));
}

void Map::setWall(int x, int y, blockid_t id) {
   int i = y * sizeX + x;
   walls[i].id = id;
   walls[i].type = Blocks.get(id).attributes;
   updateLight(x, y);
}

void Map::setLiquid(int x, int y, liquidid_t id, liquidlayer_t height) {
   int i = y * sizeX + x;
   liquidTypes[i] = id;
   liquidHeights[i] = height;
   updateLight(x, y);
}

void Map::deleteBlock(int x, int y) {
   int i = y * sizeX + x;
   blocks[i] = {};
   liquidHeights[i] = 0;
   liquidTypes[i] = 0;
   updateLight(x, y);
}

void Map::deleteWall(int x, int y) {
   walls[y * sizeX + x] = {};
   updateLight(x, y);
}

void Map::deleteBlockWithoutDeletingLiquids(int x, int y) {
   blocks[y * sizeX + x] = {};
   updateLight(x, y);
}

void Map::swapBlocks(int oldX, int oldY, int newX, int newY) {
   int oldI = oldY * sizeX + oldX;
   int newI = newY * sizeX + newX;
   std::swap(blocks[oldI], blocks[newI]);
   std::swap(liquidHeights[oldI], liquidHeights[newI]);
   std::swap(liquidTypes[oldI], liquidTypes[newI]);
   updateLight(oldX, oldY);
   updateLight(newX, newY);
}

void Map::swapLiquids(int oldX, int oldY, int newX, int newY) {
   int oldI = oldY * sizeX + oldX;
   int newI = newY * sizeX + newX;
   std::swap(liquidHeights[oldI], liquidHeights[newI]);
   std::swap(liquidTypes[oldI], liquidTypes[newI]);
   updateLight(oldX, oldY);
   updateLight(newX, newY);
}

void Map::updateFurniture(Player &player, Rectangle physicsBounds, Vector2 mousePos, float dt) {
   Rectangle bounds = R4(R4pos(physicsBounds), R4size(physicsBounds) - R4pos(physicsBounds));
   std::fill(player.craftingStationsInRange.begin(), player.craftingStationsInRange.end(), false);

   for (Furniture &object: furniture) {
      if (object.id != 0 && CheckCollisionRecs(bounds, R4(object.x, object.y, object.width, object.height))) {
         object.update(*this, player, mousePos, dt);
      }
   }
}

void Map::addFurniture(Furniture &object) {
   if (object.id == 0) return;
   size_t identifier = (furnitureEmptySlots.empty() ? furniture.size() : furnitureEmptySlots.back());
   object.mapIdentifier = identifier;

   for (int y = object.y; y < object.y + object.height; ++y) {
      for (int x = object.x; x < object.x + object.width; ++x) {
         FurniturePiece &piece = object.pieces[(y - object.y) * object.width + (x - object.x)];
         if (piece.nil) {
            continue;
         }
         int i = y * sizeX + x;
         blocks[i].tile = TileType::ghost;
         blocks[i].id = object.id;
         blocks[i].ghostId = identifier;
         blocks[i].type = Blocks.get(0).attributes;
         blocks[i].platformOverride = piece.walkable;
         updateLight(x, y);
      }
   }

   if (furnitureEmptySlots.empty()) {
      furniture.push_back(object);
   }
   else {
      furniture[identifier] = object;
      furnitureEmptySlots.pop_back();
   }
}

void Map::removeFurniture(Furniture &object) {
   for (int y = object.y; y < object.y + object.height; ++y) {
      for (int x = object.x; x < object.x + object.width; ++x) {
         if (!object.pieces[(y - object.y) * object.width + (x - object.x)].nil) {
            int i = y * sizeX + x;
            blocks[i].tile = TileType::root;
            blocks[i].id = 0;
            blocks[i].ghostId = 0;
            blocks[i].platformOverride = false;
            updateLight(x, y);
         }
      }
   }
   furnitureEmptySlots.push_back(object.mapIdentifier);
   furniture[object.mapIdentifier].id = 0;
}

// Getters

const Block &Map::getBlock(int x, int y) const {
   return blocks[y * sizeX + x];
}

const Wall &Map::getWall(int x, int y) const {
   return walls[y * sizeX + x];
}

blockid_t Map::getRootBlockId(int x, int y) const {
   if (!isPositionValid(x, y) || blocks[y * sizeX + x].tile != TileType::root) {
      return 0;
   }
   return blocks[y * sizeX + x].id;
}

bool Map::isPositionValid(int x, int y) const {
   return x >= 0 && x < sizeX && y >= 0 && y < sizeY;
}

bool Map::isPositionValid(Vector2 position) const {
   return isPositionValid(position.x, position.y);
}

bool Map::is(int x, int y, BlockType type) const {
   int i = y * sizeX + x;
   return isPositionValid(x, y) && blocks[i].tile == TileType::root && BlockTypeHas(blocks[i].type, type);
}

bool Map::isWall(int x, int y, BlockType type) const {
   return isPositionValid(x, y) && BlockTypeHas(walls[y * sizeX + x].type, type);
}

bool Map::isSoil(int x, int y) const {
   return is(x, y, BlockType::grass) || is(x, y, BlockType::dirt) || is(x, y, BlockType::sand);
}

bool Map::isEmpty(int x, int y) const {
   return is(x, y, BlockType::empty) && !isLiquid(x, y);
}

bool Map::isNotSolid(int x, int y) const {
   return is(x, y, BlockType::empty);
}

bool Map::isStable(int x, int y) const {
   return is(x, y, BlockType::solid) && !is(x, y, BlockType::platform);
}

bool Map::isFurniture(int x, int y) const {
   return isPositionValid(x, y) && blocks[y * sizeX + x].tile == TileType::ghost;
}

bool Map::blockNear(int x, int y) const {
   return x == 0 || x == sizeX - 1 || y == 0 || y == sizeY - 1 || !isNotSolid(x, y) || !isWall(x, y, BlockType::empty)
      || !isNotSolid(x + 1, y) || !isNotSolid(x - 1, y) || !isNotSolid(x, y + 1) || !isNotSolid(x, y - 1)
      || !isWall(x + 1, y, BlockType::empty) || !isWall(x - 1, y, BlockType::empty) || !isWall(x, y + 1, BlockType::empty) || !isWall(x, y - 1, BlockType::empty);
}

bool Map::isLiquid(int x, int y) const {
   int i = y * sizeX + x;
   return isPositionValid(x, y) && liquidTypes[i] != 0 && liquidHeights[i] > MIN_LIQUID_LAYERS;
}

bool Map::isAnyLiquid(int x, int y) const {
   return isPositionValid(x, y) && liquidTypes[y * sizeX + x] != 0;
}

bool Map::isLiquidOfType(int x, int y, liquidid_t id) const {
   return liquidTypes[y * sizeX + x] == id;
}

liquidlayer_t Map::getLiquidHeight(int x, int y) const {
   return liquidHeights[y * sizeX + x];
}

liquidid_t Map::getLiquidId(int x, int y) const {
   return liquidTypes[y * sizeX + x];
}

LiquidData &Map::getLiquidData(int x, int y) const {
   return Liquids.get(liquidTypes[y * sizeX + x]);
}

// Lighting

static void addLight(LightCell &cell, int channel, float value, float range) {
   if (value > cell.value[channel]) {
      cell.value[channel] = value;
      cell.step[channel] = value / std::min<float>(range, MAX_LIGHT_RANGE);
   }
}

static void addLight(LightCell &cell, Color color, float range) {
   addLight(cell, 0, color.r / 255.0f, range);
   addLight(cell, 1, color.g / 255.0f, range);
   addLight(cell, 2, color.b / 255.0f, range);
}

static void spreadLight(const LightCell &from, LightCell &to, float distance) {
   for (int c = 0; c < 4; ++c) {
      const float value = from.value[c] - from.step[c] * from.falloff * distance;
      if (value > to.value[c]) {
         to.value[c] = value;
         to.step[c] = from.step[c];
      }
   }
}

unsigned long long Map::getLightKey(int x, int y) const {
   const Block &block = blocks[y * sizeX + x];
   const bool translucent = BlockTypeHas(block.type, BlockType::translucent);
   const bool openSky = translucent && isWall(x, y, BlockType::translucent);
   const unsigned long long liquid = (isLiquid(x, y) ? liquidTypes[y * sizeX + x] : 0);
   const unsigned long long emitter = (block.tile == TileType::root && Blocks.get(block.id).lightRange > 0 ? block.id : 0);
   return translucent | (openSky << 1) | (liquid << 2) | (emitter << 34);
}

void Map::updateLight(int x, int y) {
   if (lightKeys.empty() || !isPositionValid(x, y)) return;

   const unsigned long long key = getLightKey(x, y);
   if (lightKeys[y * sizeX + x] == key) return;
   lightKeys[y * sizeX + x] = key;

   const int chunksX = (sizeX + LIGHT_CHUNK_SIZE - 1) / LIGHT_CHUNK_SIZE;
   const int maxX = std::min(sizeX - 1, x + MAX_LIGHT_RANGE) / LIGHT_CHUNK_SIZE;
   const int maxY = std::min(sizeY - 1, y + MAX_LIGHT_RANGE) / LIGHT_CHUNK_SIZE;

   for (int cy = std::max(0, y - MAX_LIGHT_RANGE) / LIGHT_CHUNK_SIZE; cy <= maxY; ++cy) {
      for (int cx = std::max(0, x - MAX_LIGHT_RANGE) / LIGHT_CHUNK_SIZE; cx <= maxX; ++cx) {
         lightChunks[cy * chunksX + cx] = true;
      }
   }
}

void Map::updateLights(int i, int n) {
   if (lightKeys.empty()) return;
   for (int j = i; j < i + n; ++j) {
      updateLight(j % sizeX, j / sizeX);
   }
}

void Map::bakeLighting(int minX, int minY, int maxX, int maxY) {
   const int fromX = std::max(0, minX - MAX_LIGHT_RANGE);
   const int fromY = std::max(0, minY - MAX_LIGHT_RANGE);
   const int toX = std::min(sizeX - 1, maxX + MAX_LIGHT_RANGE);
   const int toY = std::min(sizeY - 1, maxY + MAX_LIGHT_RANGE);
   const int width = (toX - fromX + 1) * LIGHT_SCALE;
   const int height = (toY - fromY + 1) * LIGHT_SCALE;
   const int area = width * height;
   lightCells.assign(area, LightCell{});

   for (int y = fromY; y <= toY; ++y) {
      for (int x = fromX; x <= toX; ++x) {
         const unsigned long long key = getLightKey(x, y);
         lightKeys[y * sizeX + x] = key;

         const bool translucent = key & 1;
         const bool openSky = key & 2;
         const liquidid_t liquidId = (key >> 2) & 0xFFFFFFFF;
         const blockid_t emitterId = key >> 34;

         LightCell cell;
         if (!translucent) {
            cell.falloff = SOLID_LIGHT_FALLOFF;
         }

         if (liquidId != 0) {
            const LiquidData &liquid = Liquids.get(liquidId);
            cell.falloff = std::max(cell.falloff, LIQUID_LIGHT_FALLOFF);

            if (openSky && liquid.lightRange <= 0) {
               addLight(cell, 3, LIQUID_SKY_STRENGTH, SKY_LIGHT_RANGE);
            }
            if (liquid.lightRange > 0) {
               addLight(cell, liquid.lightColor, liquid.lightRange);
               cell.falloff = 1.0f;
            }
         }
         else if (openSky) {
            addLight(cell, 3, 1.0f, SKY_LIGHT_RANGE);
         }

         if (emitterId != 0) {
            const BlockData &data = Blocks.get(emitterId);
            addLight(cell, data.lightColor, data.lightRange);
            cell.falloff = 1.0f;
         }

         for (int i = 0; i < LIGHT_SCALE * LIGHT_SCALE; ++i) {
            const int row = (y - fromY) * LIGHT_SCALE + i / LIGHT_SCALE;
            lightCells[row * width + (x - fromX) * LIGHT_SCALE + i % LIGHT_SCALE] = cell;
         }
      }
   }

   constexpr float straight = 1.0f / LIGHT_SCALE;
   constexpr float diagonal = 1.414f / LIGHT_SCALE;

   auto gather = [&](int i, int direction) {
      const int x = i % width;
      const int y = i / width;

      if (x + direction >= 0 && x + direction < width) {
         spreadLight(lightCells[i + direction], lightCells[i], straight);
      }
      if (y + direction < 0 || y + direction >= height) {
         return;
      }
      const int row = i + direction * width;
      spreadLight(lightCells[row], lightCells[i], straight);
      if (x > 0) spreadLight(lightCells[row - 1], lightCells[i], diagonal);
      if (x < width - 1) spreadLight(lightCells[row + 1], lightCells[i], diagonal);
   };

   for (int pass = 0; pass < LIGHT_PASSES; ++pass) {
      for (int i = 0; i < area; ++i) gather(i, -1);
      for (int i = area - 1; i >= 0; --i) gather(i, 1);
   }

   for (int y = minY * LIGHT_SCALE; y < (maxY + 1) * LIGHT_SCALE; ++y) {
      for (int x = minX * LIGHT_SCALE; x < (maxX + 1) * LIGHT_SCALE; ++x) {
         const float *value = lightCells[(y - fromY * LIGHT_SCALE) * width + x - fromX * LIGHT_SCALE].value;
         lightBlocks[y * sizeX * LIGHT_SCALE + x] = {(unsigned char)(value[0] * 255), (unsigned char)(value[1] * 255), (unsigned char)(value[2] * 255), (unsigned char)(value[3] * 255)};
      }
   }
}

void Map::renderLighting(const Rectangle &cameraBounds, float lightFade) {
   const int chunksX = (sizeX + LIGHT_CHUNK_SIZE - 1) / LIGHT_CHUNK_SIZE;
   const int chunksY = (sizeY + LIGHT_CHUNK_SIZE - 1) / LIGHT_CHUNK_SIZE;
   const size_t blockCount = (size_t)sizeX * sizeY * LIGHT_SCALE * LIGHT_SCALE;

   if (lightBlocks.size() != blockCount) {
      lightBlocks.assign(blockCount, BLACK);
      lightKeys.assign(sizeX * sizeY, ~0ull);
      lightChunks.assign(chunksX * chunksY, true);
      lightView = {0};
   }

   const int minX = cameraBounds.x;
   const int minY = cameraBounds.y;
   const int maxX = cameraBounds.width;
   const int maxY = cameraBounds.height;

   int dirtyMinX = chunksX, dirtyMinY = chunksY, dirtyMaxX = -1, dirtyMaxY = -1;
   for (int y = minY / LIGHT_CHUNK_SIZE; y <= maxY / LIGHT_CHUNK_SIZE; ++y) {
      for (int x = minX / LIGHT_CHUNK_SIZE; x <= maxX / LIGHT_CHUNK_SIZE; ++x) {
         if (!lightChunks[y * chunksX + x]) continue;
         lightChunks[y * chunksX + x] = false;
         dirtyMinX = std::min(dirtyMinX, x);
         dirtyMinY = std::min(dirtyMinY, y);
         dirtyMaxX = std::max(dirtyMaxX, x);
         dirtyMaxY = std::max(dirtyMaxY, y);
      }
   }

   const bool baked = (dirtyMaxX >= 0);
   if (baked) {
      bakeLighting(dirtyMinX * LIGHT_CHUNK_SIZE, dirtyMinY * LIGHT_CHUNK_SIZE,
         std::min(sizeX, (dirtyMaxX + 1) * LIGHT_CHUNK_SIZE) - 1, std::min(sizeY, (dirtyMaxY + 1) * LIGHT_CHUNK_SIZE) - 1);
   }

   const int width = (maxX - minX + 1) * LIGHT_SCALE;
   const int height = (maxY - minY + 1) * LIGHT_SCALE;
   const Rectangle view = R4(minX, minY, width, height);
   const Color sky = ColorLerp(SKY_LIGHT_DAY, SKY_LIGHT_NIGHT, lightFade);

   if (baked || !ColorIsEqual(sky, lightSky) || view.x != lightView.x || view.y != lightView.y || view.width != lightView.width || view.height != lightView.height) {
      lightView = view;
      lightSky = sky;
      lightPixels.resize(width * height);

      for (int i = 0; i < width * height; ++i) {
         const int x = minX * LIGHT_SCALE + i % width;
         const int y = minY * LIGHT_SCALE + i / width;
         const Color light = lightBlocks[y * sizeX * LIGHT_SCALE + x];

         lightPixels[i] = {
            std::max<unsigned char>(light.r, sky.r * light.a / 255),
            std::max<unsigned char>(light.g, sky.g * light.a / 255),
            std::max<unsigned char>(light.b, sky.b * light.a / 255),
            255,
         };
      }

      if (lightmap.id == 0 || lightmap.width < width || lightmap.height < height) {
         const int textureWidth = std::max(width, lightmap.width);
         const int textureHeight = std::max(height, lightmap.height);
         if (lightmap.id != 0) UnloadTexture(lightmap);

         Image image = GenImageColor(textureWidth, textureHeight, BLACK);
         lightmap = LoadTextureFromImage(image);
         UnloadImage(image);
      }
      UpdateTextureRec(lightmap, R4(0, 0, width, height), lightPixels.data());
   }

   BeginBlendMode(BLEND_MULTIPLIED);
   DrawTexturePro(lightmap, R4(0, 0, width, height), R4(minX, minY, maxX - minX + 1, maxY - minY + 1), {0, 0}, 0, WHITE);
   EndBlendMode();
}

// Render

void Map::render(const std::vector<DroppedItem> &droppedItems, const Player &player, float accumulator, float lightFade, const Rectangle &cameraBounds) {
   // Render background walls
   for (int y = cameraBounds.y; y <= cameraBounds.height; ++y) {
      for (int x = cameraBounds.x; x <= cameraBounds.width; ++x) {
         int i = y * sizeX + x;
         Wall &wall = walls[i];

         if (BlockTypeHas(wall.type, BlockType::empty) || !BlockTypeHas(blocks[i].type, BlockType::translucent)) {
            continue;
         }

         int oldX = x;
         while (x <= cameraBounds.width && walls[y * sizeX + x].id == wall.id && BlockTypeHas(blocks[y * sizeX + x].type, BlockType::translucent)) {
            x += 1;
         }

         Texture texture = Blocks.get(wall.id).texture;
         Rectangle source = R4(0, 0, texture.width * (x - oldX), texture.height);
         drawTexture(texture, V2(oldX, y), V2(x - oldX, 1), TOP_LEFT, WALL_TINT, source, 0.0f);
         x -= 1;
      }
   }

   // Render furniture
   for (const Furniture &obj: furniture) {
      if (obj.id != 0) {
         obj.render(cameraBounds);
      }
   }

   // Render blocks
   for (int y = cameraBounds.y; y <= cameraBounds.height; ++y) {
      for (int x = cameraBounds.x; x <= cameraBounds.width; ++x) {
         int i = y * sizeX + x;
         Block &block = blocks[i];

         if (block.tile != TileType::root || BlockTypeHas(block.type, BlockType::empty)) {
            continue;
         }
         
         Texture texture = Blocks.get(block.id).texture;
         if (BlockTypeHas(block.type, BlockType::torch)) {
            constexpr static float torchLightOffsetsY[] = {-1.0f, -1.0f * (5.0f / 8.0f), -0.75f, -0.75f, -1.0f * (5.0f / 8.0f)};

            float textureSize = texture.height / 2.0f;
            DrawTexturePro(texture, {textureSize * block.value2, 0, textureSize, textureSize}, {(float)x, (float)y, 1, 1}, {0, 0}, 0, WHITE);
            DrawTexturePro(texture, {textureSize * block.value, textureSize, textureSize, textureSize}, {(float)x, (float)y + torchLightOffsetsY[block.value2], 1, 1}, {0, 0}, 0, WHITE);
            continue;
         }

         // Render regular blocks
         int oldX = x;
         while (x <= cameraBounds.width && blocks[y * sizeX + x].tile == TileType::root && blocks[y * sizeX + x].id == block.id) {
            x += 1;
         }

         Rectangle source = R4(0, 0, texture.width * (x - oldX), texture.height);
         drawTexture(texture, V2(oldX, y), V2(x - oldX, 1), TOP_LEFT, WHITE, source, 0.0f);
         x -= 1;
      }
   }

   // Render the player
   if (player.hearts != 0) {
      player.render(accumulator);
   }

   for (const DroppedItem &droppedItem : droppedItems) {
      droppedItem.render();
   }

   // Render fluids
   if (liquidShaderEnabled) {
      Shader &waterShader = getShader("water");
      float time = GetTime();
      SetShaderValue(waterShader, waterTimeShaderLocation, &time, SHADER_UNIFORM_FLOAT);
      BeginShaderMode(waterShader);
   }

   // Render fluids
   for (int y = cameraBounds.y; y <= cameraBounds.height; ++y) {
      for (int x = cameraBounds.x; x <= cameraBounds.width; ++x) {
         if (!isLiquid(x, y)) {
            continue;
         }

         float height = (float)getLiquidHeight(x, y) / (float)MAX_LIQUID_LAYERS;
         Color liquidFlags = WHITE;
         if (liquidShaderEnabled) {
            liquidFlags.r = (isStable(x, y - 1) ? 255 : 0);
            liquidFlags.g = (!isAnyLiquid(x, y + 1) || !isLiquidOfType(x, y + 1, liquidTypes[y * sizeX + x]) ? 255 : 0);
         }
   
         Texture texture = getLiquidData(x, y).texture;
         Rectangle source = R4(0, texture.height - texture.height * height, texture.width, texture.height * height);
         drawTexture(texture, V2(x, y + (1 - height)), V2(1, height), TOP_LEFT, Fade(liquidFlags, height), source, 0.0f);
      }
   }

   if (liquidShaderEnabled) {
      EndShaderMode();
   }

   // Render lights
   if (lightingEnabled) {
      renderLighting(cameraBounds, lightFade);
   }
}

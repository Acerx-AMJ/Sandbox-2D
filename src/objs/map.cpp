#include "objs/map.hpp"
#include "SRU/assets.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"
#include "objs/player.hpp"
#include <unordered_map>

// Registries

static const std::unordered_map<std::string, BlockType> blockAttributeStrings {{
   {"empty", BlockType::empty}, {"grass", BlockType::grass}, {"dirt", BlockType::dirt}, {"sand", BlockType::sand},
   {"ice", BlockType::ice}, {"solid", BlockType::solid}, {"platform", BlockType::platform}, {"translucent", BlockType::translucent},
   {"lightsource", BlockType::lightsource}, {"torch", BlockType::torch}, {"flowable", BlockType::flowable}, {"sticky", BlockType::sticky},
   {"bouncy", BlockType::bouncy},
}};

Registry<BlockData, blockid_t> Blocks ("air", {.attributes = BlockType::empty | BlockType::translucent | BlockType::flowable});
Registry<LiquidData, liquidid_t> Liquids ("none", {});

const BlockType *getBlockTypeFromString(const std::string &name) {
   if (auto it = blockAttributeStrings.find(name); it != blockAttributeStrings.end()) {
      return &it->second;
   }
   return nullptr;
}

const std::unordered_map<std::string, BlockType> &getBlockTypeMap() {
   return blockAttributeStrings;
}

// constructors

void Map::init() {
   initThreadSafe();
   initContainers();
}

void Map::initThreadSafe() {
   waterTimeShaderLocation = GetShaderLocation(getShader("water"), "time");
   lightmap = LoadRenderTexture(GetScreenWidth() / 2, GetScreenHeight() / 2);
}

void Map::initContainers() {
   const int area = sizeX * sizeY;
   blocks = std::vector<Block>(area, Block{});
   walls = std::vector<Wall>(area, Wall{});
   liquidHeights = std::vector<unsigned char>(area, 0);
   liquidTypes = std::vector<liquidid_t>(area, 0);
}

Map::~Map() {
   if (lightmap.id != 0) UnloadRenderTexture(lightmap);
}

// setters

void Map::setRow(int y, const std::string &name) {
   blockid_t id = Blocks.getID(name);
   Block block = {id, 0, TileType::root, Blocks.get(id).attributes};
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

   Block block {id, 0, TileType::root, type};
   Wall wall {id, type};

   int start = y * sizeX + x;
   int end = sizeX * sizeY;

   for (int i = start; i < end; i += sizeX) {
      blocks[i] = block;
      walls[i] = wall;
   }
}

void Map::fill(int i, int n, blockid_t id) {
   Block block = {id, 0, TileType::root, Blocks.get(id).attributes};
   std::fill_n(&blocks[i], n, block);
}

void Map::fillWalls(int i, int n, blockid_t id) {
   Wall wall = {id, Blocks.get(id).attributes};
   std::fill_n(&walls[i], n, wall);
}

void Map::fillLiquids(int i, int n, liquidid_t id) {
   std::fill_n(&liquidTypes[i], n, id);
}

void Map::fillLiquidHeights(int i, int n, liquidlayer_t height) {
   std::fill_n(&liquidHeights[i], n, height);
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
}

void Map::setWall(int x, int y, const std::string &name) {
   setWall(x, y, Blocks.getID(name));
}

void Map::setWall(int x, int y, blockid_t id) {
   int i = y * sizeX + x;
   walls[i].id = id;
   walls[i].type = Blocks.get(id).attributes;
}

void Map::setLiquid(int x, int y, liquidid_t id, liquidlayer_t height) {
   int i = y * sizeX + x;
   liquidTypes[i] = id;
   liquidHeights[i] = height;
}

void Map::deleteBlock(int x, int y) {
   int i = y * sizeX + x;
   blocks[i] = {};
   liquidHeights[i] = 0;
   liquidTypes[i] = 0;
}

void Map::deleteWall(int x, int y) {
   walls[y * sizeX + x] = {};
}

void Map::deleteBlockWithoutDeletingLiquids(int x, int y) {
   blocks[y * sizeX + x] = {};
}

void Map::swapBlocks(int oldX, int oldY, int newX, int newY) {
   int oldI = oldY * sizeX + oldX;
   int newI = newY * sizeX + newX;
   std::swap(blocks[oldI], blocks[newI]);
   std::swap(liquidHeights[oldI], liquidHeights[newI]);
   std::swap(liquidTypes[oldI], liquidTypes[newI]);
}

void Map::swapLiquids(int oldX, int oldY, int newX, int newY) {
   int oldI = oldY * sizeX + oldX;
   int newI = newY * sizeX + newX;
   std::swap(liquidHeights[oldI], liquidHeights[newI]);
   std::swap(liquidTypes[oldI], liquidTypes[newI]);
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
         }
      }
   }
   furnitureEmptySlots.push_back(object.mapIdentifier);
   furniture[object.mapIdentifier].id = 0;
}

// getters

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
   return isPositionValid(x, y) && liquidTypes[i] != 0 && liquidHeights[i] > minLiquidLayers;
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

// render

void Map::renderLight(const Camera2D &camera, Texture2D &texture, float x, float y, const Vector2 &size, const Color &color) {
   drawTexture(texture, {(((x + 0.5f - camera.target.x) * camera.zoom) + camera.offset.x) / 2.0f, (((y + 0.5f - camera.target.y) * camera.zoom) + camera.offset.y) / 2.0f}, size, CENTER, color);
}

void Map::render(const std::vector<DroppedItem> &droppedItems, const Player &player, float accumulator, float lightFade, const Rectangle &cameraBounds, const Camera2D &camera) {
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
         drawTexture(texture, V2(oldX, y), V2(x - oldX, 1), TOP_LEFT, wallTint, source, 0.0f);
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

         float height = (float)getLiquidHeight(x, y) / (float)maxLiquidLayers;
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
   if (!lightingEnabled) return;

   BeginTextureMode(lightmap);
   ClearBackground(BLACK);
   BeginBlendMode(BLEND_ADDITIVE);

   int lightBoundsMinX = std::max<int>(0, cameraBounds.x - 8);
   int lightBoundsMinY = std::max<int>(0, cameraBounds.y - 8);
   int lightBoundsMaxX = std::min<int>(sizeX - 1, cameraBounds.width + 8);
   int lightBoundsMaxY = std::min<int>(sizeY - 1, cameraBounds.height + 8);

   Color airLightColor   = ColorLerp(WHITE, {15, 15, 15, 255}, lightFade);
   Color waterLightColor = Fade(airLightColor, 0.1f);

   // const function hack
   static float counter = 0.0f;
   counter += GetFrameTime();

   float sizeOffset     = std::sin(counter * 1.5f) * camera.zoom * 0.4f;
   float positionOffset = std::cos(counter * 0.8f) * camera.zoom * 0.0075f;

   Vector2 lightSize      = {3.5f * camera.zoom, 3.5f * camera.zoom};
   Vector2 lightLargeSize = {lightSize.x + lightSize.x, lightSize.y + lightSize.y};
   Vector2 lightHugeSize  = {lightLargeSize.x + lightSize.x, lightLargeSize.y + lightSize.y};
   Vector2 liquidSize     = {lightSize.x + sizeOffset, lightSize.y + sizeOffset};

   Texture2D &lightHugeTexture  = getTexture("lightsource_6x");
   Texture2D &lightLargeTexture = getTexture("lightsource_4x");
   Texture2D &lightTexture      = getTexture("lightsource_2x");

   for (int y = lightBoundsMinY; y <= lightBoundsMaxY; ++y) {
      for (int x = lightBoundsMinX; x <= lightBoundsMaxX; ++x) {
         BlockType type = blocks[y * sizeX + x].type;
         if (!BlockTypeHas(type, BlockType::lightsource) && !BlockTypeHas(type, BlockType::translucent)) {
            continue;
         }

         // Direct light sources, ones who do not require the wall behind to be transparent
         if (isAnyLiquid(x, y) && getLiquidData(x, y).glow) {
            if (isLiquid(x, y)) {
               renderLight(camera, lightTexture, x + positionOffset, y + positionOffset, liquidSize, {255, 125, 0, 255});
            }
            continue;
         } else if (BlockTypeHas(type, BlockType::torch)) {
            renderLight(camera, lightHugeTexture, x + positionOffset, y + positionOffset, lightHugeSize, {255, 200, 160, 255}); // Light orange
         } else if (BlockTypeHas(type, BlockType::lightsource)) {
            renderLight(camera, lightLargeTexture, x, y, lightLargeSize, {255, 255, 0, 255});
         }

         if (!BlockTypeHas(walls[y * sizeX + x].type, BlockType::translucent)) {
            continue;
         }

         // Indirect light sources, these require to background to be empty
         if (isLiquid(x, y) && getLiquidData(x, y).naturalLight) {
            renderLight(camera, lightTexture, x, y, lightSize, waterLightColor);
            continue;
         }
         renderLight(camera, lightTexture, x, y, lightSize, airLightColor);
      }
   }

   EndBlendMode();
   EndTextureMode();

   BeginBlendMode(BLEND_MULTIPLIED);
   DrawTexturePro(lightmap.texture, {0, 0, (float)lightmap.texture.width, -(float)lightmap.texture.height}, {0, 0, (float)GetScreenWidth(), (float)GetScreenHeight()}, {0, 0}, 0, WHITE);
   EndBlendMode();

   BeginMode2D(camera); // EndTextureMode disables it for some reason
}

#pragma once
#include "objs/furniture.hpp"
#include <unordered_map>

// Constants

constexpr inline Color WALL_TINT = {120, 120, 120, 255};
constexpr inline liquidlayer_t MAX_LIQUID_LAYERS = 32;
constexpr inline liquidlayer_t MIN_LIQUID_LAYERS = MAX_LIQUID_LAYERS / 8;
constexpr inline liquidlayer_t LIQUID_TO_BLOCK_THRESHOLD = MAX_LIQUID_LAYERS / 4;
constexpr inline liquidlayer_t PLAYER_LIQUID_TRESHOLD = MAX_LIQUID_LAYERS / 2;

// Block data

enum class TileType: unsigned char {
   root,
   ghost,
};

enum class BlockType: unsigned short {
   empty        = 1 <<  0,
   grass        = 1 <<  1,
   dirt         = 1 <<  2,
   sand         = 1 <<  3,
   ice          = 1 <<  4,
   solid        = 1 <<  5,
   platform     = 1 <<  6,
   translucent  = 1 <<  7,
   lightsource  = 1 <<  8,
   torch        = 1 <<  9,
   flowable     = 1 << 10,
   sticky       = 1 << 11,
   bouncy       = 1 << 12,
};

constexpr inline BlockType operator | (BlockType lhs, BlockType rhs) {
   return static_cast<BlockType>(static_cast<unsigned short>(lhs) | static_cast<unsigned short>(rhs));
}

constexpr inline BlockType operator & (BlockType lhs, BlockType rhs) {
   return static_cast<BlockType>(static_cast<unsigned short>(lhs) & static_cast<unsigned short>(rhs));
}

constexpr inline bool BlockTypeHas(BlockType lhs, BlockType rhs) {
   return (static_cast<unsigned short>(lhs) & static_cast<unsigned short>(rhs)) != 0;
}

struct Block {
   blockid_t id = 0;
   furnitureid_t ghostId = 0;
   BlockType type = BlockType::empty | BlockType::translucent | BlockType::flowable;
   TileType tile = TileType::root;
   bool platformOverride = false; // platformed furniture

   // Values used by physics updates, specific to the block type
   unsigned short value = 0;
   unsigned short value2 = 0;
};

struct Wall {
   blockid_t id = 0;
   BlockType type = BlockType::empty | BlockType::translucent | BlockType::flowable;
};

// Registries

struct BlockData {
   BlockType attributes {};
   Texture texture {0};
   ToolData tool {.type = ToolType::pickaxe};
   ToolData wallTool {.type = ToolType::hammer};
   blockid_t dirtGrassOpposite = 0;
   int grassGrowSpeedMin = 100;
   int grassGrowSpeedMax = 255;
};

struct LiquidData {
   Texture texture {0};
   int updateSpeed = 0;
   std::unordered_map<liquidid_t, blockid_t> conversionTable;
   float moveSpeedMultiplier = 1.0f;
   bool naturalLight = false;
   bool glow = false;
   bool damagePlayer = false;
   int damageMin = 0;
   int damageMax = 0;
};

extern Registry<BlockData, blockid_t> Blocks;
extern Registry<LiquidData, liquidid_t> Liquids;
extern const std::unordered_map<std::string, BlockType> BlockTypes;

// Map

struct Map {   
   void init();
   void initThreadSafe();
   void initContainers();
   ~Map();

   // Setters

   void setRow(int y, const std::string &name);
   void setWallRow(int y, const std::string &name);
   void setColumnFromPoint(int x, int y, const std::string &name);

   void fill(int i, int n, blockid_t id);
   void fillWalls(int i, int n, blockid_t id);
   void fillLiquids(int i, int n, liquidid_t id);
   void fillLiquidHeights(int i, int n, liquidlayer_t height);

   void setBlock(int x, int y, const std::string &name);
   void setBlock(int x, int y, blockid_t id);
   void setWall(int x, int y, const std::string &name);
   void setWall(int x, int y, blockid_t id);
   void setLiquid(int x, int y, liquidid_t id, liquidlayer_t height);

   void deleteBlock(int x, int y);
   void deleteWall(int x, int y);
   void deleteBlockWithoutDeletingLiquids(int x, int y);
   void swapBlocks(int oldX, int oldY, int newX, int newY);
   void swapLiquids(int oldX, int oldY, int newX, int newY);

   // Furniture

   void updateFurniture(Player &player, Rectangle physicsBounds, Vector2 mousePos, float dt);
   void addFurniture(Furniture &object);
   void removeFurniture(Furniture &object);

   // Getters

   const Block &getBlock(int x, int y) const;
   const Wall &getWall(int x, int y) const;
   blockid_t getRootBlockId(int x, int y) const;

   bool isPositionValid(int x, int y) const;
   bool isPositionValid(Vector2 position) const;

   bool is(int x, int y, BlockType type) const;
   bool isWall(int x, int y, BlockType type) const;
   bool isSoil(int x, int y) const;
   bool isEmpty(int x, int y) const;
   bool isNotSolid(int x, int y) const;
   bool isStable(int x, int y) const;
   bool isFurniture(int x, int y) const;
   bool blockNear(int x, int y) const;

   bool isLiquid(int x, int y) const;
   bool isAnyLiquid(int x, int y) const;
   bool isLiquidOfType(int x, int y, liquidid_t id) const;
   liquidlayer_t getLiquidHeight(int x, int y) const;
   liquidid_t getLiquidId(int x, int y) const;
   LiquidData &getLiquidData(int x, int y) const;

   // Render

   void renderLight(const Camera2D &camera, Texture2D &texture, float x, float y, const Vector2 &size, const Color &color);
   void render(const std::vector<struct DroppedItem> &droppedItems, const struct Player &player, float accumulator, float lightFade, const Rectangle &cameraBounds, const Camera2D &camera);

   // Members

   RenderTexture lightmap {0};
   std::vector<Block> blocks;
   std::vector<Wall> walls;
   std::vector<liquidlayer_t> liquidHeights;
   std::vector<liquidid_t> liquidTypes;
   std::vector<Furniture> furniture;
   std::vector<size_t> furnitureEmptySlots;

   int sizeX = 0;
   int sizeY = 0;
   int waterTimeShaderLocation = 0;
   bool liquidShaderEnabled = true;
   bool lightingEnabled = true;
};

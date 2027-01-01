#pragma once
#include "objs/item.hpp"

// Constants

constexpr inline float FURNITURE_PREVIEW_ALPHA = 0.75f;

// Registries

enum class FurnitureType: unsigned char {
   none,
   tree,
   sapling,
   walkable,
   nonWalkable,
   door
};

struct FurnitureData {
   FurnitureType type = FurnitureType::none;
   CraftingStationType craftingStationType = CraftingStationType::none;
   ToolData tool {.type = ToolType::pickaxe};
   Texture texture {0};
   int textureSize = 16;
   int treeSizeMin = 0;
   int treeSizeMax = 0;
   int treeRootChance = 0;
   int treeBranchChance = 0;
   bool treeIsCactus = false;
   bool treeIsBamboo = false;
   bool treeIsPalm = false;
   int treeCactusFlowerChance = 0;
   furnitureid_t saplingGrowsInto = 0;
   float saplingGrowSpeedMin = 0.0f;
   float saplingGrowSpeedMax = 0.0f;
   float craftingRange = 8.0f;
   float interactionRange = 8.0f;
   Vector2 furnitureSize = {0, 0};
   Vector2 treeTopSize = {3, 2};
   bool shouldFacePlayer = false;
};

struct FurniturePiece {
   unsigned short tx = 0;
   unsigned short ty = 0;
   bool nil = false;
   bool walkable = false;
};

extern Registry<FurnitureData, furnitureid_t> Furnit;
extern const std::unordered_map<std::string, FurnitureType> FurnitureTypes;

bool isSaplingSoil(blockid_t id);
bool isTreeSoil(blockid_t id);
bool isSaplingSoilCompatible(blockid_t soilId, furnitureid_t saplingId);
bool isTreeSoilCompatible(blockid_t soilId, furnitureid_t treeId);
std::vector<furnitureid_t> &getSaplingsFromSoil(blockid_t id);
std::vector<furnitureid_t> &getTreesFromSoil(blockid_t id);
void setFurniture(const std::string &name, FurnitureData data, const std::vector<blockid_t> &saplingSoils, const std::vector<blockid_t> &treeSoils);

// Furniture

struct Furniture {
   void init(furnitureid_t id, int x, int y, int width, int height);

   bool isSolidUnderneath(const struct Map &map, FurnitureData &data, bool previewing) const;
   bool isSuitableForPlant(const struct Map &map, FurnitureData &data, bool previewing) const;

   bool setSimpleFurniture(const struct Map &map, FurnitureData &data, bool playerFacingLeft, bool walkable, bool previewing);
   bool setPlant(const struct Map &map, FurnitureData &data, bool previewing);

   // Update functions

   void destroy(struct Map &map);
   void update(struct Map &map, struct Player &player, Vector2 mousePos, float dt);
   bool isValid(FurnitureData &data, const struct Map &map) const;

   // Render functions

   void preview(const struct Map &map) const;
   void render(const Rectangle &cameraBounds) const;

   // Members

   furnitureid_t id = 0;
   size_t mapIdentifier = 0;
   std::vector<FurniturePiece> pieces;

   int x = 0;
   int y = 0;
   int width = 0;
   int height = 0;
   bool flipped = false;

   int ivalue1 = 0;
   int ivalue2 = 0;
   float fvalue1 = 0;
   float fvalue2 = 0;
};

// Furniture generation functions

Furniture getFurniture(int x, int y, const struct Map &map, furnitureid_t id, bool playerFacingLeft, bool previewing = false);
void generateFurniture(int x, int y, struct Map &map, furnitureid_t id, bool playerFacingLeft);

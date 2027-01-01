#pragma once
#include "objs/furniture.hpp"

enum class BreakTarget: unsigned char {
   none,
   furniture,
   block,
   wall,
};

struct PlayerBehavior {
   void init();
   void update(struct Map &map, struct Player &player, struct Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange, float dt);

   bool handleLeftClick(Map &map, Player &player, Inventory &inventory, int x, int y, float dt);
   bool handleRightClick(Map &map, Player &player, Inventory &inventory, int x, int y, float dt);
   bool breakTile(Map &map, Player &player, Inventory &inventory, const struct ToolData &item, BreakTarget target, int x, int y, float dt);

   void pushDropTable(Inventory &inventory, const ToolData &tool);
   void renderPreview(Map &map, Player &player, Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange);

   // Members

   std::vector<furnitureid_t> matchingSaplings;
   furnitureid_t seedMixPick = 0;

   Furniture furniturePreview;
   blockid_t oldBlockBelowPreview = 0;
   bool flippedPreviewX = false;
   int previewOffsetX = 0;
   int previewOffsetY = 0;

   BreakTarget lastBreakTarget = BreakTarget::none;
   int lastBreakingX = 0;
   int lastBreakingY = 0;

   Shader waterPreviewShader;
   int waterPreviewTimeLocation = 0;
};

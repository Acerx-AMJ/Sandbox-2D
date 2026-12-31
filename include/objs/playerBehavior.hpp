#pragma once
#include "objs/furniture.hpp"

struct PlayerBehavior {
   void init();
   void update(struct Map &map, struct Player &player, struct Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange, float dt);
   void pushDropTable(Inventory &inventory, droptableid_t id);
   void renderPreview(Map &map, Player &player, Inventory &inventory, Vector2 mousePos, Vector2 playerCenter, float toolRange);

   // Members

   std::vector<furnitureid_t> matchingSaplings;
   furnitureid_t seedMixPick = 0;

   Furniture furniturePreview;
   blockid_t oldBlockBelowPreview = 0;
   int previewOffsetX = 0;
   int previewOffsetY = 0;
   bool flippedPreviewX = false;

   Shader waterPreviewShader;
   int waterPreviewTimeLocation = 0;
};

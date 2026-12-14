#pragma once
#include "objs/map.hpp"

struct PhysicsHandler {
   PhysicsHandler();
   
   // Update

   void fixedUpdate(Map &map, Rectangle physicsBounds);

   bool handleLiquidToBlock(Map &map, int x, int y, liquidid_t id);
   void updateLiquid(Map &map, int x, int y, liquidid_t id);

   void updateSandPhysics(Map &map, int x, int y);
   void updateGrassDirtPhysics(Map &map, int x, int y, bool isGrass);
   void updateTorchPhysics(Map &map, int x, int y);

   // Members

   std::vector<int> liquidCounters;
   int physicsCounter = 0;
   int physicsTicks = 8;
   int grassGrowSpeedMin = 100;
   int grassGrowSpeedMax = 255;
   bool sweepLeftToRight = false;
};

#pragma once
#include "objs/map.hpp"

// Constants

constexpr inline int DEFAULT_PHYSICS_TICKS = 8;
constexpr inline int LIQUID_SPREAD_SHARES = 3;
constexpr inline float PHYSICS_FIXED_DT = 1.0f / 60.0f;

// Physics handler

struct PhysicsHandler {
   PhysicsHandler();
   
   // Update

   void fixedUpdate(Map &map, Rectangle physicsBounds, float dt);
   void updateStep(Map &map, Rectangle physicsBounds);

   bool handleLiquidToBlock(Map &map, int x, int y, liquidid_t id);
   void updateLiquid(Map &map, int x, int y, liquidid_t id);

   void updateSandPhysics(Map &map, int x, int y);
   void updateGrassDirtPhysics(Map &map, int x, int y, bool isGrass);
   void updateTorchPhysics(Map &map, int x, int y);

   // Members

   std::vector<int> liquidCounters;
   int counter = 0;
   int ticks = DEFAULT_PHYSICS_TICKS;
   bool sweepLeftToRight = false;
   float accumulator = 0.0f;
};

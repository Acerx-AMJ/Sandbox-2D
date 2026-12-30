#pragma once
#include "game/state.hpp"
#include "raylib.h"
#include <string>

struct LoadingState: public State {
   LoadingState();
   ~LoadingState() = default;

   // Load phases

   enum class Phase: unsigned char {
      textures, shaders, sounds, music, data, count
   };

   // Functions

   void update() override;
   void render() override;
   State* change() override;

   // Members

   std::string splashText;
   std::string loadingText = "Loading Textures... ";
   Texture loadingTexture;
   Phase loadPhase = Phase::textures;

   float finalWaitTimer = 0.0f;
   float iconRotation = 0.0f;
};

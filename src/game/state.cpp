#include "game/state.hpp"
#include "ui/popup.hpp"
#include "SRU/input.hpp"
#include "SRU/particles.hpp"
#include <algorithm>
#include <raylib.h>

// Constants

constexpr static float MAX_DT = 0.25f;
constexpr static float FADE_TIME = 0.4f;

// Update functions

void State::updateStateLogic() {
   updateInput();
   updatePopups(realDt);

   if (IsKeyPressed(KEY_F11)) {
      ToggleBorderlessWindowed();
   }

   const int width = GetScreenWidth();
   const int height = GetScreenHeight();

   if (width != lastWidth || height != lastHeight) {
      lastWidth = width;
      lastHeight = height;
      updatePopupResponsiveness();
      updateResponsiveness();
   }

   realDt = GetFrameTime();
   dt = std::min(MAX_DT, realDt);
   alwaysUpdate();

   if (anyPopups()) {
      return;
   }

   if (fadingIn) {
      updateFadingIn();
      return;
   } else if (fadingOut) {
      updateFadingOut();
      return;
   }

   accumulator += dt;
   while (accumulator >= FIXED_UPDATE_DT) {
      fixedUpdate();
      accumulator -= FIXED_UPDATE_DT;
   }
   updateParticles(dt);
   update();
}

void State::renderStateLogic() {
   BeginDrawing();
      ClearBackground(BLACK);
      render();
      renderPopups();
      DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), Fade(BLACK, alpha));
   EndDrawing();
}

void State::updateFadingIn() {
   fadeTimer += realDt;
   alpha = 1.0f - fadeTimer / FADE_TIME;

   if (fadeTimer >= FADE_TIME) {
      fadeTimer = 0.0f;
      alpha = 0.0f;
      fadingIn = false;
   }
}

void State::updateFadingOut() {
   fadeTimer += realDt;
   alpha = fadeTimer / FADE_TIME;

   if (fadeTimer >= FADE_TIME) {
      alpha = 1.0f;
      fadingOut = false;
      quitState = true;
   }
}

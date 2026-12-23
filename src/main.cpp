#include "game/loadingState.hpp"
#include <raylib.h>

constexpr inline int MIN_WINDOW_WIDTH = 800;
constexpr inline int MIN_WINDOW_HEIGHT = 600;

int main() {
   SetTraceLogLevel(LOG_WARNING);
   SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_MAXIMIZED);
   InitWindow(MIN_WINDOW_WIDTH, MIN_WINDOW_HEIGHT, "Sandbox-2D");
   SetWindowMinSize(MIN_WINDOW_WIDTH, MIN_WINDOW_HEIGHT);
   InitAudioDevice();
   SetExitKey(KEY_NULL);

   State *current = new LoadingState();
   
   while (!WindowShouldClose()) {
      if (current->quitState) {
         State *newState = current->change();
         delete current;
         current = newState;
      }

      if (!current) {
         break;
      }
      current->updateStateLogic();
      current->renderStateLogic();
   }
   if (current) delete current;
   CloseWindow();
   CloseAudioDevice();
}

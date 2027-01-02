#include "mngr/assets.hpp"
#include "ui/keybindIndicator.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"

// Constants

constexpr float FONT_SIZE = 27.5f;
constexpr Vector2 INDICATOR_OFFSET = {0.008f, -0.008f};
constexpr Vector2 KEYBIND_SIZE = {0.0278f, 0.0278f};

// Keybind indicator

void drawKeybindIndicator(const std::string &keybind, Vector2 center, Color tint) {
   if (keybind.empty()) return;
   Vector2 size = mapRatioToArea(KEYBIND_SIZE, WINDOW_AREA, CUBIC_RATIO);
   Vector2 position = center - mapRatioToArea(INDICATOR_OFFSET);
   
   drawTexture(Assets.keybindTexture, position, size, CENTER, tint);
   drawText(Assets.font, position, keybind.c_str(), getFontSizeScaled(FONT_SIZE), CENTER, BLACK);
}

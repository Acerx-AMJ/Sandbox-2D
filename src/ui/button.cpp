#include "ui/button.hpp"
#include "ui/keybindIndicator.hpp"
#include "SRU/audio.hpp"
#include "SRU/input.hpp"
#include "SRU/render.hpp"
#include "SRU/util.hpp"
#include <raymath.h>

// Constants

constexpr static float BUTTON_SCALE_MIN = 0.98f;
constexpr static float BUTTON_SCALE_MAX = 1.02f;
constexpr static Color BUTTON_DISABLED_TINT = {170, 170, 150, 255};

// Button

void Button::init(Font font, Texture texture, Vector2 origin, const std::string &text, const std::string &keybind) {
   this->font = font;
   this->texture = texture;
   this->origin = origin;
   this->text = text;
   this->keybind = keybind;
}

void Button::update(float dt) {
   bool wasHovering = hovering;
   hovering = CheckCollisionPointRec(GetMousePosition(), R4bounds(rect, origin));
   if (hovering) {
      setMouseOnUI(true);
   }

   if (disabled) {
      down = false;
      clicked = false;
   } else {
      down = hovering && isMouseDownUI(MOUSE_BUTTON_LEFT);
      clicked = hovering && isMousePressedUI(MOUSE_BUTTON_LEFT);
   }

   if (down) {
      scale = std::max(scale - dt, BUTTON_SCALE_MIN);
   } else if (hovering) {
      scale = std::min(scale + dt, BUTTON_SCALE_MAX);
   } else if (scale < 1.0f) {
      scale = std::min(scale + dt, 1.0f);
   } else if (scale > 1.0f) {
      scale = std::max(scale - dt, 1.0f);
   }

   if (!wasHovering && hovering) {
      playSound("hover");
   }

   if (clicked) {
      playSound("click");
   }
}

void Button::render() {
   Color tint = (disabled ? BUTTON_DISABLED_TINT : WHITE);
   Vector2 size = R4size(rect) * scale;

   if (texture.id != 0) {
      drawTexture(texture, R4pos(rect), size, origin, tint);
   }
   drawText(font, R4anchor(rect, origin, CENTER), text.c_str(), getFontSizeScaled(35.0f * scale), CENTER, tint);
   drawKeybindIndicator(font, keybind, R4anchor(rect, origin, TOP_RIGHT), tint);
}

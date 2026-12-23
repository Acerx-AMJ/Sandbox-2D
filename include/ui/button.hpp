#pragma once
#include <raylib.h>
#include <string>

// Constants

constexpr inline Vector2 BUTTON_SIZE = {0.194f, 0.065f};
constexpr inline Vector2 RAW_BUTTON_PADDING = {0.019f, 0.019f};
constexpr inline Vector2 BUTTON_PADDING = {BUTTON_SIZE.x + RAW_BUTTON_PADDING.x, BUTTON_SIZE.y + RAW_BUTTON_PADDING.y};

// Button

struct Button {
   void init(Font font, Texture texture, Vector2 origin, const std::string &text, const std::string &keybind = "");
   void update(float dt);
   void render();

   // Members

   Font font;
   Texture2D texture {0};
   Rectangle rect = {0, 0, 0, 0};
   Vector2 origin = {0.5f, 0.5f};
   std::string text, keybind;

   bool hovering = false;
   bool down = false;
   bool clicked = false;
   bool favorite = false;
   bool disabled = false;

   float scale = 1.0f;
};

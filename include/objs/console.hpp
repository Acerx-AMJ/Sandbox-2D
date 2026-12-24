#pragma once
#include "ui/input.hpp"
#include <unordered_map>
#include <variant>
#include <vector>

struct Console {
   typedef std::variant<bool*, int*, float*, std::string*> Variable;
   
   void init(struct GameState &state);
   void update(float dt, struct GameState &state);
   void updateResponsiveness();
   void render();

   // Commands

   void output(const std::string &string, Color color = WHITE);
   void lex(struct GameState &state);
   bool handleCommand(std::vector<std::string> &args, struct GameState &state);

   // Members

   std::unordered_map<std::string, Variable> vars;
   std::vector<std::string> text, history;
   std::vector<Color> textColors;

   Input input;
   int scrollback = 0;
   int historyIndex = 0;
   bool ignoreCharsForThisFrame = false;

   Font font;
};

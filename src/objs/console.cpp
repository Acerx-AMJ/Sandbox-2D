#include "game/gameState.hpp"
#include "objs/console.hpp"
#include "mngr/data.hpp"
#include "objs/inventory.hpp"
#include "objs/parallax.hpp"
#include "objs/player.hpp"
#include "SRU/file.hpp"
#include "SRU/render.hpp"
#include "SRU/text.hpp"
#include "SRU/util.hpp"
#include <unordered_map>

// Constants

constexpr static int MAX_LINES = 7;
constexpr static int CONSOLE_FONT_SIZE = 35;
constexpr static int MAX_CONSOLE_CHARS = 512;

// Variables

static std::string variableToString(const Console::Variable &variable) {
   return std::visit([](auto *value) -> std::string {
      typedef std::decay_t<decltype(*value)> T;
      if constexpr (std::is_same_v<T, bool>) return *value ? "true" : "false";
      else if constexpr (std::is_same_v<T, std::string>) return *value;
      else return std::to_string(*value);
   }, variable);
}

static void assignVariable(const Console::Variable &variable, const std::string &text) {
   std::visit([&](auto *value) {
      typedef std::decay_t<decltype(*value)> T;
      if constexpr (std::is_same_v<T, bool>) *value = getBoolValue(text);
      else if constexpr (std::is_same_v<T, int>) *value = getIntValue(text);
      else if constexpr (std::is_same_v<T, float>) *value = getFloatValue(text);
      else *value = text;
   }, variable);
}

// Helper functions

static bool fail(Console &console, const std::vector<std::string> &args, const char *message) {
   console.output(TextFormat("%s: %s", args[0].c_str(), message), RED);
   return false;
}

static bool checkArgs(Console &console, const std::vector<std::string> &args, size_t min, size_t max) {
   return (args.size() >= min && args.size() <= max) || fail(console, args, TextFormat("wrong number of arguments. Expected %s arguments.", min == max ? TextFormat("%zu", min - 1) : TextFormat("%zu-%zu", min - 1, max - 1)));
}

static bool parseInt(Console &console, const std::vector<std::string> &args, size_t i, int &out) {
   bool ok;
   out = getIntValue(args[i], &ok);
   return ok || fail(console, args, TextFormat("expected a number, got '%s' instead.", args[i].c_str()));
}

static bool parsePosition(Console &console, const std::vector<std::string> &args, size_t start, const Map &map, int &x, int &y) {
   if (!parseInt(console, args, start, x) || !parseInt(console, args, start + 1, y)) return false;
   return map.isPositionValid(x, y) || fail(console, args, TextFormat("coordinates (%d, %d) are out of bounds", x, y));
}


template<class T, typename ID>
static bool parseID(Console &console, const std::vector<std::string> &args, size_t i, const Registry<T, ID> &reg, ID &id) {
   if (reg.isNameValid(args[i])) {
      id = reg.getID(args[i]);
      return true;
   }
   bool ok;
   int value = getIntValue(args[i], &ok);
   if (!ok || !reg.isIDValid(value)) return fail(console, args, TextFormat("invalid ID or name '%s'", args[i].c_str()));
   id = value;
   return true;
}

// Commands

static bool c_help(Console &console, std::vector<std::string> &args, GameState&) {
   console.output("Controls:", GRAY);
   console.output("UP - previous command from history.");
   console.output("DOWN - next command from history.");
   console.output("ENTER - run command.");
   console.output("ESC/GRAVE - close.");
   console.output("Operators:", GRAY);
   console.output("& - execute next command only if the last was successful.");
   console.output("| - execute next command only if the last failed.");
   console.output("; - execute next command.");
   console.output("Commands:", GRAY);
   console.output("echo [MSG] - echo a message to the console.");
   console.output("hist - output command history.");
   console.output("chist, cinv, clear - clear command history/inventory/console.");
   console.output("time [TIME] - set time of day.");
   console.output("tp [X] [Y] - teleport player to the given coordinates.");
   console.output("spawnpoint [X] [Y] - set player spawn point to the given coordinates.");
   console.output("pos - show current coordinates.");
   console.output("hp/maxhp [HP] - set health/maximum health.");
   console.output("kill - kill the player.");
   console.output("place [ID/NAME] [X] [Y] - set block with the id/name at the given coordinates.");
   console.output("fill [ID/NAME] [SX] [SY] [DX] [DY] - fill blocks with the id/name from coordinates (SX; SY) to (DX; DY).");
   console.output("placew [ID/NAME] [X] [Y] - set wall with the id/name at the given coordinates.");
   console.output("fillw [ID/NAME] [SX] [SY] [DX] [DY] - fill walls with the id/name from coordinates (SX; SY) to (DX; DY).");
   console.output("placeq [ID/NAME] [X] [Y] - set liquid with the id/name at the given coordinates.");
   console.output("fillq [ID/NAME] [SX] [SY] [DX] [DY] - fill liquids with the id/name from coordinates (SX; SY) to (DX; DY).");
   console.output("placef [ID/NAME] [X] [Y] - attempt to place specified furniture at coordinates (X; Y).");
   console.output("give [NAME] [COUNT] - give specified item to the player.");
   console.output("set [VAR] [VALUE] - set VAR to VALUE.");
   console.output("list - list all variables.");
   console.output("listitems, listblocks, listfurniture, listliquids, listcraftable, furniturecount - self explanatory.");
   console.output("craft [ID/NAME] [COUNT] - attemp to craft recipe COUNT times.");
   console.output("exit - exit the console. Or simply press ESC!");
   console.output("Scroll back with the scroll wheel to see more commands.", GRAY);
   return true;
}

static bool c_echo(Console &console, std::vector<std::string> &args, GameState&) {
   args.erase(args.begin());
   std::string message = join(args);
   console.output(message);
   return true;
}

static bool c_tp(Console &console, std::vector<std::string> &args, GameState &state) {
   int x, y;
   if (!checkArgs(console, args, 3, 3) || !parsePosition(console, args, 1, state.map, x, y)) return false;
   state.player.maximumY = y; // Reset fall height for safety purposes
   state.player.ignoreCollision = true;
   state.player.position.x = x;
   state.player.position.y = y;
   console.output(TextFormat("tp: teleported to (X %d; Y %d).", x, y));
   return true;
}

static bool c_spawnpoint(Console &console, std::vector<std::string> &args, GameState &state) {
   if (args.size() != 1 && args.size() != 3) {
      console.output("spawnpoint: expected 2 or no arguments.", RED);
      return false;
   }

   int x, y;
   if (args.size() == 1) {
      x = state.player.position.x;
      y = state.player.position.y;
   } else {
      parsePosition(console, args, 1, state.map, x, y);
   }

   state.player.spawnPos.x = x;
   state.player.spawnPos.y = y;
   console.output(TextFormat("spawnpoint: spawn position set to (X %d; Y %d).", x, y));
   return true;
}

static bool c_pos(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output(TextFormat("pos: your position is (X %d; Y %d).", (int)state.player.position.x, (int)state.player.position.y));
   return true;
}

static bool c_clear(Console &console, std::vector<std::string> &args, GameState &state) {
   console.text.clear();
   console.text.shrink_to_fit(); // Clear memory too

   console.textColors.clear();
   console.textColors.shrink_to_fit();
   console.scrollback = 0;
   return true;
}

static bool c_exit(Console &console, std::vector<std::string> &args, GameState &state) {
   console.input.typing = false;
   return true;
}

// Accounts as both HP and MAXHP command
static bool c_hp(Console &console, std::vector<std::string> &args, GameState &state) {
   int hp;
   if (!checkArgs(console, args, 2, 2) || !parseInt(console, args, 1, hp)) return false;
   state.player.timeSinceLastDamage = state.player.timeSpentRegenerating = 0.0f;
   (args[0] == "maxhp" ? state.player.maxHearts : state.player.hearts) = hp;
   state.player.hearts = std::min(state.player.maxHearts, state.player.hearts);
   console.output(TextFormat("%s: set health to %d.", args[0].c_str(), hp));
   return true;
}

static bool c_kill(Console &console, std::vector<std::string> &args, GameState &state) {
   state.player.hearts = 0;
   console.output("kill: killed player.");
   return true;
}

static bool c_time(Console &console, std::vector<std::string> &args, GameState &state) {
   if (!checkArgs(console, args, 2, 2)) return false;
   bool ok;
   float t = (getFloatValue(args[1], &ok) - 7.0f) * (360.0f / 24.0f);
   if (!ok) {
      console.output("time: expected first argument to be a number.", RED);
      return false;
   }

   state.background.currentTime = t;
   console.output(TextFormat("time: set time of day to %.2f.", t));
   return true;
}

static bool c_hist(Console &console, std::vector<std::string> &args, GameState &state) {
   // Don't show the current 'hist' command in history
   for (size_t i = 0; i + 1 < console.history.size(); ++i) {
      console.output(TextFormat("%5lu: %s", i + 1, console.history[i].c_str()));
   }
   return true;
}

static bool c_chist(Console &console, std::vector<std::string> &args, GameState &state) {
   console.history.clear();
   console.history.shrink_to_fit();
   console.output("chist: history cleared.");
   return true;
}

template<class T, typename ID, class F>
static bool placeCommand(Console &console, std::vector<std::string> &args, GameState &state, const Registry<T, ID> &reg, F place) {
   int x, y;
   ID id;
   if (!checkArgs(console, args, 4, 4) || !parsePosition(console, args, 2, state.map, x, y) || !parseID(console, args, 1, reg, id)) return false;
   place(x, y, id);
   console.output(TextFormat("%s: placed '%s' at (X %d; Y %d).", args[0].c_str(), reg.getName(id).c_str(), x, y));
   return true;
}

template<class T, typename ID, class F>
static bool fillCommand(Console &console, std::vector<std::string> &args, GameState &state, const Registry<T, ID> &reg, F fillRow) {
   int sx, sy, dx, dy;
   ID id;
   if (!checkArgs(console, args, 6, 6) || !parsePosition(console, args, 2, state.map, sx, sy)
    || !parsePosition(console, args, 4, state.map, dx, dy) || !parseID(console, args, 1, reg, id)) return false;
   if (sx > dx) std::swap(sx, dx);
   if (sy > dy) std::swap(sy, dy);
   for (int y = sy; y <= dy; ++y) fillRow(y * state.map.sizeX + sx, dx - sx + 1, id);
   console.output(TextFormat("%s: filled (X %d; Y %d) to (X %d; Y %d) with '%s'.", args[0].c_str(), sx, sy, dx, dy, reg.getName(id).c_str()));
   return true;
}

static bool c_place(Console &console, std::vector<std::string> &args, GameState &state) {
   return placeCommand(console, args, state, Blocks, [&](int x, int y, blockid_t id) { state.map.setBlock(x, y, id); });
}

static bool c_placew(Console &console, std::vector<std::string> &args, GameState &state) {
   return placeCommand(console, args, state, Blocks, [&](int x, int y, blockid_t id) { state.map.setWall(x, y, id); });
}

static bool c_placeq(Console &console, std::vector<std::string> &args, GameState &state) {
   return placeCommand(console, args, state, Liquids, [&](int x, int y, liquidid_t id) {
      state.map.deleteBlock(x, y);
      state.map.setLiquid(x, y, id, id == 0 ? 0 : MAX_LIQUID_LAYERS);
   });
}

static bool c_placef(Console &console, std::vector<std::string> &args, GameState &state) {
   return placeCommand(console, args, state, Furnit, [&](int x, int y, furnitureid_t id) { generateFurniture(x, y, state.map, id, state.player.flipX); });
}

static bool c_fill(Console &console, std::vector<std::string> &args, GameState &state) {
   return fillCommand(console, args, state, Blocks, [&](int i, int n, blockid_t id) {
      state.map.fill(i, n, id);
      state.map.fillLiquids(i, n, 0);
      state.map.fillLiquidHeights(i, n, 0);
   });
}

static bool c_fillw(Console &console, std::vector<std::string> &args, GameState &state) {
   return fillCommand(console, args, state, Blocks, [&](int i, int n, blockid_t id) { state.map.fillWalls(i, n, id); });
}

static bool c_fillq(Console &console, std::vector<std::string> &args, GameState &state) {
   return fillCommand(console, args, state, Liquids, [&](int i, int n, liquidid_t id) {
      state.map.fillLiquids(i, n, id);
      state.map.fillLiquidHeights(i, n, id == 0 ? 0 : MAX_LIQUID_LAYERS);
      if (id != 0) state.map.fill(i, n, 0);
   });
}

static bool c_give(Console &console, std::vector<std::string> &args, GameState &state) {
   Item item;
   item.count = 1;
   if (!checkArgs(console, args, 2, 3) || !parseID(console, args, 1, Items, item.id)) return false;

   if (args.size() == 3) {
      bool ok;
      item.count = getIntValue(args[2], &ok);
      if (!ok || item.count <= 0) {
         console.output("give: expected second argument to be positive number.", RED);
         return false;
      }
   }

   if (item.count > Items.get(item.id).stackSize) {
      console.output("give: invalid second argument, count exceeded stack size. Defaulting to stack size.", RED);
      item.count = Items.get(item.id).stackSize;
   }
   console.output(TextFormat("give: gave %d of '%s'.", item.count, args[1].c_str()));
   state.inventory.placeItemOrDrop(item);
   return true;
}

static bool c_cinv(Console &console, std::vector<std::string> &args, GameState &state) {
   state.inventory.selection = {};
   std::fill_n(state.inventory.items, INVENTORY_SLOTS, Item{});
   return true;
}

static bool c_set(Console &console, std::vector<std::string> &args, GameState &state) {
   if (!checkArgs(console, args, 3, 3)) return false;
   auto it = console.vars.find(args[1]);
   if (it == console.vars.end()) {
      console.output(TextFormat("set: unknown variable '%s'.", args[1].c_str()), RED);
      return false;
   }
   assignVariable(it->second, args[2]);
   console.output(TextFormat("set: set variable '%s' to '%s'.", args[1].c_str(), variableToString(it->second).c_str()));
   return true;
}

static bool c_list(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("Variables:", GRAY);
   for (auto &[key, value] : console.vars) {
      console.output(TextFormat("%s: %s", key.c_str(), variableToString(value).c_str()));
   }
   console.output("Scroll back with the scroll wheel to see more variables.", GRAY);
   console.output("Changing some of these might result in crashes or unrecoverable worlds. Use at your own risk.", GRAY);
   return true;
}

static bool c_listitems(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("Items:", GRAY);
   for (size_t i = 1; i < Items.count; ++i) {
      const ItemData &item = Items.get(i);
      const char *type;
      const char *subtype = (item.isMaterial ? "(Material)" : "");

      switch (item.action) {
      case ItemActionType::placeBlock: type = "Block"; break;
      case ItemActionType::placeWall: type = "Wall"; break;
      case ItemActionType::placeFurniture: type = "Furniture"; break;
      case ItemActionType::placeLiquid: type = "Liquid"; break;
      case ItemActionType::tool: {
         switch (item.tool.type) {
         case ToolType::pickaxe: type = "Pickaxe"; break;
         case ToolType::axe: type = "Axe"; break;
         case ToolType::hammer: type = "Hammer"; break;
         default: type = "Tool"; break;
         }
         break;
      }
      default: type = "None"; break;
      }
      console.output(TextFormat("%3zu: %s - %s %s", i, Items.getName(i).c_str(), type, subtype));
   }
   console.output("Scroll back with the scroll wheel to see more items.", GRAY);
   console.output("Get them with the 'give NAME/ID COUNT' command.", GRAY);
   console.output(TextFormat("There are %zu materials.", MaterialCount), GRAY);
   return true;
}

static bool c_listblocks(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("Blocks:", GRAY);
   for (size_t i = 0; i < Blocks.count; ++i) {
      const BlockData &block = Blocks.get(i);
      std::string type;

      for (const auto &[name, attr]: BlockTypes) {
         if (BlockTypeHas(block.attributes, attr)) {
            type += name + ' ';
         }
      }
      console.output(TextFormat("%3zu: %s - %s", i, Blocks.getName(i).c_str(), type.c_str()), WHITE);
   }
   console.output("Scroll back with the scroll wheel to see more blocks.", GRAY);
   return true;
}

static bool c_listfurniture(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("Furniture:", GRAY);
   for (size_t i = 1; i < Furnit.count; ++i) {
      const FurnitureData &furniture = Furnit.get(i);
      std::string type = "none";

      for (const auto &[name, t]: FurnitureTypes) {
         if (t == furniture.type) {
            type = name;
            break;
         }
      }
      console.output(TextFormat("%3zu: %s - %s", i, Furnit.getName(i).c_str(), type.c_str()), WHITE);
   }
   console.output("Scroll back with the scroll wheel to see more furniture.", GRAY);
   return true;
}

static bool c_listliquids(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("Liquids:", GRAY);
   for (size_t i = 0; i < Liquids.count; ++i) {
      console.output(TextFormat("%3zu: %s", i, Liquids.getName(i).c_str()), WHITE);
   }
   console.output("Scroll back with the scroll wheel to see more liquids.", GRAY);
   return true;
}

static bool c_furniturecount(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output(TextFormat("There are %zu pieces of furniture in the world.", state.map.furniture.size()));
   return true;
}

static bool c_craft(Console &console, std::vector<std::string> &args, GameState &state) {
   recipeid_t id;
   if (!checkArgs(console, args, 2, 3) || !parseID(console, args, 1, Recipes, id)) return false;

   int craftCount = 1;
   if (args.size() == 3) {
      bool ok;
      craftCount = getIntValue(args[2], &ok);
      if (!ok || craftCount <= 0) {
         console.output("craft: expected second argument to be a positive number.", RED);
         return false;
      }
   }

   if (!state.inventory.open) state.inventory.constructCraftableRecipes(state.player.craftingStationsInRange);
   Item item = state.inventory.attemptToCraft(state.player.craftingStationsInRange, id, craftCount);

   if (item.id == 0) {
      console.output("craft: insufficient items or no crafting station, cannot craft.", RED);
      return false;
   }

   console.output(TextFormat("Successfully crafted %d '%s'.", item.count, Items.getName(item.id).c_str()));
   state.inventory.placeItemOrDrop(item);
   state.inventory.constructRecipeData();
   return true;
}

static bool c_listcraftable(Console &console, std::vector<std::string> &args, GameState &state) {
   console.output("With the current materials it is possible to craft:", GRAY);
   if (!state.inventory.open) state.inventory.constructCraftableRecipes(state.player.craftingStationsInRange);

   for (const DisplayRecipe &recipe: state.inventory.displayRecipes) {
      int count = Recipes.get(recipe.recipe).count;
      console.output(TextFormat("%3zu: %s (%d -> %d)", recipe.recipe, Recipes.getName(recipe.recipe).c_str(), count, recipe.count * count));
   }
   console.output("Scroll back with the scroll wheel to see more craftable recipes.", GRAY);
   console.output("Craft using the 'craft ID/NAME COUNT' command.", GRAY);
   return true;
}

// Some commands that we won't include in help. Normies will NEVER find out!111

static bool c_divineintelect(Console &console, std::vector<std::string> &args, GameState &state) {
   for (int i = 0; i < MAX_LINES; ++i) {
      constexpr static std::initializer_list<Color> colors = {RED, ORANGE, YELLOW, LIME, GREEN, SKYBLUE, BLUE, PURPLE, PINK};
      std::string name = getRandomLineFromFile("assets/config/adjectives.txt") + " " + getRandomLineFromFile("assets/config/nouns.txt");
      console.output(name, randomElement(colors));
   }
   return true;
}

// Command map

static const std::unordered_map<std::string, bool(*)(Console&, std::vector<std::string>&, GameState&)> COMMANDS {
   {"help", c_help}, {"echo", c_echo}, {"tp", c_tp}, {"spawnpoint", c_spawnpoint}, {"pos", c_pos}, {"clear", c_clear},
   {"cinv", c_cinv}, {"exit", c_exit}, {"hp", c_hp}, {"maxhp", c_hp}, {"kill", c_kill}, {"time", c_time}, {"hist", c_hist},
   {"chist", c_chist}, {"place", c_place}, {"fill", c_fill}, {"placew", c_placew}, {"fillw", c_fillw}, {"placeq", c_placeq},
   {"fillq", c_fillq}, {"placef", c_placef}, {"give", c_give}, {"set", c_set}, {"list", c_list}, {"listitems", c_listitems},
   {"listblocks", c_listblocks}, {"listfurniture", c_listfurniture}, {"listliquids", c_listliquids}, {"furniturecount", c_furniturecount},
   {"craft", c_craft}, {"listcraftable", c_listcraftable}, {"divineintelect", c_divineintelect}
};

// Init

void Console::init(GameState &state) {
   input.wrapinput = false;
   input.cursor = true;
   input.textOrigin = CENTER_RIGHT;
   input.init({0}, TOP_LEFT, MAX_CONSOLE_CHARS, "'help' for a list of commands.");
   updateResponsiveness();

   vars = {
      {"position.x", &state.player.position.x}, {"position.y", &state.player.position.y},
      {"respawn_time", &state.timeToRespawn}, {"pickup_range", &state.maxPickupRange},
      {"tool_range", &state.maxToolRange}, {"spawnpos.x", &state.player.spawnPos.x},
      {"spawnpos.y", &state.player.spawnPos.y}, {"velocity.x", &state.player.velocity.x},
      {"velocity.y", &state.player.velocity.y}, {"breath", &state.player.breath},
      {"hp", &state.player.hearts}, {"maxhp", &state.player.maxHearts},
      {"immunity_time", &state.player.immunityFrame}, {"block_placement_speed", &state.player.blockPlacementSpeed},
      {"creative", &state.player.creative}, {"inventory.open", &state.inventory.open},
      {"inventory.selected", &state.inventory.selected}, {"inventory.selected.count", &state.inventory.selection.item.count},
      {"map.width", &state.map.sizeX}, {"map.height", &state.map.sizeY}, {"map.name", &state.worldName},
      {"map.lighting_enabled", &state.map.lightingEnabled}, {"map.liquid_shader_enabled", &state.map.liquidShaderEnabled},
      {"physics.counter", &state.physics.counter}, {"physics.ticks", &state.physics.ticks},
      {"camera.offset.x", &state.camera.offset.x}, {"camera.offset.y", &state.camera.offset.y},
      {"camera.target.x", &state.camera.target.x}, {"camera.target.y", &state.camera.target.y},
      {"camera.rotation", &state.camera.rotation}, {"camera.zoom", &state.camera.zoom},
      {"camera.zoom.min", &state.minCameraZoom}, {"camera.zoom.max", &state.maxCameraZoom}, {"camera.follow_speed", &state.cameraFollowSpeed},
   };
}

void Console::output(const std::string &string, Color color) {
   size_t last = text.size();
   divideTextInPlace(text, string, ChewyFont, input.rect.width - mapRatioToX(0.01f, WINDOW_AREA, CUBIC_RATIO), getFontSizeScaled(CONSOLE_FONT_SIZE));

   for (size_t i = last; i < text.size(); ++i) {
      textColors.push_back(color);
   }
}

// Update

void Console::update(float dt, GameState &state) {
   if (ignoreCharsForThisFrame) {
      ignoreCharsForThisFrame = false;
      return;
   }

   bool wastyping = input.typing;
   input.update(dt);

   if (wastyping && !input.typing && IsKeyPressed(KEY_ENTER)) {
      input.typing = true;
      lex(state);
      input.text.clear();
      scrollback = std::max(0, (int)text.size() - MAX_LINES);
      historyIndex = 0;
   }

   if (input.typing && !history.empty() && (IsKeyPressed(KEY_UP) || IsKeyPressedRepeat(KEY_UP))) {
      historyIndex = (historyIndex <= 0 ? history.size() - 1 : historyIndex - 1);
      input.text = history[historyIndex];
   } else if (input.typing && !history.empty() && (IsKeyPressed(KEY_DOWN) || IsKeyPressedRepeat(KEY_DOWN))) {
      historyIndex = (historyIndex + 1) % history.size();
      input.text = history[historyIndex];
   }

   if (input.changed) {
      historyIndex = 0;
   }

   if (input.typing) {
      float wheel = GetMouseWheelMove();
      if (wheel >= 1.0f) {
         scrollback = std::max(0, scrollback - 1);
      } else if (wheel <= -1.0f) {
         scrollback = std::min(std::max(0, (int)text.size() - MAX_LINES), scrollback + 1);
      }
   }
}

void Console::updateResponsiveness() {
   input.rect = mapRatioToArea(R4(0.0f, 1.0f, 0.92f, 0.05f), BOTTOM_LEFT, WINDOW_AREA, CUBIC_RATIO);
}

// Render

void Console::render() {
   if (!input.typing) return;
   Rectangle area = mapRatioToArea(R4(0.0f, 1.0f, 0.92f, 0.3f), BOTTOM_LEFT, WINDOW_AREA, CUBIC_RATIO);
   Rectangle outputArea = mapRatioToArea(R4(0.0f, 1.0f, 0.92f, 0.3f - 0.05f), BOTTOM_LEFT, WINDOW_AREA, CUBIC_RATIO);

   float constX = area.x + mapRatioToX(0.005f, WINDOW_AREA, CUBIC_RATIO);
   float constY = area.y + mapRatioToY(0.005f, WINDOW_AREA, CUBIC_RATIO);
   float paddingY = mapRatioToHeight((1.0f - 0.005f) / MAX_LINES, outputArea, CUBIC_RATIO);

   drawRect(input.rect, TOP_LEFT, Fade(BLACK, 0.9f));
   drawRect(area, TOP_LEFT, Fade(BLACK, 0.75f));
   input.render();

   for (int i = scrollback; i < scrollback + MAX_LINES && (size_t)i < text.size(); ++i) {
      drawText(ChewyFont, {constX, constY + (i - scrollback) * paddingY}, text[i].c_str(), getFontSizeScaled(CONSOLE_FONT_SIZE), TOP_LEFT, textColors[i]);
   }
}

// Lexing/command logic

void Console::lex(GameState &state) {
   if (input.text.empty()) {
      return;
   }
   
   // Only push back a command to history if it wasn't reran
   if (history.size() == 0 || input.text != history.back()) {
      history.push_back(input.text);
   }

   std::vector<std::string> args;
   for (size_t index = 0; index < input.text.size(); ++index) {
      char ch = input.text[index];

      if (ch == ';') {
         if (args.empty()) {
            output("operator ';': no command to execute.", RED);
            return;
         }
         handleCommand(args, state);
         args.clear();
      } else if (ch == '&') {
         if (args.empty()) {
            output("operator '&': no command to execute.", RED);
            return;
         }
         
         if (!handleCommand(args, state)) return;
         args.clear();
      } else if (ch == '|') {
         if (args.empty()) {
            output("operator '|': no command to execute.", RED);
            return;
         }

         if (handleCommand(args, state)) return;
         args.clear();
      } else if (ch == '$') {
         std::string var;
         index += 1;
         if (index >= input.text.size()) {
            output("operator '$': no variable present.", RED);
            return;
         }

         for (ch = input.text[index]; index < input.text.size() && (std::isalnum(ch) || ch == '.'); ch = input.text[++index])
            var.push_back(ch);

         auto it = vars.find(var);
         if (it == vars.end()) {
            output(TextFormat("operator '$': no such variable '%s'.", var.c_str()), RED);
            return;
         }
         args.push_back(variableToString(it->second));
         index -= 1;
      } else if (ch == '"') {
         std::string str;
         index += 1;
         if (index >= input.text.size()) {
            output("operator '\"': unterminated string.", RED);
            return;
         }

         for (ch = input.text[index]; index < input.text.size() && ch != '"'; ch = input.text[++index])
            str.push_back(ch);

         if (index >= input.text.size() || ch != '"') {
            output("operator '\"': unterminated string.", RED);
            return;
         }
         args.push_back(str);
      } else if (std::isspace(ch)) {
         continue;
      } else {
         std::string arg;
         for (ch = input.text[index]; index < input.text.size() && !std::isspace(ch); ch = input.text[++index]) {
            if (ch == '&' || ch == '|' || ch == ';' || ch == '$') {
               index -= 1;
               break;
            }
            arg.push_back(ch);
         }
         args.push_back(arg);
      }
   }
   handleCommand(args, state);
}

bool Console::handleCommand(std::vector<std::string> &args, GameState &state) {
   if (args.empty()) {
      return false;
   }
   
   if (auto it = COMMANDS.find(args[0]); it != COMMANDS.end()) {
      return it->second(*this, args, state);
   } else {
      output("Invalid command. See 'help' for a list of commands.", RED);
      return false;
   }
}

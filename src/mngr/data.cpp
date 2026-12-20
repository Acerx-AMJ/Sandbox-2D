#include "mngr/data.hpp"
#include "objs/item.hpp"
#include "objs/map.hpp"
#include "SRU/assets.hpp"
#include "SRU/particles.hpp"
#include "SRU/text.hpp"
#include "SRU/util.hpp"
#include <SRU/file.hpp>
#include <algorithm>
#include <unordered_set>

// logging

void log(LogLevel level, const char *msg, ...) {
   switch (level) {
   case INFO: printf("INFO [S2D]: "); break;
   case WARNING: printf("WARNING [S2D]: "); break;
   case ERROR: printf("ERROR [S2D]: "); break;
   default: break;
   }

   va_list args;
   va_start(args, msg);
   vprintf(msg, args);
   va_end(args);
}

// data helpers

template<class T, typename ID>
inline static void registerNames(Registry<T, ID> &reg, std::vector<Header> &headers, const char *file) {
   reg.reserve(headers.size());
   for (Header &header: headers) {
      if (!reg.push(header.name)) {
         log(WARNING, "%s: Duplicate or overflowing entry '%s' is ignored.\n", file, header.name.c_str());
         header.lines.clear();
      }
   }
   headers.erase(std::remove_if(headers.begin(), headers.end(), [](Header &h) { return h.lines.empty(); }), headers.end());
}

template<class T, typename ID>
inline static bool readID(ID &id, const Registry<T, ID> &reg, const std::string &value, const Header &header, const char *label) {
   if (!reg.isNameValid(value)) {
      log(WARNING, "[%s] '%s': '%s' is not a valid object.\n", header.name.c_str(), label, value.c_str());
      return false;
   }
   id = reg.getID(value);
   return true;
}

template<class Value>
inline static bool readEnum(Value &set, const Value *(*get)(const std::string&), const std::string &value, const Header &header, const char *label) {
   const Value *type = get(value);
   if (type == nullptr) {
      log(WARNING, "[%s] '%s': '%s' is not a valid type.\n", header.name.c_str(), label, value.c_str());
      return false;
   }
   set = *type;
   return true;
}

template<typename T>
inline static T readValue(const char *name, T(*f)(const std::string&, bool*), const std::string &value, const Header &header, const char *field) {
   bool ok = true;
   T result = f(value, &ok);
   if (!ok) log(WARNING, "[%s] '%s': '%s' is not a valid %s.\n", header.name.c_str(), field, value.c_str(), name);
   return result;
}

template<typename T>
inline static T readValueSep(const char *name, T(*f)(const std::string&, char, bool*), const std::string &value, const Header &header, const char *field) {
   bool ok = true;
   T result = f(value, ',', &ok);
   if (!ok) log(WARNING, "[%s] '%s': '%s' is not a valid %s.\n", header.name.c_str(), field, value.c_str(), name);
   return result;
}

inline static float readFloat(const std::string &value, const Header &header, const char *field) { return readValue("number", getFloatValue, value, header, field); }
inline static int readInt(const std::string &value, const Header &header, const char *field) { return readValue("integer", getIntValue, value, header, field); }
inline static bool readBool(const std::string &value, const Header &header, const char *field) { return readValue("boolean", getBoolValue, value, header, field); }
inline static Vector2 readV2(const std::string &value, const Header &header, const char *field) { return readValueSep("vector2", getV2Value, value, header, field); }

// data functions

void loadData() {
   log(INFO, "Reading all config files...\n");
   std::vector<Header> blockHeaders = getHeadersFromConfig("assets/config/blocks.txt", "#", "[", "]", '=');
   std::vector<Header> liquidHeaders = getHeadersFromConfig("assets/config/liquids.txt", "#", "[", "]", '=');
   std::vector<Header> furnitureHeaders = getHeadersFromConfig("assets/config/furniture.txt", "#", "[", "]", '=');
   std::vector<Header> itemHeaders = getHeadersFromConfig("assets/config/items.txt", "#", "[", "]", '=');
   std::vector<Header> dropHeaders = getHeadersFromConfig("assets/config/drop_tables.txt", "#", "[", "]", '=');
   std::vector<Header> recipeHeaders = getHeadersFromConfig("assets/config/recipes.txt", "#", "[", "]", '=');

   log(INFO, "Running pre-pass for all files...\n");
   registerNames(Blocks, blockHeaders, "assets/config/blocks.txt");
   registerNames(Liquids, liquidHeaders, "assets/config/liquids.txt");
   registerNames(Furnit, furnitureHeaders, "assets/config/furniture.txt");
   registerNames(Items, itemHeaders, "assets/config/items.txt");
   registerNames(DropTables, dropHeaders, "assets/config/drop_tables.txt");
   registerNames(Recipes, recipeHeaders, "assets/config/recipes.txt");

   log(INFO, "Loading block data from 'assets/config/blocks.txt'...\n");
   loadBlockData(blockHeaders);
   log(INFO, "Loading liquid data from 'assets/config/liquids.txt'...\n");
   loadLiquidData(liquidHeaders);
   log(INFO, "Loading furniture data from 'assets/config/furniture.txt'...\n");
   loadFurnitureData(furnitureHeaders);
   log(INFO, "Loading item data from 'assets/config/items.txt'...\n");
   loadItemData(itemHeaders);
   log(INFO, "Loading drop table data from 'assets/config/drop_tables.txt'...\n");
   loadDropTableData(dropHeaders);
   log(INFO, "Loading recipe data from 'assets/config/recipes.txt'...\n");
   loadRecipeData(recipeHeaders);
}

void loadBlockData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      BlockData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         if (field == "texture") {
            if (value.empty()) {
               data.texture.id = 0;
               noTexture = true;
            }
            else {
               data.texture = getTexture(value);
            }
         }
         else if (field == "drop_table") {
            readID(data.tool.drop, DropTables, value, header, "drop_table");
         }
         else if (field == "break_speed") {
            data.tool.breakMultiplier = readFloat(value, header, "break_speed");
         }
         else if (field == "tool_power") {
            data.tool.power = readInt(value, header, "tool_power");
         }
         else if (field == "tool_power_required") {
            data.tool.powerRequired = readBool(value, header, "tool_power_required");
         }
         else if (field == "tool_type") {
            readEnum(data.tool.type, getToolTypeFromString, value, header, "tool_type");
         }
         else if (field == "drop_table_wall") {
            readID(data.wallTool.drop, DropTables, value, header, "drop_table_wall");
         }
         else if (field == "break_speed_wall") {
            data.wallTool.breakMultiplier = readFloat(value, header, "break_speed_wall");
         }
         else if (field == "tool_power_wall") {
            data.wallTool.power = readInt(value, header, "tool_power_wall");
         }
         else if (field == "tool_power_required_wall") {
            data.wallTool.powerRequired = readBool(value, header, "tool_power_required_wall");
         }
         else if (field == "tool_type_wall") {
            readEnum(data.wallTool.type, getToolTypeFromString, value, header, "tool_type_wall");
         }
         else if (field == "attributes") {
            std::vector<std::string> attributes = clean(split(value, ','));
            for (std::string &attribute: attributes) {
               BlockType type;
               if (readEnum(type, getBlockTypeFromString, attribute, header, "attributes")) {
                  data.attributes = data.attributes | type;
               }
            }
         }
         else if (field == "dirt_grass_opposite") {
            readID(data.dirtGrassOpposite, Blocks, value, header, "Dirt/Grass opposite (block)");
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Blocks.set(header.name, data);
   }
}

void loadLiquidData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      LiquidData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         if (field == "texture") {
            if (value.empty()) {
               data.texture.id = 0;
               noTexture = true;
            }
            else {
               data.texture = getTexture(value);
            }
         }
         else if (field == "update_speed") {
            data.updateSpeed = readInt(value, header, "update_speed");
         }
         else if (field == "move_speed_multiplier") {
            data.moveSpeedMultiplier = readFloat(value, header, "move_speed_multiplier");
         }
         else if (field == "natural_light") {
            data.naturalLight = readBool(value, header, "natural_light");
         }
         else if (field == "glow") {
            data.glow = readBool(value, header, "glow");
         }
         else if (field == "damage_player") {
            data.damagePlayer = readBool(value, header, "damage_player");
         }
         else if (field == "damage_min") {
            data.damageMin = readInt(value, header, "damage_min");
         }
         else if (field == "damage_max") {
            data.damageMax = readInt(value, header, "damage_max");
         }
         else if (field == "conversion") {
            std::vector<Line> dictionary = getDictionaryValue(value, ',', '=');
            for (auto &[field, value]: dictionary) {
               if (!Blocks.isNameValid(value)) {
                  log(WARNING, "[%s] 'conversion': Block '%s' does not exist.\n", header.name.c_str(), value.c_str());
                  continue;
               }

               if (!Liquids.isNameValid(field)) {
                  log(WARNING, "[%s] 'conversion': Liquid '%s' does not exist.\n", header.name.c_str(), field.c_str());
                  continue;
               }
               data.conversionTable[Liquids.getID(field)] = Blocks.getID(value);
            }
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Liquids.set(header.name, data);
   }
}

void loadFurnitureData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      FurnitureData data;
      bool noTexture = false;
      std::vector<blockid_t> saplingSoils, treeSoils;

      for (auto &[field, value]: header.lines) {
         if (field == "texture") {
            if (value.empty()) {
               data.texture.id = 0;
               noTexture = true;
            }
            else {
               data.texture = getTexture(value);
            }
         }
         else if (field == "type") {
            readEnum(data.type, getFurnitureTypeFromString, value, header, "type");
         }
         else if (field == "texture_size") {
            data.textureSize = readInt(value, header, "texture_size");
         }
         else if (field == "tree_size_min") {
            data.treeSizeMin = readInt(value, header, "tree_size_min");
         }
         else if (field == "tree_size_max") {
            data.treeSizeMax = readInt(value, header, "tree_size_max");
         }
         else if (field == "tree_root_chance") {
            data.treeRootChance = readInt(value, header, "tree_root_chance");
         }
         else if (field == "tree_branch_chance") {
            data.treeBranchChance = readInt(value, header, "tree_branch_chance");
         }
         else if (field == "tree_is_cactus") {
            data.treeIsCactus = readBool(value, header, "tree_is_cactus");
         }
         else if (field == "tree_cactus_flower_chance") {
            data.treeCactusFlowerChance = readInt(value, header, "tree_cactus_flower_chance");
         }
         else if (field == "sapling_grows_into") {
            readID(data.saplingGrowsInto, Furnit, value, header, "sapling_grows_into");
         }
         else if (field == "sapling_grow_speed_min") {
            data.saplingGrowSpeedMin = readFloat(value, header, "sapling_grow_speed_min");
         }
         else if (field == "sapling_grow_speed_max") {
            data.saplingGrowSpeedMax = readFloat(value, header, "sapling_grow_speed_max");
         }
         else if (field == "size") {
            data.furnitureSize = readV2(value, header, "size");
         }
         else if (field == "face_player") {
            data.shouldFacePlayer = readBool(value, header, "face_player");
         }
         else if (field == "sapling_soil") {
            std::vector<std::string> array = clean(split(value, ','));
            for (std::string &soil: array) {
               blockid_t id;
               if (readID(id, Blocks, soil, header, "sapling_soil")) {
                  saplingSoils.push_back(id);
               }
            }
         }
         else if (field == "tree_soil") {
            std::vector<std::string> array = clean(split(value, ','));
            for (std::string &soil: array) {
               blockid_t id;
               if (readID(id, Blocks, soil, header, "tree_soil")) {
                  treeSoils.push_back(id);
               }
            }
         }
         else if (field == "drop_table") {
            readID(data.tool.drop, DropTables, value, header, "drop_table");
         }
         else if (field == "break_speed") {
            data.tool.breakMultiplier = readFloat(value, header, "break_speed");
         }
         else if (field == "tool_power") {
            data.tool.power = readInt(value, header, "tool_power");
         }
         else if (field == "tool_power_required") {
            data.tool.powerRequired = readBool(value, header, "tool_power_required");
         }
         else if (field == "tool_type") {
            readEnum(data.tool.type, getToolTypeFromString, value, header, "tool_type");
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      setFurniture(header.name, data, saplingSoils, treeSoils);
   }
}

void loadItemData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      ItemData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         if (field == "texture") {
            if (value.empty()) {
               data.texture.id = 0;
               noTexture = true;
            }
            else {
               data.texture = getTexture(value);
            }
         }
         else if (field == "material_type") {
            readEnum(data.materialType, getMaterialTypeFromString, value, header, "material_type");
            if (!data.isMaterial) MaterialCount += 1;
            data.isMaterial = true;
         }
         else if (field == "block") {
            readID(data.block, Blocks, value, header, "block");
         }
         else if (field == "wall") {
            readID(data.wall, Blocks, value, header, "wall");
         }
         else if (field == "furniture") {
            readID(data.furniture, Furnit, value, header, "furniture");
         }
         else if (field == "liquid") {
            readID(data.liquid, Liquids, value, header, "liquid");
         }
         else if (field == "stack_size") {
            data.stackSize = readInt(value, header, "stack_size");
         }
         else if (field == "action") {
            readEnum(data.action, getItemActionTypeFromString, value, header, "action");
         }
         else if (field == "tool_type") {
            readEnum(data.tool.type, getToolTypeFromString, value, header, "tool_type");
            data.action = ItemActionType::tool;
         }
         else if (field == "tool_power") {
            data.tool.power = readInt(value, header, "tool_power");
         }
         else if (field == "tool_break_multiplier") {
            data.tool.breakMultiplier = readFloat(value, header, "tool_break_multiplier");
         }
         else if (field == "action_size_multiplier") {
            data.actionSizeMultiplier = readFloat(value, header, "action_size_multiplier");
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }

      if (data.action != ItemActionType::tool && data.tool.type != ToolType::none) {
         log(WARNING, "[%s]: Cannot change the action of a tool.\n", header.name.c_str());
         continue;
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Items.set(header.name, data);
   }
}

void loadDropTableData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      DropTable data;

      for (auto &[field, value]: header.lines) {
         if (field == "table") {
            std::vector<Line> dictionary = getDictionaryValue(value, ',', '=');
            data.drops.reserve(data.drops.size() + dictionary.size()); // in case someone defines table multiple times
            
            for (auto &[item, values]: dictionary) {
               std::vector<std::string> array = clean(split(values, ';'));
               if (array.size() > 3) {
                  log(WARNING, "loadDropTableData: Too many values for drop table '%s=%s'.\n", item.c_str(), values.c_str());
                  continue;
               }
               if (!Items.isNameValid(item)) {
                  log(WARNING, "loadDropTableData: Item '%s' does not exist.\n", item.c_str());
                  continue;
               }
               itemid_t id = Items.getID(item);
               float dropChance = (array.size() > 0 ? getFloatValue(array[0]) : 1.0f);
               int dropMin = (array.size() > 1 ? getIntValue(array[1]) : 1);
               int dropMax = (array.size() > 2 ? getIntValue(array[2]) : 1);
               data.drops.emplace_back(id, dropChance, dropMin, dropMax);
            }
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }
      DropTables.set(header.name, data);
   }
}

void loadRecipeData(const std::vector<Header> &headers) {
   std::unordered_set<itemid_t> usedItems;

   for (const Header &header: headers) {
      RecipeData data;
      usedItems.clear();

      for (auto &[field, value]: header.lines) {
         if (field == "output") {
            readID(data.result, Items, value, header, "output");
         }
         else if (field == "count") {
            data.count = readInt(value, header, "count");
         }
         else if (field == "input") {
            std::vector<std::string> values = clean(split(value, ','));
            data.inputs.reserve(data.inputs.size() + values.size());

            for (const std::string &value: values) {
               std::vector<std::string> input = clean(split(value, ';'));
               if (input.empty() || input.size() > 2) {
                  log(WARNING, "[%s]: Invalid input, expected item name and count, got %zu element object instead.\n", header.name.c_str(), input.size());
                  continue;
               }

               if (!startsWith(input[0], "type:")) {
                  if (!Items.isNameValid(input[0])) {
                     log(WARNING, "[%s]: Invalid input, expected first element to be an item name.\n", header.name.c_str());
                     continue;
                  }

                  itemid_t id = Items.getID(input[0]);
                  if (!usedItems.insert(id).second) {
                     log(WARNING, "[%s]: Invalid input, do not define the same item '%s' multiple times.", header.name.c_str(), input[0].c_str());
                     continue;
                  }

                  RecipeInput recipeInput;
                  recipeInput.item = id;
                  recipeInput.count = (input.size() == 1 ? 1 : getIntValue(input[1]));
                  data.inputs.push_back(recipeInput);

                  if (!Items.get(id).isMaterial) {
                     MaterialCount += 1; // For first appears only
                  }
                  Items.get(id).isMaterial = true; // Item is material
               }
               else {
                  std::string name = input[0].substr(5); // Ignoring 'type:'
                  const MaterialType *type = getMaterialTypeFromString(name);
                  if (type == nullptr) {
                     log(WARNING, "[%s]: Invalid input, no such material type '%s'.\n", header.name.c_str(), name.c_str());
                     continue;
                  }
                  RecipeInput recipeInput;
                  recipeInput.type = *type;
                  recipeInput.count = (input.size() == 1 ? 1 : getIntValue(input[1]));
                  data.inputs.push_back(recipeInput);
               }
            }
         }
         else {
            log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
         }
      }
      Recipes.set(header.name, data);
   }
}

void initParticles() {
   pushParticleCluster("dust", ParticleConfig{&getTexture("dust"), {V2(), V2(-1.3f), V2(), V2(0.5f), 0.99f, 0.0f, -720.0f, 0.0f, 0.5f}, {V2(), V2(1.3f), V2(), V2(0.9f), 1.01f, 360.0f, 720.0f, 0.0f, 1.3f}, 8});
}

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

Font ChewyFont;

// Logging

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

// Data helper functions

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

inline static bool isOk(bool ok, const Header &header, const std::string &value, const char *label, const char *object) {
   if (!ok) log(WARNING, "[%s] '%s': '%s' is not a valid %s.\n", header.name.c_str(), label, value.c_str(), object);
   return ok;
}

template<class T, typename ID>
inline static bool readID(ID &id, const Registry<T, ID> &reg, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   if (!isOk(reg.isNameValid(value), header, value, label, "object")) return true;
   id = reg.getID(value);
   return true;
}

template<class Value>
inline static bool readEnum(Value &set, const std::unordered_map<std::string, Value> &map, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   if (auto it = map.find(value); isOk(it != map.end(), header, value, label, "type")) {
      set = it->second;
   }
   return true;
}

template<typename T>
inline static bool readValue(const char *name, T(*f)(const std::string&, bool*), T &set, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   bool ok = true;
   T result = f(value, &ok);
   if (!isOk(ok, header, value, label, name)) return true;
   set = result;
   return true;
}

template<typename T>
inline static bool readValueSep(const char *name, T(*f)(const std::string&, char, bool*), T &set, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   bool ok = true;
   T result = f(value, ',', &ok);
   if (!isOk(ok, header, value, label, name)) return true;
   set = result;
   return true;
}

inline static bool readFloat(float &set, const std::string &value, const std::string &field, const Header &header, const char *label) { return readValue("number", getFloatValue, set, value, field, header, label); }
inline static bool readInt(int &set, const std::string &value, const std::string &field, const Header &header, const char *label) { return readValue("integer", getIntValue, set, value, field, header, label); }
inline static bool readBool(bool &set, const std::string &value, const std::string &field, const Header &header, const char *label) { return readValue("boolean", getBoolValue, set, value, field, header, label); }
inline static bool readV2(Vector2 &set, const std::string &value, const std::string &field, const Header &header, const char *label) { return readValueSep("vector2", getV2Value, set, value, field, header, label); }
inline static bool readColor(Color &set, const std::string &value, const std::string &field, const Header &header, const char *label) { return readValueSep("color", getColorValue, set, value, field, header, label); }

inline static bool readTexture(bool &noTexture, Texture &texture, const std::string &value, const std::string &field, const char *label) {
   if (field != label) return false;
   if (value.empty()) {
      texture.id = 0;
      noTexture = true;
   }
   else {
      texture = getTexture(value);
      noTexture = false;
   }
   return true;
}

inline static void defaultTexture(bool noTexture, Texture &texture, const Header &header) {
   if (!noTexture && texture.id == 0) {
      texture = getTexture(header.name);
   }
}

inline static bool invalidField(const Header &header, const std::string &field) {
   log(WARNING, "[%s]: Invalid field '%s'.\n", header.name.c_str(), field.c_str());
   return false;
}

inline static bool readBlockAttributes(BlockType &blockType, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   std::vector<std::string> attributes = clean(split(value, ','));
   for (std::string &attribute: attributes) {
      if (auto it = BlockTypes.find(attribute); it != BlockTypes.end()) {
         blockType = blockType | it->second;
         continue;
      }
      log(WARNING, "[%s] '%s': '%s' is not a valid block attribute.\n", header.name.c_str(), label, attribute.c_str());
   }
   return true;
}

inline static bool readLiquidConversionTable(std::unordered_map<liquidid_t, blockid_t> &table, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   std::vector<Line> dictionary = getDictionaryValue(value, ',', '=');
   for (auto &[field, value]: dictionary) {
      if (!Blocks.isNameValid(value)) {
         log(WARNING, "[%s] '%s': Block '%s' does not exist.\n", header.name.c_str(), label, value.c_str());
         continue;
      }

      if (!Liquids.isNameValid(field)) {
         log(WARNING, "[%s] '%s': Liquid '%s' does not exist.\n", header.name.c_str(), label, field.c_str());
         continue;
      }
      table[Liquids.getID(field)] = Blocks.getID(value);
   }
   return true;
}

inline static bool readSoilData(std::vector<blockid_t> &soils, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   std::vector<std::string> array = clean(split(value, ','));
   for (std::string &soil: array) {
      if (!Blocks.isNameValid(soil)) {
         log(WARNING, "[%s] '%s': '%s' is not a valid block.\n", header.name.c_str(), label, soil.c_str());
         continue;
      }
      soils.push_back(Blocks.getID(soil));
   }
   return true;
}

inline static bool readRecipeInputs(std::vector<RecipeInput> &inputs, std::unordered_set<itemid_t> &usedItems, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   std::vector<std::string> values = clean(split(value, ','));
   inputs.reserve(inputs.size() + values.size());

   for (const std::string &value: values) {
      std::vector<std::string> input = clean(split(value, ';'));
      if (input.empty() || input.size() > 2) {
         log(WARNING, "[%s]: Invalid input '%s', expected item name and count, got %zu element object instead.\n", header.name.c_str(), value.c_str(), input.size());
         continue;
      }

      if (!Items.isNameValid(input[0])) {
         log(WARNING, "[%s]: Invalid input '%s', expected first element to be an item name.\n", header.name.c_str(), value.c_str());
         continue;
      }

      itemid_t id = Items.getID(input[0]);
      if (!usedItems.insert(id).second) {
         log(WARNING, "[%s]: Invalid input '%s', do not define the same item '%s' multiple times.\n", header.name.c_str(), value.c_str(), input[0].c_str());
         continue;
      }

      RecipeInput recipeInput;
      recipeInput.item = id;
      recipeInput.count = (input.size() == 1 ? 1 : getIntValue(input[1]));
      inputs.push_back(recipeInput);

      if (!Items.get(id).isMaterial) {
         MaterialCount += 1; // For first appears only
      }
      Items.get(id).isMaterial = true; // Item is material
   }
   return true;
}

inline static bool readSeedMix(ItemData &data, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   data.seedMixStart = SeedMixSaplings.size();

   std::vector<std::string> values = clean(split(value, ','));
   for (const std::string &value: values) {
      if (!Furnit.isNameValid(value) || Furnit.get(Furnit.getID(value)).type != FurnitureType::sapling) {
         log(WARNING, "[%s]: '%s': '%s' is not a valid sapling.\n", header.name.c_str(), field.c_str(), value.c_str());
         continue;
      }
      SeedMixSaplings.push_back(Furnit.getID(value));
      data.seedMixCount += 1;
   }
   return true;
}

inline static bool readDropTable(ToolData &data, const std::string &value, const std::string &field, const Header &header, const char *label) {
   if (field != label) return false;
   std::vector<std::string> dropTables = clean(split(value, ','));
   data.dropTableStart = DropTables.size();

   for (const std::string &dropTable: dropTables) {
      std::vector<std::string> array = clean(split(dropTable, ';'));
      if (array.size() > 4 || array.size() < 1) {
         log(WARNING, "[%s] '%s': Too many or no values for drop table '%s'.\n", header.name.c_str(), field.c_str(), dropTable.c_str());
         continue;
      }
      if (!Items.isNameValid(array[0])) {
         log(WARNING, "[%s] '%s': Item '%s' does not exist.\n", header.name.c_str(), field.c_str(), array[0].c_str());
         continue;
      }
      itemid_t id = Items.getID(array[0]);
      float dropChance = (array.size() > 1 ? getFloatValue(array[1]) : 1.0f);
      int dropMin = (array.size() > 2 ? getIntValue(array[2]) : 1);
      int dropMax = (array.size() > 3 ? getIntValue(array[3]) : 1);
      if (dropMin > dropMax) {
         log(WARNING, "[%s] '%s': Drop chance of item '%s' is invalid. drop_min (%d) <= drop_max (%d) failed.\n", header.name.c_str(), field.c_str(), array[0].c_str(), dropMin, dropMax);
         continue;
      }

      DropTables.emplace_back(id, dropChance, dropMin, dropMax);
      data.dropTableCount += 1;
   }
   return true;
}

// Data functions

void loadBlockData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      BlockData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         readTexture(noTexture, data.texture, value, field, "texture")
            || readID(data.tool.drop, Items, value, field, header, "drop")
            || readDropTable(data.tool, value, field, header, "drop_table")
            || readFloat(data.tool.breakMultiplier, value, field, header, "break_speed")
            || readInt(data.tool.power, value, field, header, "tool_power")
            || readBool(data.tool.powerRequired, value, field, header, "tool_power_required")
            || readEnum(data.tool.type, ToolTypes, value, field, header, "tool_type")
            || readID(data.wallTool.drop, Items, value, field, header, "drop_wall")
            || readDropTable(data.wallTool, value, field, header, "drop_table_wall")
            || readFloat(data.wallTool.breakMultiplier, value, field, header, "break_speed_wall")
            || readInt(data.wallTool.power, value, field, header, "tool_power_wall")
            || readBool(data.wallTool.powerRequired, value, field, header, "tool_power_required_wall")
            || readEnum(data.wallTool.type, ToolTypes, value, field, header, "tool_type_wall")
            || readID(data.dirtGrassOpposite, Blocks, value, field, header, "dirt_grass_opposite")
            || readBlockAttributes(data.attributes, value, field, header, "attributes")
            || readInt(data.grassGrowSpeedMin, value, field, header, "grass_grow_speed_min")
            || readInt(data.grassGrowSpeedMax, value, field, header, "grass_grow_speed_max")
            || readInt(data.lightRange, value, field, header, "light_range")
            || readColor(data.lightColor, value, field, header, "light_color")
            || invalidField(header, field);
      }

      if (data.grassGrowSpeedMax < data.grassGrowSpeedMin) {
         log(WARNING, "[%s]: grass_grow_speed_min (%d) <= grass_grow_speed_max (%d) failed. Swapping...\n", header.name.c_str(), data.grassGrowSpeedMin, data.grassGrowSpeedMax);
         std::swap(data.grassGrowSpeedMin, data.grassGrowSpeedMax);
      }
      defaultTexture(noTexture, data.texture, header);
      Blocks.set(header.name, data);
   }
}

void loadLiquidData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      LiquidData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         readTexture(noTexture, data.texture, value, field, "texture")
            || readInt(data.updateSpeed, value, field, header, "update_speed")
            || readFloat(data.moveSpeedMultiplier, value, field, header, "move_speed_multiplier")
            || readBool(data.damagePlayer, value, field, header, "damage_player")
            || readInt(data.damageMin, value, field, header, "damage_min")
            || readInt(data.damageMax, value, field, header, "damage_max")
            || readInt(data.lightRange, value, field, header, "light_range")
            || readColor(data.lightColor, value, field, header, "light_color")
            || readLiquidConversionTable(data.conversionTable, value, field, header, "conversion")
            || invalidField(header, field);
      }

      if (data.damageMax < data.damageMin) {
         log(WARNING, "[%s]: damage_min (%d) <= damage_max (%d) failed. Swapping...\n", header.name.c_str(), data.damageMin, data.damageMax);
         std::swap(data.damageMin, data.damageMax);
      }
      defaultTexture(noTexture, data.texture, header);
      Liquids.set(header.name, data);
   }
}

void loadFurnitureData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      std::vector<blockid_t> saplingSoils, treeSoils;
      FurnitureData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         readTexture(noTexture, data.texture, value, field, "texture")
            || readEnum(data.type, FurnitureTypes, value, field, header, "type")
            || readInt(data.textureSize, value, field, header, "texture_size")
            || readInt(data.treeSizeMin, value, field, header, "tree_size_min")
            || readInt(data.treeSizeMax, value, field, header, "tree_size_max")
            || readV2(data.treeTopSize, value, field, header, "tree_top_size")
            || readInt(data.treeRootChance, value, field, header, "tree_root_chance")
            || readInt(data.treeBranchChance, value, field, header, "tree_branch_chance")
            || readBool(data.treeIsCactus, value, field, header, "tree_is_cactus")
            || readBool(data.treeIsBamboo, value, field, header, "tree_is_bamboo")
            || readBool(data.treeIsPalm, value, field, header, "tree_is_palm")
            || readInt(data.treeCactusFlowerChance, value, field, header, "tree_cactus_flower_chance")
            || readID(data.saplingGrowsInto, Furnit, value, field, header, "sapling_grows_into")
            || readFloat(data.saplingGrowSpeedMin, value, field, header, "sapling_grow_speed_min")
            || readFloat(data.saplingGrowSpeedMax, value, field, header, "sapling_grow_speed_max")
            || readEnum(data.craftingStationType, CraftingStationTypes, value, field, header, "crafting_station_type")
            || readFloat(data.craftingRange, value, field, header, "crafting_range")
            || readFloat(data.interactionRange, value, field, header, "interaction_range")
            || readV2(data.furnitureSize, value, field, header, "size")
            || readBool(data.shouldFacePlayer, value, field, header, "face_player")
            || readSoilData(saplingSoils, value, field, header, "sapling_soil")
            || readSoilData(treeSoils, value, field, header, "tree_soil")
            || readID(data.tool.drop, Items, value, field, header, "drop")
            || readDropTable(data.tool, value, field, header, "drop_table")
            || readFloat(data.tool.breakMultiplier, value, field, header, "break_speed")
            || readInt(data.tool.power, value, field, header, "tool_power")
            || readBool(data.tool.powerRequired, value, field, header, "tool_power_required")
            || readEnum(data.tool.type, ToolTypes, value, field, header, "tool_type")
            || invalidField(header, field);
      }

      if (data.treeSizeMax < data.treeSizeMin) {
         log(WARNING, "[%s]: tree_size_min (%d) <= tree_size_max (%d) failed. Swapping...\n", header.name.c_str(), data.treeSizeMin, data.treeSizeMax);
         std::swap(data.treeSizeMin, data.treeSizeMax);
      }
      if (data.saplingGrowSpeedMax < data.saplingGrowSpeedMin) {
         log(WARNING, "[%s]: sapling_grow_speed_min (%.2f) <= sapling_grow_speed_max (%.2f) failed. Swapping...\n", header.name.c_str(), data.saplingGrowSpeedMin, data.saplingGrowSpeedMax);
         std::swap(data.saplingGrowSpeedMin, data.saplingGrowSpeedMax);
      }
      defaultTexture(noTexture, data.texture, header);
      setFurniture(header.name, data, saplingSoils, treeSoils);
   }
}

void loadItemData(const std::vector<Header> &headers) {
   for (const Header &header: headers) {
      ItemData data;
      bool noTexture = false;

      for (auto &[field, value]: header.lines) {
         readTexture(noTexture, data.texture, value, field, "texture")
            || readID(data.block, Blocks, value, field, header, "block")
            || readID(data.wall, Blocks, value, field, header, "wall")
            || readID(data.furniture, Furnit, value, field, header, "furniture")
            || readID(data.liquid, Liquids, value, field, header, "liquid")
            || readInt(data.stackSize, value, field, header, "stack_size")
            || readEnum(data.action, ItemActionTypes, value, field, header, "action")
            || readFloat(data.actionSizeMultiplier, value, field, header, "action_size_multiplier")
            || readEnum(data.tool.type, ToolTypes, value, field, header, "tool_type")
            || readInt(data.tool.power, value, field, header, "tool_power")
            || readFloat(data.tool.breakMultiplier, value, field, header, "tool_break_multiplier")
            || readID(data.giveOnUse, Items, value, field, header, "give_on_use")
            || readInt(data.giveOnUseCount, value, field, header, "give_on_use_count")
            || readBool(data.infiniteUses, value, field, header, "infinite_uses")
            || readSeedMix(data, value, field, header, "seed_mix_saplings")
            || invalidField(header, field);
      }
      if (data.tool.type != ToolType::none) data.action = ItemActionType::tool;
      defaultTexture(noTexture, data.texture, header);
      Items.set(header.name, data);
   }
}

void loadRecipeData(const std::vector<Header> &headers) {
   std::unordered_set<itemid_t> usedItems;

   for (const Header &header: headers) {
      RecipeData data;
      usedItems.clear();

      for (auto &[field, value]: header.lines) {
         readID(data.result, Items, value, field, header, "output")
            || readInt(data.count, value, field, header, "count")
            || readEnum(data.station, CraftingStationTypes, value, field, header, "crafting_station")
            || readRecipeInputs(data.inputs, usedItems, value, field, header, "input")
            || invalidField(header, field);
      }
      Recipes.set(header.name, data);
   }
}

void loadData() {
   constexpr static const char *BLOCK_CONFIG = "assets/config/blocks.txt",
                               *LIQUID_CONFIG = "assets/config/liquids.txt",
                               *FURNITURE_CONFIG = "assets/config/furniture.txt",
                               *ITEM_CONFIG = "assets/config/items.txt",
                               *RECIPE_CONFIG = "assets/config/recipes.txt";

   log(INFO, "Reading all config files...\n");
   std::vector<Header> blockHeaders = getHeadersFromConfig(BLOCK_CONFIG);
   std::vector<Header> liquidHeaders = getHeadersFromConfig(LIQUID_CONFIG);
   std::vector<Header> furnitureHeaders = getHeadersFromConfig(FURNITURE_CONFIG);
   std::vector<Header> itemHeaders = getHeadersFromConfig(ITEM_CONFIG);
   std::vector<Header> recipeHeaders = getHeadersFromConfig(RECIPE_CONFIG);

   log(INFO, "Running pre-pass for all files...\n");
   registerNames(Blocks, blockHeaders, BLOCK_CONFIG);
   registerNames(Liquids, liquidHeaders, LIQUID_CONFIG);
   registerNames(Furnit, furnitureHeaders, FURNITURE_CONFIG);
   registerNames(Items, itemHeaders, ITEM_CONFIG);
   registerNames(Recipes, recipeHeaders, RECIPE_CONFIG);

   log(INFO, "Loading block data from '%s'...\n", BLOCK_CONFIG);
   loadBlockData(blockHeaders);
   log(INFO, "Loading liquid data from '%s'...\n", LIQUID_CONFIG);
   loadLiquidData(liquidHeaders);
   log(INFO, "Loading furniture data from '%s'...\n", FURNITURE_CONFIG);
   loadFurnitureData(furnitureHeaders);
   log(INFO, "Loading item data from '%s'...\n", ITEM_CONFIG);
   loadItemData(itemHeaders);
   log(INFO, "Loading recipe data from '%s'...\n", RECIPE_CONFIG);
   loadRecipeData(recipeHeaders);
}

// Particles

void initParticles() {
   pushParticleCluster("dust", ParticleConfig{&getTexture("dust"), {V2(), V2(-1.3f), V2(), V2(0.5f), 0.99f, 0.0f, -720.0f, 0.0f, 0.5f}, {V2(), V2(1.3f), V2(), V2(0.9f), 1.01f, 360.0f, 720.0f, 0.0f, 1.3f}, 8});
}

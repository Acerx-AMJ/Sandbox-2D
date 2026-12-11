#include "mngr/data.hpp"
#include "mngr/log.hpp"
#include "objs/item.hpp"
#include "objs/map.hpp"
#include "SRU/assets.hpp"
#include <SRU/file.hpp>
#include "SRU/particles.hpp"
#include "SRU/text.hpp"
#include "SRU/util.hpp"

// data functions

void loadData() {
   log(INFO, "Reading all config files...\n");
   std::vector<Header> blockHeaders = getHeadersFromConfig("assets/config/blocks.txt", "#", "[", "]", '=');
   std::vector<Header> liquidHeaders = getHeadersFromConfig("assets/config/liquids.txt", "#", "[", "]", '=');
   std::vector<Header> furnitureHeaders = getHeadersFromConfig("assets/config/furniture.txt", "#", "[", "]", '=');
   std::vector<Header> itemHeaders = getHeadersFromConfig("assets/config/items.txt", "#", "[", "]", '=');
   std::vector<Header> dropHeaders = getHeadersFromConfig("assets/config/drop_tables.txt", "#", "[", "]", '=');
   std::vector<Header> recipeHeaders = getHeadersFromConfig("assets/config/recipes.txt", "#", "[", "]", '=');

   log(INFO, "Sizing all containers...\n");
   Blocks.reserve(blockHeaders.size());
   Liquids.reserve(liquidHeaders.size());
   Furnit.reserve(furnitureHeaders.size());
   Items.reserve(itemHeaders.size());
   DropTables.reserve(dropHeaders.size());
   Recipes.reserve(recipeHeaders.size());

   log(INFO, "Running pre-pass for all files...\n");
   for (const Header &header: blockHeaders) Blocks.push(header.name);
   for (const Header &header: liquidHeaders) Liquids.push(header.name);
   for (const Header &header: furnitureHeaders) Furnit.push(header.name);
   for (const Header &header: itemHeaders) Items.push(header.name);
   for (const Header &header: dropHeaders) DropTables.push(header.name);
   for (const Header &header: recipeHeaders) Recipes.push(header.name);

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
   log(INFO, "Loading done!\n");
}

void loadBlockData(std::vector<Header> &headers) {
   for (Header &header: headers) {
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
            if (!DropTables.isNameValid(value)) {
               log(WARNING, "loadBlockData: Drop table '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.dropTable = DropTables.getID(value);
         }
         else if (field == "break_speed") {
            data.breakSpeed = getFloatValue(value);
         }
         else if (field == "tool_power") {
            data.toolPower = getIntValue(value);
         }
         else if (field == "tool_power_required") {
            data.toolPowerRequired = getBoolValue(value);
         }
         else if (field == "tool_type") {
            const ToolType *type = getToolTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadBlockData: Tool type '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.toolType = *type;
         }
         else if (field == "drop_table_wall") {
            if (!DropTables.isNameValid(value)) {
               log(WARNING, "loadBlockData: Drop table '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.wallDropTable = DropTables.getID(value);
         }
         else if (field == "break_speed_wall") {
            data.wallBreakSpeed = getFloatValue(value);
         }
         else if (field == "tool_power_wall") {
            data.wallToolPower = getIntValue(value);
         }
         else if (field == "tool_power_required_wall") {
            data.wallToolPowerRequired = getBoolValue(value);
         }
         else if (field == "tool_type_wall") {
            const ToolType *type = getToolTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadBlockData: Tool type '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.wallToolType = *type;
         }
         else if (field == "attributes") {
            std::vector<std::string> attributes = clean(split(value, ','));
            for (std::string &attribute: attributes) {
               const BlockType *type = getBlockTypeFromString(attribute);
               if (type == nullptr) {
                  log(WARNING, "loadBlockData: Invalid block attribute '%s'.\n", attribute.c_str());
                  continue;
               }
               data.attributes = data.attributes | *type;
            }
         }
         else if (field == "dirt_grass_opposite") {
            if (!Blocks.isNameValid(value)) {
               log(WARNING, "loadBlockData: Dirt/Grass opposite (block) '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.dirtGrassOpposite = Blocks.getID(value);
         }
         else {
            log(WARNING, "loadBlockData: Invalid field '%s'.\n", field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Blocks.set(header.name, data);
   }
}

void loadLiquidData(std::vector<Header> &headers) {
   for (Header &header: headers) {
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
            data.updateSpeed = getIntValue(value);
         }
         else if (field == "move_speed_multiplier") {
            data.moveSpeedMultiplier = getFloatValue(value);
         }
         else if (field == "natural_light") {
            data.naturalLight = getBoolValue(value);
         }
         else if (field == "glow") {
            data.glow = getBoolValue(value);
         }
         else if (field == "damage_player") {
            data.damagePlayer = getBoolValue(value);
         }
         else if (field == "damage_min") {
            data.damageMin = getIntValue(value);
         }
         else if (field == "damage_max") {
            data.damageMax = getIntValue(value);
         }
         else if (field == "conversion") {
            std::vector<Line> dictionary = getDictionaryValue(value, ',', '=');
            for (auto &[field, value]: dictionary) {
               if (!Blocks.isNameValid(value)) {
                  log(WARNING, "loadLiquidData: Block '%s' does not exist.\n", value.c_str());
                  continue;
               }

               if (!Liquids.isNameValid(field)) {
                  log(WARNING, "loadLiquidData: Liquid '%s' does not exist.\n", field.c_str());
                  continue;
               }
               data.conversionTable[Liquids.getID(field)] = Blocks.getID(value);
            }
         }
         else {
            log(WARNING, "loadLiquidData: Invalid field '%s'.\n", field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Liquids.set(header.name, data);
   }
}

void loadFurnitureData(std::vector<Header> &headers) {
   for (Header &header: headers) {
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
            const FurnitureType *type = getFurnitureTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadFurnitureData: Invalid type '%s'.\n", value.c_str());
               continue;
            }
            data.type = *type;
         }
         else if (field == "texture_size") {
            data.textureSize = getIntValue(value);
         }
         else if (field == "tree_size_min") {
            data.treeSizeMin = getIntValue(value);
         }
         else if (field == "tree_size_max") {
            data.treeSizeMax = getIntValue(value);
         }
         else if (field == "tree_root_chance") {
            data.treeRootChance = getIntValue(value);
         }
         else if (field == "tree_branch_chance") {
            data.treeBranchChance = getIntValue(value);
         }
         else if (field == "tree_is_cactus") {
            data.treeIsCactus = getBoolValue(value);
         }
         else if (field == "tree_cactus_flower_chance") {
            data.treeCactusFlowerChance = getIntValue(value);
         }
         else if (field == "sapling_grows_into") {
            if (!Furnit.isNameValid(value)) {
               log(WARNING, "loadFurnitureData: No such furniture type '%s'.\n", value.c_str());
               continue;
            }
            data.saplingGrowsInto = Furnit.getID(value);
         }
         else if (field == "sapling_grow_speed_min") {
            data.saplingGrowSpeedMin = getFloatValue(value);
         }
         else if (field == "sapling_grow_speed_max") {
            data.saplingGrowSpeedMax = getFloatValue(value);
         }
         else if (field == "size") {
            data.furnitureSize = getV2Value(value);
         }
         else if (field == "face_player") {
            data.shouldFacePlayer = getBoolValue(value);
         }
         else if (field == "sapling_soil") {
            std::vector<std::string> array = clean(split(value, ','));
            for (std::string &soil: array) {
               if (!Blocks.isNameValid(soil)) {
                  log(WARNING, "loadFurnitureData: Block '%s' does not exist.\n", soil.c_str());
                  continue;
               }
               saplingSoils.push_back(Blocks.getID(soil));
            }
         }
         else if (field == "tree_soil") {
            std::vector<std::string> array = clean(split(value, ','));
            for (std::string &soil: array) {
               if (!Blocks.isNameValid(soil)) {
                  log(WARNING, "loadFurnitureData: Block '%s' does not exist.\n", soil.c_str());
                  continue;
               }
               treeSoils.push_back(Blocks.getID(soil));
            }
         }
         else if (field == "drop_table") {
            if (!DropTables.isNameValid(value)) {
               log(WARNING, "loadFurnitureData: Drop table '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.dropTable = DropTables.getID(value);
         }
         else if (field == "break_speed") {
            data.breakSpeed = getFloatValue(value);
         }
         else if (field == "tool_power") {
            data.toolPower = getIntValue(value);
         }
         else if (field == "tool_power_required") {
            data.toolPowerRequired = getBoolValue(value);
         }
         else if (field == "tool_type") {
            const ToolType *type = getToolTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadFurnitureData: Tool type '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.toolType = *type;
         }
         else {
            log(WARNING, "loadFurnitureData: Invalid field '%s'.\n", field.c_str());
         }
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      setFurniture(header.name, data, saplingSoils, treeSoils);
   }
}

void loadItemData(std::vector<Header> &headers) {
   for (Header &header: headers) {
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
         else if (field == "block") {
            if (!Blocks.isNameValid(value)) {
               log(WARNING, "loadItemData: Block '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.block = Blocks.getID(value);
         }
         else if (field == "wall") {
            if (!Blocks.isNameValid(value)) {
               log(WARNING, "loadItemData: Wall '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.wall = Blocks.getID(value);
         }
         else if (field == "furniture") {
            if (!Furnit.isNameValid(value)) {
               log(WARNING, "loadItemData: Furniture '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.furniture = Furnit.getID(value);
         }
         else if (field == "liquid") {
            if (!Liquids.isNameValid(value)) {
               log(WARNING, "loadItemData: Liquid '%s' does not exist.\n", value.c_str());
               continue;
            }
            data.liquid = Liquids.getID(value);
         }
         else if (field == "stack_size") {
            data.stackSize = getIntValue(value);
         }
         else if (field == "action") {
            const ItemActionType *type = getItemActionTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadItemData: Invalid action '%s'.\n", value.c_str());
               continue;
            }
            data.action = *type;
         }
         else if (field == "tool_type") {
            const ToolType *type = getToolTypeFromString(value);
            if (type == nullptr) {
               log(WARNING, "loadItemData: Invalid tool type '%s'.\n", value.c_str());
               continue;
            }
            data.toolType = *type;
            data.action = ItemActionType::tool;
         }
         else if (field == "tool_power") {
            data.toolPower = getIntValue(value);
         }
         else if (field == "tool_break_multiplier") {
            data.toolBreakMultiplier = getFloatValue(value);
         }
         else if (field == "action_size_multiplier") {
            data.actionSizeMultiplier = getFloatValue(value);
         }
         else {
            log(WARNING, "loadItemData: Invalid field '%s'.\n", field.c_str());
         }
      }

      if (data.action != ItemActionType::tool && data.toolType != ToolType::none) {
         log(WARNING, "loadItemData: Cannot change the action of a tool (%s).\n", header.name.c_str());
         continue;
      }

      if (!noTexture && data.texture.id == 0) {
         data.texture = getTexture(header.name);
      }
      Items.set(header.name, data);
   }
}

void loadDropTableData(std::vector<Header> &headers) {
   for (Header &header: headers) {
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
            log(WARNING, "loadDropTableData: Invalid field '%s'.\n", field.c_str());
         }
      }
      DropTables.set(header.name, data);
   }
}

void loadRecipeData(std::vector<Header> &headers) {
   for (Header &header: headers) {
      RecipeData data;

      for (auto &[field, value]: header.lines) {
         if (field == "output") {
            if (!Items.isNameValid(value)) {
               log(WARNING, "loadRecipeData: Invalid item name '%s' (output).\n", value.c_str());
               continue;
            }
            data.result = Items.getID(value);
         }
         else if (field == "count") {
            data.count = getIntValue(value);
         }
         else if (field == "input") {
            std::vector<std::string> values = clean(split(value, ','));
            data.inputs.reserve(data.inputs.size() + values.size());

            for (const std::string &value: values) {
               std::vector<std::string> input = clean(split(value, ';'));
               if (input.empty() || input.size() > 2) {
                  log(WARNING, "loadRecipeData: Invalid input, expected item name and count, got %zu element object instead.\n", input.size());
                  continue;
               }

               if (!Items.isNameValid(input[0])) {
                  log(WARNING, "loadRecipeData: Invalid input, expected first element to be an item name.\n");
                  continue;
               }
               RecipeInput recipeInput;
               recipeInput.item = Items.getID(input[0]);
               recipeInput.count = (input.size() == 1 ? 1 : getIntValue(input[1]));
               data.inputs.push_back(recipeInput);
            }
         }
         else {
            log(WARNING, "loadRecipeData: Invalid field '%s'.\n", field.c_str());
         }
      }
      Recipes.set(header.name, data);
   }
}

void initParticles() {
   pushParticleCluster("dust", ParticleConfig{&getTexture("dust"), {V2(), V2(-1.3f), V2(), V2(0.5f), 0.99f, 0.0f, -720.0f, 0.0f, 0.5f}, {V2(), V2(1.3f), V2(), V2(0.9f), 1.01f, 360.0f, 720.0f, 0.0f, 1.3f}, 8});
}

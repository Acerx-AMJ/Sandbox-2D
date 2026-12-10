#include "objs/recipes.hpp"
#include <unordered_map>

// locals

static size_t recipeCount = 1; // 0 - nil
static std::vector<std::string> recipeNames {""};
static std::vector<RecipeData> recipeData {{}};
static std::unordered_map<std::string, recipeid_t> recipeIds;

// recipe data

bool isRecipeNameValid(const std::string &name) {
   return recipeIds.find(name) != recipeIds.end();
}

bool isRecipeIdValid(recipeid_t id) {
   return id >= 0 && id < recipeCount;
}

RecipeData &getRecipeData(recipeid_t id) {
   return recipeData[id];
}

recipeid_t getRecipeIdFromName(const std::string &name) {
   return recipeIds.at(name);
}

std::string getRecipeNameFromId(recipeid_t id) {
   return recipeNames[id];
}

size_t getRecipeCount() {
   return recipeCount;
}

void reserveRecipeContainers(size_t estimate) {
   recipeNames.reserve(estimate + 1);
   recipeData.reserve(estimate + 1);
   recipeIds.reserve(estimate + 1);
}

void pushRecipe(const std::string &name) {
   recipeData.push_back({});
   recipeNames.push_back(name);
   recipeIds[name] = recipeCount;
   recipeCount += 1;
}

void setRecipe(const std::string &name, RecipeData data) {
   recipeid_t id = recipeIds.at(name);
   recipeData[id] = data;
}

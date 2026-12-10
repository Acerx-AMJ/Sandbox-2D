#pragma once
#include "config.hpp"
#include <string>
#include <vector>

// recipe data

struct RecipeInput {
   itemid_t item = 0;
   int count = 1;
};

struct RecipeData {
   std::vector<RecipeInput> inputs;
   itemid_t result = 0;
   int count = 1;
};

bool isRecipeNameValid(const std::string &name);
bool isRecipeIdValid(recipeid_t id);
RecipeData &getRecipeData(recipeid_t id);
recipeid_t getRecipeIdFromName(const std::string &name);
std::string getRecipeNameFromId(recipeid_t id);
size_t getRecipeCount();

void reserveRecipeContainers(size_t estimate);
void pushRecipe(const std::string &name);
void setRecipe(const std::string &name, RecipeData data);

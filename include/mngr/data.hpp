#pragma once
#include "SRU/file.hpp"

void loadData();
void loadBlockData(std::vector<Header> &headers);
void loadLiquidData(std::vector<Header> &headers);
void loadFurnitureData(std::vector<Header> &headers);
void loadItemData(std::vector<Header> &headers);
void loadDropTableData(std::vector<Header> &headers);
void loadRecipeData(std::vector<Header> &headers);

void initParticles();

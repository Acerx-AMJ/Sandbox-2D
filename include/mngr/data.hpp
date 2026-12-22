#pragma once
#include "SRU/file.hpp"

enum LogLevel: unsigned char {
   INFO, WARNING, ERROR
};

void log(LogLevel level, const char *msg, ...)
#if defined(__GNUC__) || defined(__clang__)
__attribute__((format(printf, 2, 3)));
#endif

void loadData();
void loadBlockData(const std::vector<Header> &headers);
void loadLiquidData(const std::vector<Header> &headers);
void loadFurnitureData(const std::vector<Header> &headers);
void loadItemData(const std::vector<Header> &headers);
void loadDropTableData(const std::vector<Header> &headers);
void loadRecipeData(const std::vector<Header> &headers);

void initParticles();

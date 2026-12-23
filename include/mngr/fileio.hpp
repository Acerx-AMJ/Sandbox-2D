#pragma once
#include <string>

void saveWorldData(const std::string &name, const struct Vector2 &playerSpawnPosition, const struct Vector2 &position, bool creative, int breath, int hearts, int maxHearts, float zoom, const struct Map &map, const struct GameState *state);
void loadWorldData(const std::string &name, struct GameState &state);
bool deleteWorld(const std::string &name);

int getFileVersion(const std::string &name);
int getLatestFileVersion();

#pragma once
#include "game/state.hpp"
#include "objs/parallax.hpp"
#include "ui/bar.hpp"
#include "ui/button.hpp"
#include "ui/checkbox.hpp"
#include "ui/input.hpp"
#include <mutex>
#include <vector>

// Constants

constexpr inline int BUTTONS_IN_WORLD_FRAME = 7;

// Menu state

struct MenuState: public State {
   MenuState();
   ~MenuState() = default;

   // Phase

   enum class Phase: unsigned char {
      title, levelSelection, levelCreation, levelRenaming, generatingLevel
   };

   // Update

   void update() override;
   void alwaysUpdate() override;
   void updateResponsiveness() override;

   void updateTitle();
   void updateLevelSelection();
   void updateLevelCreation();
   void updateLevelRenaming();
   void updateGeneratingLevel();

   // Render

   void render() override;
   void renderTitle();
   void renderLevelSelection();
   void renderLevelCreation();
   void renderLevelRenaming();
   void renderGeneratingLevel();

   // Change states

   State* change() override;

   // World selection functions

   void loadWorldButtons();
   void sortWorldButtonsByFavorites();
   void resetSelection();

   std::string generateRandomWorldName() const;
   bool isWorldFavorite(const std::string &name) const;

   // Helper functions

   bool isKeyRepeating(int key, float &repeatTimer, float &delayTimer);
   size_t getSelectedButtonIndex() const;

   // Members

   Button playButton, optionsButton, quitButton, backButton, renameButton, deleteButton,
          favoriteButton, playWorldButton, newButton, backButtonCreation, createButtonCreation,
          backButtonRenaming, renameButtonRenaming, *selectedButton = nullptr; 

   CheckBox shouldWorldBeFlat;
   Input worldName, worldSearchBar, renameInput;
   Bar generationProgressBar;

   std::vector<std::string> favoriteWorlds, allWorlds;
   std::vector<Button> worldButtons;
   Rectangle worldFrame, worldFrameButtonRects[BUTTONS_IN_WORLD_FRAME];
   Background background;

   std::string selectedWorld, generationSplash, generationInfoText, generationInfoTextShown;
   Phase phase = Phase::title;

   std::mutex generationInfoTextMutex;
   struct MapGenerator *generator;
   bool generatedWorld = true;

   bool anySelected = false;
   bool deleteClicked = false;
   bool megaDeleteClicked = false;
   bool invalidVersionClicked = false;
   bool wasFavoriteBeforeRenaming = false;
   bool playing = false;

   int scrollIndex = 0;
   float upKeyTimer = 0.0f;
   float downKeyTimer = 0.0f;
   float upKeyDelayTimer = 0.0f;
   float downKeyDelayTimer = 0.0f;
   float generationProgress = 0.0f;

   // Assets

   Font font;
   Texture longButtonTexture, longSelectedButtonTexture, buttonTexture, searchBarTexture,
           barTexture, titleTexture, starTexture, scrollframeTexture, scrollbarTexture;
};

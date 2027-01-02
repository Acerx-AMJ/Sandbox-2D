#pragma once
#include <raylib.h>

struct AssetData {
   // Loaded by LoadingState::LoadingState
   Font font;
   Texture loadingIcon;

   // Loaded by LoadingState::update
   Texture barTexture, buttonTexture, checkboxChecked, checkboxUnchecked, frameTexture,
      frameSelectedTexture, frameFavoriteTexture, frameSelectedFavoriteTexture,
      frameTrashTexture, craftingMenuIcon, creativeModeIcon, popupFrameTexture,
      longButtonTexture, longSelectedButtonTexture, searchBarTexture, titleTexture,
      starIcon, scrollFrameTexture, scrollBarTexture, keybindTexture;
   Texture playerTexture, vignetteTexture, breakingTexture, bubbleTexture, heartTexture,
      sunTexture, moonTexture, starsTexture, skyTexture;

   Shader clipShader, waterShader, waterPreviewShader, grayscaleShader;
   int clipShaderProgressLocation = 0, waterShaderTimeLocation = 0,
      waterPreviewShaderTimeLocation = 0;
};

extern AssetData Assets;

void cacheAssets();
void initParticles();

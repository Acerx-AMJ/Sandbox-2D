#include "mngr/assets.hpp"
#include <SRU/assets.hpp>
#include <SRU/particles.hpp>
#include <SRU/util.hpp>

AssetData Assets;

void cacheAssets() {
   Assets.barTexture = getTexture("bar");
   Assets.buttonTexture = getTexture("button");
   Assets.checkboxChecked = getTexture("checkbox_checked");
   Assets.checkboxUnchecked = getTexture("checkbox_unchecked");
   Assets.frameTexture = getTexture("small_frame");
   Assets.frameSelectedTexture = getTexture("small_frame_selected");
   Assets.frameFavoriteTexture = getTexture("small_frame_favorite");
   Assets.frameSelectedFavoriteTexture = getTexture("small_frame_favorite_selected");
   Assets.frameTrashTexture = getTexture("small_frame_trash");
   Assets.craftingMenuIcon = getTexture("craftingmenu_icon");
   Assets.creativeModeIcon = getTexture("creativemode_icon");
   Assets.popupFrameTexture = getTexture("popup_frame");
   Assets.longButtonTexture = getTexture("button_long");
   Assets.longSelectedButtonTexture = getTexture("button_long_selected");
   Assets.searchBarTexture = getTexture("search_bar");
   Assets.titleTexture = getTexture("title");
   Assets.starIcon = getTexture("star");
   Assets.scrollFrameTexture = getTexture("scrollframe");
   Assets.scrollBarTexture = getTexture("scrollbar");
   Assets.keybindTexture = getTexture("keybind");

   Assets.playerTexture = getTexture("player");
   Assets.vignetteTexture = getTexture("vignette");
   Assets.breakingTexture = getTexture("break_animation");
   Assets.bubbleTexture = getTexture("bubble_icon");
   Assets.heartTexture = getTexture("heart_icon");
   Assets.sunTexture = getTexture("sun");
   Assets.moonTexture = getTexture("moon");
   Assets.starsTexture = getTexture("stars");
   Assets.skyTexture = getTexture("sky");

   Assets.clipShader = getShader("clip");
   Assets.waterShader = getShader("water");
   Assets.waterPreviewShader = getShader("water_preview");
   Assets.grayscaleShader = getShader("grayscale");

   Assets.clipShaderProgressLocation = GetShaderLocation(Assets.clipShader, "progress");
   Assets.waterShaderTimeLocation = GetShaderLocation(Assets.waterShader, "time");
   Assets.waterPreviewShaderTimeLocation = GetShaderLocation(Assets.waterPreviewShader, "time");
}

// Particles

void initParticles() {
   pushParticleCluster("dust", ParticleConfig{&getTexture("dust"), {V2(), V2(-1.3f), V2(), V2(0.5f), 0.99f, 0.0f, -720.0f, 0.0f, 0.5f}, {V2(), V2(1.3f), V2(), V2(0.9f), 1.01f, 360.0f, 720.0f, 0.0f, 1.3f}, 8});
}

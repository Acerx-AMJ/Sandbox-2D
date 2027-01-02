#include "game/loadingState.hpp"
#include "SRU/util.hpp"
#include "game/menuState.hpp"
#include "mngr/assets.hpp"
#include "mngr/data.hpp"
#include "ui/popup.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/file.hpp"
#include "SRU/text.hpp"
#include "SRU/render.hpp"

// Constants

constexpr static float SPLASH_FONT_SIZE = 40.0f;
constexpr static float SPLASH_PADDING = 0.1f; // In ratio [0; 1]
constexpr static float LOADING_TEXT_FONT_SIZE = 80.0f;
constexpr static float LOADING_ROTATION_SPEED = 360.0f; // Degrees/second
constexpr static float FINAL_LOAD_DELAY = 1.0f; // Delay after finishing loading

// Loading state

LoadingState::LoadingState() {
   Assets.font = loadFont("chewy", "assets/chewy.ttf");
   Assets.loadingIcon = loadTexture("loading", "assets/sprites/loading.png");
   splashText = getRandomLineFromFile("assets/config/splash.txt");
   wrapInPlace(splashText, Assets.font, mapRatioToX(1.0f - SPLASH_PADDING), getFontSizeScaled(SPLASH_FONT_SIZE));
}

void LoadingState::update() {
   iconRotation += dt * LOADING_ROTATION_SPEED;

   // Sometimes brute-forcing is better than over-engineering an automatic way to do everything
   if (loadPhase == Phase::shaders) {
      log(INFO, "Loading Shaders...\n");
      loadShaders("assets/shaders/");

      loadingText = "Loading Textures... ";
      loadPhase = Phase::textures;
   }
   else if (loadPhase == Phase::textures) {
      log(INFO, "Loading Textures...\n");
      loadTextures("assets/sprites/");
      cacheAssets();

      initPopups();
      initParticles();
      Image icon = LoadImageFromTexture(getTexture("icon"));
      ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
      SetWindowIcon(icon);
      UnloadImage(icon);

      loadingText = "Loading Sounds... ";
      loadPhase = Phase::sounds;
   } else if (loadPhase == Phase::sounds) {
      log(INFO, "Loading Sounds...\n");
      loadSounds("assets/sounds/");

      loadingText = "Loading Music... ";
      loadPhase = Phase::music;
   } else if (loadPhase == Phase::music) {
      loadingText = "Loading Game Data... ";
      loadPhase = Phase::data;
   } else if (loadPhase == Phase::data) {
      log(INFO, "Loading Game Data...\n");
      loadData();
      playSound("success");

      log(INFO, "Loading Done!\n");
      loadingText = "Loading Done!";
      loadPhase = Phase::count;
   } else if (loadPhase == Phase::count) {
      finalWaitTimer += realDt;
      fadingOut = (finalWaitTimer >= FINAL_LOAD_DELAY);
   }
}

void LoadingState::render() {
   std::string finalLoadingText = loadingText;
   if (loadPhase != Phase::count) {
      finalLoadingText = TextFormat("%s%d/%d", loadingText.c_str(), (int)loadPhase, (int)Phase::count);
   }
   drawTextResponsive(Assets.font, V2(0.5, 0.33f), finalLoadingText.c_str(), LOADING_TEXT_FONT_SIZE);
   drawTextResponsive(Assets.font, V2(0.5f, 0.6f), splashText.c_str(), SPLASH_FONT_SIZE);
   drawTextureResponsive(Assets.loadingIcon, V2(0.5f, 0.5f), V2(0.065), CENTER, WHITE, FULL_SOURCE, WINDOW_AREA, CUBIC_RATIO, iconRotation);
}

State* LoadingState::change() {
   return new MenuState();
}

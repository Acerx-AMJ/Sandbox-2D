#include "ui/button.hpp"
#include "ui/popup.hpp"
#include "SRU/audio.hpp"
#include "SRU/assets.hpp"
#include "SRU/input.hpp"
#include "SRU/render.hpp"
#include "SRU/text.hpp"
#include "SRU/util.hpp"
#include <vector>

// Constants

constexpr static Vector2 POPUP_SIZE = V2(0.463f, 0.347f);
constexpr static Vector2 HEADER_POSITION = V2(0.5f, 0.12f);
constexpr static Vector2 BODY_POSITION = V2(0.5f, 0.21f);
constexpr static Vector2 DENIAL_POSITION = V2(0.275f, 0.85f);
constexpr static Vector2 CONFIRMATION_POSITION = V2(0.725f, 0.85f);
constexpr static Vector2 OKAY_POSITION = V2(0.5f, 0.85f);

constexpr static float FADE_TIME = 0.6f;
constexpr static float HEADER_FONT_SIZE = 50.0f;
constexpr static float BODY_FONT_SIZE = 25.0f;

// Globals

static std::vector<Popup> popups;
static bool wasLastPopupConfirmed = false;
static float fadeTimer = 0.0f;
static float alpha = 0.0f;
static bool fadedIn = false, fadedOut = true;

static Rectangle rect;
static Button confirmationButton;
static Button denialButton;
static Button okayButton;
static Font font;
static Texture popupFrameTexture;

// Helper functions

void fadeOut(float dt) {
   if (fadedOut) {
      return;
   }
   fadedIn = false;
   fadeTimer += dt;
   alpha = (1.0f - fadeTimer / FADE_TIME) / 2.0f;

   if (fadeTimer >= FADE_TIME) {
      alpha = fadeTimer = 0.0f;
      fadedOut = true;
   }
}

void fadeIn(float dt) {
   if (fadedIn) {
      return;
   }
   fadedOut = false;
   fadeTimer += dt;
   alpha = (fadeTimer / FADE_TIME) / 2.0f;

   if (fadeTimer >= FADE_TIME) {
      alpha = 0.5f;
      fadeTimer = 0.0f;
      fadedIn = true;
   }
}

// Init functions

void initPopups() {
   Texture texture = getTexture("button");
   font = getFont("andy");
   popupFrameTexture = getTexture("popup_frame");

   confirmationButton.init(font, texture, CENTER, "YES");
   denialButton.init(font, texture, CENTER, "NO");
   okayButton.init(font, texture, CENTER, "OKAY");
   updatePopupResponsiveness();
}

// Popup functions

void insertPopup(const std::string &header, const std::string &body, PopupType type) {
   std::string wrappedBody = wrap(body, getFont("andy"), rect.width - mapRatioToWidth(0.05f, rect, CUBIC_RATIO), getFontSizeScaled(BODY_FONT_SIZE));
   popups.emplace_back(header, wrappedBody, type);

   if (type == PopupType::error) {
      playSound("failure");
   } else {
      playSound("notice");
   }
}

bool isPopupConfirmed() {
   bool confirmed = wasLastPopupConfirmed;
   if (confirmed) {
      wasLastPopupConfirmed = false;
   }
   return confirmed;
}

bool anyPopups() {
   return !popups.empty();
}

// Update

void updatePopupResponsiveness() {
   rect = mapRatioToArea(R4(CENTER, POPUP_SIZE), CENTER, WINDOW_AREA, CUBIC_RATIO);

   Vector2 size = mapRatioToArea(BUTTON_SIZE, WINDOW_AREA, CUBIC_RATIO);
   denialButton.rect = R4(mapRatioToArea(DENIAL_POSITION, rect), size);
   confirmationButton.rect = R4(mapRatioToArea(CONFIRMATION_POSITION, rect), size);
   okayButton.rect = R4(mapRatioToArea(OKAY_POSITION, rect), size);
}

void updatePopups(float dt) {
   if (popups.empty()) {
      fadeOut(dt);
      return;
   }
   fadeIn(dt);

   const Popup &popup = popups.back();
   if (popup.type == PopupType::confirmation) {
      confirmationButton.update(dt);
      denialButton.update(dt);
   
      if (confirmationButton.clicked || handleKeyPressWithSound(KEY_ENTER, "click")) {
         wasLastPopupConfirmed = true;
         popups.pop_back();
      }

      if (denialButton.clicked || handleKeyPressWithSound(KEY_ESCAPE, "click")) {
         wasLastPopupConfirmed = false;
         popups.pop_back();
      }
   } else {
      okayButton.update(dt);

      if (okayButton.clicked || handleKeyPressWithSound(KEY_ENTER, "click") || handleKeyPressWithSound(KEY_ESCAPE, "click")) {
         popups.pop_back();
      }
   }
}

// Render function

void renderPopups() {
   drawRect(getWindowArea(), TOP_LEFT, Fade(BLACK, alpha));
   if (popups.empty()) {
      return;
   }

   const Popup &popup = popups.back();
   drawTexture(popupFrameTexture, rect, TOP_LEFT);
   drawTextResponsive(font, HEADER_POSITION, popup.header.c_str(), HEADER_FONT_SIZE, CENTER, WHITE, rect);
   drawTextResponsive(font, BODY_POSITION, popup.body.c_str(), BODY_FONT_SIZE, TOP_CENTER, WHITE, rect);

   if (popup.type == PopupType::confirmation) {
      confirmationButton.render();
      denialButton.render();
   } else {
      okayButton.render();
   }
}

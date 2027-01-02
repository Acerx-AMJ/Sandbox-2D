#include "ui/bar.hpp"
#include "mngr/assets.hpp"
#include "SRU/render.hpp"
#include <raymath.h>

void Bar::init(Vector2 origin, Color foregroundTint, Color backgroundTint) {
   this->origin = origin;
   this->foregroundTint = foregroundTint;
   this->backgroundTint = backgroundTint;
}

void Bar::update(float alpha) {
   progressInterpolation = Lerp(progressInterpolation, progress, alpha * 10.0f);
}

void Bar::render() {
   drawTexture(Assets.barTexture, rect, origin, backgroundTint);
   SetShaderValue(Assets.clipShader, Assets.clipShaderProgressLocation, &progressInterpolation, SHADER_UNIFORM_FLOAT);
   BeginShaderMode(Assets.clipShader);
      drawTexture(Assets.barTexture, rect, origin, foregroundTint);
   EndShaderMode();
}

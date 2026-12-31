#include "DividerInputManager.h"
#include "GymCamera.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<olivera::TextScreen> DividerInputManager::pageScreen;

void DividerInputManager::onInitialise(std::shared_ptr<olivera::TextScreen> _textScreen)
{
  core = getCore();
  textScreen = _textScreen;
  pageScreen = _textScreen;
  direction = 0.0f;
  isDrifting = false;
  driftTime = 0.0f;
}

void DividerInputManager::drift(float _deltaTime)
{
  //Back and forth between 0.35 and 0.75, from where it is now
  float divider = textScreen.lock()->getDivider();
  if (isDrifting == false)
  {
    isDrifting = true;
    driftTime = std::asin(glm::clamp((divider - 0.55f) / 0.20f, -1.0f, 1.0f));
  }
  driftTime += _deltaTime * 0.14f;
  float wanted = 0.55f + 0.20f * std::sin(driftTime);
  textScreen.lock()->setDivider(divider + glm::clamp(wanted - divider, -0.06f * _deltaTime, 0.06f * _deltaTime));
}

void DividerInputManager::onTick()
{
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);

  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_Q)
    {
      direction = -1.0f;
    }
    if (key == SDL_SCANCODE_E)
    {
      direction = 1.0f;
    }
  }
  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_Q || key == SDL_SCANCODE_E)
    {
      direction = 0.0f;
    }
  }

  if (GymCamera::isWatched == true)
  {
    direction = 0.0f;
    if (GymCamera::isCalm == false)
    {
      drift(deltaTime);
    }
    return;
  }
  isDrifting = false;

  textScreen.lock()->setDivider(textScreen.lock()->getDivider() + direction * 0.6f * deltaTime);
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE float getDivider()
{
  if (DividerInputManager::pageScreen.expired())
  {
    return 1.0f;
  }
  return DividerInputManager::pageScreen.lock()->getDivider();
}

extern "C" EMSCRIPTEN_KEEPALIVE void setDivider(float _divider)
{
  if (!DividerInputManager::pageScreen.expired())
  {
    DividerInputManager::pageScreen.lock()->setDivider(_divider);
  }
}
#endif

#include "DividerInputManager.h"

#include <algorithm>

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
}

void DividerInputManager::onTick()
{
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

  textScreen.lock()->setDivider(textScreen.lock()->getDivider() + direction * 0.6f * std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f));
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

#include "ChipsCamera.h"

#include <algorithm>
#include <cmath>

void ChipsCamera::onInitialise()
{
  core = getCore();
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);
  current = glm::vec2(0.0f);
  target = glm::vec2(0.0f);
  isCalm = false;
}

void ChipsCamera::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);

#ifdef __EMSCRIPTEN__
  //The page tells what fingers, the wheel and keys do, so that they still scroll it and leave it
  SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);
  SDL_EventState(SDL_FINGERDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERUP, SDL_IGNORE);
  SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  SDL_EventState(SDL_KEYDOWN, SDL_IGNORE);
  SDL_EventState(SDL_KEYUP, SDL_IGNORE);
#endif
}

void ChipsCamera::onTick()
{
  core.lock()->fillWindow();
  float aspect = (float)core.lock()->getScreenWidth() / std::max(core.lock()->getScreenHeight(), 1);
  view.setShape(aspect < 1.1f, aspect);

  float share = 1.0f - std::exp(-11.0f * std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f));
  if (isCalm == true)
  {
    share = 1.0f;
  }
  current += (target - current) * share;
  if (glm::length(target - current) < 0.0005f)
  {
    current = target;
  }

  view.setTurn(current);
  cameraContext->setProjection(view.getProjection());
  cameraContext->setView(view.getView());
}

ChipsView ChipsCamera::getView()
{
  return view;
}

std::shared_ptr<olivera::CurrentCamera> ChipsCamera::getCurrentContext()
{
  return cameraContext;
}

void ChipsCamera::turn(glm::vec2 _amount)
{
  target = glm::clamp(target + _amount, glm::vec2(-1.1f, -0.22f), glm::vec2(1.1f, 0.55f));
}

void ChipsCamera::turnBack()
{
  target = glm::vec2(0.0f);
}

void ChipsCamera::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

bool ChipsCamera::getIsStill()
{
  return current == target;
}

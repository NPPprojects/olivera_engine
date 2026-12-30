#include "DuneWind.h"
#include "DuneCamera.h"

#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneWind> DuneWind::pageWind;

void DuneWind::onInitialise(std::shared_ptr<DuneCamera> _camera)
{
  core = getCore();
  pageWind = getEntity()->getComponent<DuneWind>();
  camera = _camera;
  pointer = glm::vec2(0.0f, -4.0f);
  push = glm::vec2(0.0f);
  burstForce = 0.0f;
  keyDirection = 0.0f;
  pageDirection = 0.0f;
  extra = 0.0f;
  strength = 1.0f;
}

void DuneWind::onTick()
{
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_A)
    {
      keyDirection = -1.0f;
    }
    if (key == SDL_SCANCODE_RIGHT || key == SDL_SCANCODE_D)
    {
      keyDirection = 1.0f;
    }
  }
  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_LEFT || key == SDL_SCANCODE_A || key == SDL_SCANCODE_RIGHT || key == SDL_SCANCODE_D)
    {
      keyDirection = 0.0f;
    }
  }

  float step = camera.lock()->getStep();
  float time = camera.lock()->getTime();
  float direction = glm::clamp(keyDirection + pageDirection, -1.0f, 1.0f);
  extra += (direction * 4.2f - extra) * (1.0f - std::exp(-2.4f * step));
  strength = 1.0f + 0.35f * std::sin(time * 0.31f) + 0.2f * std::sin(time * 0.83f + 1.0f) + extra;
  push *= std::exp(-3.2f * step);
  burstForce *= std::exp(-5.0f * step);
}

void DuneWind::blow(glm::vec2 _position, glm::vec2 _push)
{
  pointer = _position;
  push = glm::mix(push, glm::clamp(_push, glm::vec2(-6.0f), glm::vec2(6.0f)), 0.35f);
}

void DuneWind::burst(glm::vec2 _position)
{
  pointer = _position;
  burstForce = 1.0f;
}

void DuneWind::setKey(float _direction)
{
  pageDirection = _direction;
}

glm::vec3 DuneWind::getWind()
{
  return glm::vec3(strength, 0.0f, strength * 0.12f);
}

glm::vec2 DuneWind::getPointer()
{
  return pointer;
}

glm::vec2 DuneWind::getPush()
{
  return push;
}

float DuneWind::getBurst()
{
  return burstForce;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void duneBlow(float _x, float _y, float _pushX, float _pushY)
{
  if (!DuneWind::pageWind.expired())
  {
    DuneWind::pageWind.lock()->blow(glm::vec2(_x, _y), glm::vec2(_pushX, _pushY));
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void duneBurst(float _x, float _y)
{
  if (!DuneWind::pageWind.expired())
  {
    DuneWind::pageWind.lock()->burst(glm::vec2(_x, _y));
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void duneKey(float _direction)
{
  if (!DuneWind::pageWind.expired())
  {
    DuneWind::pageWind.lock()->setKey(_direction);
  }
}
#endif

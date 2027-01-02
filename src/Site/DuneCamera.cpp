#include "DuneCamera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneCamera> DuneCamera::pageCamera;

void DuneCamera::onInitialise()
{
  core = getCore();
  pageCamera = getEntity()->getComponent<DuneCamera>();
  transform = getEntity()->getComponent<olivera::Transform>();
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);
  core.lock()->getCameraList()->setCurrentCamera(0);
  current = getWideView(0);
  isPlaying = true;
  view = 0.0f;
  targetView = 0.0f;
  time = 0.0f;
  step = 0.0f;
}

void DuneCamera::onStart()
{
  //The mouse stays free and the page scrolls, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
  SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);
  SDL_EventState(SDL_FINGERDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  SDL_EventState(SDL_FINGERUP, SDL_IGNORE);
}

DuneCamera::View DuneCamera::getWideView(int _number)
{
  View wide;
  wide.position = glm::vec3(0.0f, 1.45f, 8.6f);
  wide.target = glm::vec3(0.0f, 1.72f, 0.0f);
  wide.angle = 34.0f;
  wide.shapePosition = glm::vec3(0.0f, 2.62f, 0.2f);
  wide.shapeScale = 0.26f;
  wide.shapeRoll = 0.0f;
  wide.shapeYaw = 0.0f;
  wide.spread = 1.0f;
  wide.flameScale = 1.0f;
  wide.fade = 0.55f;

  if (_number == 1)
  {
    //From further back with a longer lens. The arms reach towards the camera, and from nearby they would fill the picture
    wide.position = glm::vec3(0.0f, 1.75f, 15.2f);
    wide.target = glm::vec3(0.0f, 1.86f, 0.0f);
    wide.angle = 19.0f;
    wide.spread = 1.83f;
    wide.shapePosition = glm::vec3(0.0f, 1.55f, 0.6f);
    wide.shapeScale = 0.155f;
    wide.shapeYaw = 0.1f;
    wide.flameScale = 0.85f;
    wide.fade = 0.3f;
  }
  if (_number == 2)
  {
    wide.position = glm::vec3(0.0f, 0.95f, 5.2f);
    wide.target = glm::vec3(0.0f, 1.15f, 0.0f);
    wide.shapePosition = glm::vec3(0.0f, 1.75f, -0.8f);
    wide.shapeScale = 0.155f;
    wide.shapeYaw = 0.1f;
    wide.flameScale = 1.15f;
    wide.fade = 1.0f;
  }
  return wide;
}

DuneCamera::View DuneCamera::getTallView(int _number)
{
  View tall;
  tall.position = glm::vec3(0.0f, 1.8f, 10.4f);
  tall.target = glm::vec3(0.0f, 2.35f, 0.0f);
  tall.angle = 44.0f;
  tall.shapePosition = glm::vec3(0.0f, 3.95f, 0.2f);
  tall.shapeScale = 0.183f;
  tall.shapeRoll = 0.0f;
  tall.shapeYaw = 0.0f;
  tall.spread = 1.0f;
  tall.flameScale = 1.25f;
  tall.fade = 0.8f;

  if (_number == 1)
  {
    //No room for two arms side by side, so one comes from above and the other from below. The raised fingers point to the right
    tall.position = glm::vec3(0.0f, 2.1f, 17.6f);
    tall.angle = 26.6f;
    tall.spread = 1.71f;
    //High and small enough that the sand leaves some of the smith's arm
    tall.shapePosition = glm::vec3(0.0f, 3.1f, 0.5f);
    tall.shapeScale = 0.14f;
    tall.shapeYaw = 0.15f;
    tall.shapeRoll = -1.15f;
    tall.fade = 0.3f;
  }
  if (_number == 2)
  {
    tall.position = glm::vec3(0.0f, 1.1f, 6.4f);
    tall.target = glm::vec3(0.0f, 1.6f, 0.0f);
    tall.shapePosition = glm::vec3(0.0f, 2.3f, -0.8f);
    tall.shapeRoll = -1.15f;
    tall.shapeScale = 0.155f;
    tall.shapeYaw = 0.15f;
    tall.fade = 1.0f;
  }
  return tall;
}

DuneCamera::View DuneCamera::mixViews(View _from, View _to, float _amount)
{
  View mixed;
  mixed.position = glm::mix(_from.position, _to.position, _amount);
  mixed.target = glm::mix(_from.target, _to.target, _amount);
  mixed.angle = glm::mix(_from.angle, _to.angle, _amount);
  mixed.shapePosition = glm::mix(_from.shapePosition, _to.shapePosition, _amount);
  mixed.shapeScale = glm::mix(_from.shapeScale, _to.shapeScale, _amount);
  mixed.spread = glm::mix(_from.spread, _to.spread, _amount);
  mixed.shapeYaw = glm::mix(_from.shapeYaw, _to.shapeYaw, _amount);
  mixed.shapeRoll = glm::mix(_from.shapeRoll, _to.shapeRoll, _amount);
  mixed.flameScale = glm::mix(_from.flameScale, _to.flameScale, _amount);
  mixed.fade = glm::mix(_from.fade, _to.fade, _amount);
  return mixed;
}

void DuneCamera::onTick()
{
  core.lock()->fillWindow();

  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  step = 0.0f;
  if (isPlaying == true)
  {
    step = deltaTime;
    time += step;
    view += (targetView - view) * (1.0f - std::exp(-2.6f * step));
  }

  int width = std::max(core.lock()->getScreenWidth(), 1);
  int height = std::max(core.lock()->getScreenHeight(), 1);
  float aspect = (float)width / height;

  int number = glm::clamp((int)std::floor(view), 0, 1);
  float between = glm::smoothstep(0.0f, 1.0f, view - number);
  View wide = mixViews(getWideView(number), getWideView(number + 1), between);
  View tall = mixViews(getTallView(number), getTallView(number + 1), between);
  current = mixViews(tall, wide, glm::smoothstep(0.5f, 1.45f, aspect));

  //Breathe a little, so that near and far move apart
  glm::vec3 position = current.position + glm::vec3(std::sin(time * 0.11f) * 0.22f, std::sin(time * 0.17f) * 0.05f, 0.0f);
  transform.lock()->setPosition(position);
  cameraContext->setView(glm::lookAt(position, current.target, glm::vec3(0.0f, 1.0f, 0.0f)));
  cameraContext->setProjection(glm::perspective(glm::radians(current.angle), aspect, 0.2f, 200.0f));
  cameraContext->setViewport(glm::vec4(0, 0, width, height));
}

void DuneCamera::setView(float _view, bool _isNow)
{
  targetView = glm::clamp(_view, 0.0f, 2.0f);
  if (_isNow == true)
  {
    view = targetView;
  }
}

void DuneCamera::setIsPlaying(bool _isPlaying)
{
  isPlaying = _isPlaying;
}

bool DuneCamera::getIsPlaying()
{
  return isPlaying;
}

float DuneCamera::getView()
{
  return view;
}

float DuneCamera::getTime()
{
  return time;
}

float DuneCamera::getStep()
{
  return step;
}

glm::vec3 DuneCamera::getPosition()
{
  return transform.lock()->getPosition();
}

glm::vec3 DuneCamera::getShapePosition()
{
  return current.shapePosition;
}

float DuneCamera::getShapeScale()
{
  return current.shapeScale;
}

float DuneCamera::getShapeRoll()
{
  return current.shapeRoll;
}

float DuneCamera::getShapeYaw()
{
  return current.shapeYaw;
}

float DuneCamera::getSpread()
{
  return current.spread;
}

float DuneCamera::getFlameScale()
{
  return current.flameScale;
}

float DuneCamera::getFade()
{
  return current.fade;
}

std::shared_ptr<olivera::CurrentCamera> DuneCamera::getCurrentContext()
{
  return cameraContext;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void duneLook(float _view, int _isNow)
{
  if (!DuneCamera::pageCamera.expired())
  {
    DuneCamera::pageCamera.lock()->setView(_view, _isNow != 0);
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void dunePlay(int _isPlaying)
{
  if (!DuneCamera::pageCamera.expired())
  {
    DuneCamera::pageCamera.lock()->setIsPlaying(_isPlaying != 0);
  }
}
#endif

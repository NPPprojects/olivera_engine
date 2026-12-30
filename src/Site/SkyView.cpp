#include "SkyView.h"
#include "SkyNoise.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<SkyView> SkyView::pageView;

void SkyView::onInitialise()
{
  core = getCore();
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);

  paper = glm::vec3(231, 230, 222) / 255.0f;
  ink = glm::vec3(19, 18, 15) / 255.0f;
  yaw = glm::radians(292.0f);
  pitch = glm::radians(13.0f);
  speed = glm::vec2(0.0f);
  isHeld = false;
  lastPosition = glm::vec2(0.0f);
  lastTime = 0.0f;
  turns = 0;
  seed = SDL_GetPerformanceCounter();
  closed = 0.0f;
  isLocked = false;
  light = 4.0f;
  lightTarget = 4.0f;
  clock = 0.0f;
  movedTime = 0.0f;
  isMoved = false;
  isTouched = false;
  isCalm = false;
  isAsleep = false;
  stillFrames = 0;

  placeCore(glm::radians(178.0f), glm::radians(27.0f), glm::radians(58.0f));
  measure();
  aim();
  spot = getCenter();
  updateCamera();
}

void SkyView::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);

#ifdef __EMSCRIPTEN__
  //The page passes on the pointer itself, and scrolls when the wheel turns
  SDL_EventState(SDL_MOUSEWHEEL, SDL_DISABLE);
  SDL_EventState(SDL_MOUSEMOTION, SDL_DISABLE);
  SDL_EventState(SDL_MOUSEBUTTONDOWN, SDL_DISABLE);
  SDL_EventState(SDL_MOUSEBUTTONUP, SDL_DISABLE);
  SDL_EventState(SDL_FINGERDOWN, SDL_DISABLE);
  SDL_EventState(SDL_FINGERMOTION, SDL_DISABLE);
  SDL_EventState(SDL_FINGERUP, SDL_DISABLE);
#endif
}

glm::vec3 SkyView::getDirection(float _azimuth, float _altitude)
{
  return glm::vec3(std::sin(_azimuth) * std::cos(_altitude), std::cos(_azimuth) * std::cos(_altitude), std::sin(_altitude));
}

glm::vec3 SkyView::toWorld(glm::vec3 _direction)
{
  return glm::vec3(_direction.x, _direction.z, -_direction.y);
}

void SkyView::hold(float _x, float _y, float _time)
{
  isHeld = true;
  isTouched = true;
  lastPosition = glm::vec2(_x, _y);
  lastTime = _time;
  speed = glm::vec2(0.0f);
}

void SkyView::drag(float _x, float _y, float _time)
{
  if (!isHeld)
  {
    return;
  }

  glm::vec2 moved = (glm::vec2(_x, _y) - lastPosition) / focalLength;
  glm::vec2 turn = glm::vec2(-moved.x / std::max(0.5f, std::cos(pitch)), moved.y);
  yaw += turn.x;
  pitch = glm::clamp(pitch + turn.y, LOW, HIGH);

  //How fast it goes on after you let go
  float time = std::max(0.004f, _time - lastTime);
  speed += (turn / time - speed) * std::min(1.0f, time * 22.0f);
  lastPosition = glm::vec2(_x, _y);
  lastTime = _time;
  isMoved = true;
  movedTime = clock;
}

void SkyView::release(float _time)
{
  if (!isHeld)
  {
    return;
  }

  isHeld = false;
  isMoved = true;
  movedTime = clock;
  if (isCalm == true || _time - lastTime > 0.09f)
  {
    speed = glm::vec2(0.0f);
  }
}

void SkyView::letGoOfKeys()
{
  keys = KeyHeld();
}

void SkyView::turnSky()
{
  float side = 1.0f;
  if (SkyNoise::takeRandom(seed) < 0.5f)
  {
    side = -1.0f;
  }
  float azimuth = yaw + side * glm::radians(85.0f + SkyNoise::takeRandom(seed) * 85.0f);
  float altitude = glm::radians(20.0f + SkyNoise::takeRandom(seed) * 32.0f);
  placeCore(azimuth, altitude, side * glm::radians(35.0f + SkyNoise::takeRandom(seed) * 35.0f));

  speed = glm::vec2(0.0f);
  isLocked = false;
  isTouched = true;
  isMoved = false;
  aim();
  tell(3, glm::degrees(apart), arrow.x, arrow.y);
}

void SkyView::wake()
{
  stillFrames = 0;
#ifdef __EMSCRIPTEN__
  if (isAsleep == true)
  {
    isAsleep = false;
    emscripten_resume_main_loop();
  }
#endif
}

void SkyView::setLight(float _light)
{
  lightTarget = glm::clamp(_light, 1.0f, 9.0f);
  isTouched = true;
}

void SkyView::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

void SkyView::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

void SkyView::placeCore(float _azimuth, float _altitude, float _tilt)
{
  coreAzimuth = _azimuth;
  coreAltitude = _altitude;
  glm::vec3 right = glm::vec3(std::cos(_azimuth), -std::sin(_azimuth), 0.0f);
  glm::vec3 up = glm::vec3(-std::sin(_azimuth) * std::sin(_altitude), -std::cos(_azimuth) * std::sin(_altitude), std::cos(_altitude));
  glm::vec3 along = right * std::cos(_tilt) + up * std::sin(_tilt);
  glm::vec3 north = up * std::cos(_tilt) - right * std::sin(_tilt);
  galaxy = glm::transpose(glm::mat3(getDirection(_azimuth, _altitude), along, north));
  turns++;
}

void SkyView::measure()
{
  core.lock()->fillWindow();
  size = glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) / core.lock()->getPixelRatio();
  focalLength = std::max(440.0f + size.x * 0.3f, size.y * 1.0f);
  strip = 52.0f;
  if (size.x < 560.0f)
  {
    strip = 48.0f;
  }
}

void SkyView::readKeys()
{
  glm::vec2 step = glm::vec2(0.0f);
  bool isShortcut = (SDL_GetModState() & (KMOD_CTRL | KMOD_ALT | KMOD_GUI)) != 0;

  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (isShortcut == true)
    {
      continue;
    }

    //One degree for a short press, a key that is held down is reported again and again
    if (key == SDL_SCANCODE_LEFT && !keys.left)
    {
      keys.left = true;
      step.x -= 1.0f;
    }
    if (key == SDL_SCANCODE_RIGHT && !keys.right)
    {
      keys.right = true;
      step.x += 1.0f;
    }
    if (key == SDL_SCANCODE_UP && !keys.up)
    {
      keys.up = true;
      step.y += 1.0f;
    }
    if (key == SDL_SCANCODE_DOWN && !keys.down)
    {
      keys.down = true;
      step.y -= 1.0f;
    }
    if (key >= SDL_SCANCODE_1 && key <= SDL_SCANCODE_9)
    {
      setLight(1.0f + key - SDL_SCANCODE_1);
      tell(5, lightTarget, 0.0f, 0.0f);
    }
  }

  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_LEFT)
    {
      keys.left = false;
    }
    if (key == SDL_SCANCODE_RIGHT)
    {
      keys.right = false;
    }
    if (key == SDL_SCANCODE_UP)
    {
      keys.up = false;
    }
    if (key == SDL_SCANCODE_DOWN)
    {
      keys.down = false;
    }
  }

  if (step != glm::vec2(0.0f))
  {
    yaw += glm::radians(step.x);
    pitch = glm::clamp(pitch + glm::radians(step.y), LOW, HIGH);
    isTouched = true;
    isMoved = true;
    movedTime = clock;
    stillFrames = 0;
  }

#ifndef __EMSCRIPTEN__
  //In a window of its own there is no page that passes on the mouse
  int x, y;
  if ((SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0)
  {
    if (!isHeld)
    {
      hold(x, y, clock);
    }
    else
    {
      drag(x, y, clock);
    }
  }
  else
  {
    release(clock);
  }
#endif
}

void SkyView::move(float _deltaTime)
{
  glm::vec2 wanted = glm::vec2((float)keys.right - (float)keys.left, (float)keys.up - (float)keys.down);
  if (keys.left == true || keys.right == true || keys.up == true || keys.down == true)
  {
    //Slower once it's found, so that it doesn't slip away
    if (isLocked == true)
    {
      wanted *= 0.45f;
    }
    float share = 1.0f - std::exp(-9.0f * _deltaTime);
    if (isCalm == true)
    {
      share = 1.0f;
    }
    speed += (wanted * glm::vec2(1.15f, 0.75f) - speed) * share;
    isMoved = true;
    movedTime = clock;
  }
  else if (!isHeld)
  {
    float friction = 3.2f;
    if (isLocked == true)
    {
      friction = 9.0f;
    }
    speed *= std::exp(-friction * _deltaTime);
    if (isCalm == true || glm::length(speed) < 0.025f)
    {
      speed = glm::vec2(0.0f);
    }
  }

  if (!isHeld && speed != glm::vec2(0.0f))
  {
    yaw += speed.x * _deltaTime;
    pitch += speed.y * _deltaTime;
    if (pitch <= LOW || pitch >= HIGH)
    {
      speed.y = 0.0f;
    }
    pitch = glm::clamp(pitch, LOW, HIGH);
    isMoved = true;
    movedTime = clock;
    stillFrames = 0;
  }

  //A hand that isn't quite still, until you take over
  if (!isTouched && !isCalm)
  {
    yaw += 0.035f * std::cos(clock * 0.9f) * _deltaTime;
    pitch += 0.012f * std::cos(clock * 0.63f) * _deltaTime;
    stillFrames = 0;
  }
}

void SkyView::aim()
{
  glm::vec3 seen = getFrame() * getDirection(coreAzimuth, coreAltitude);
  apart = std::acos(glm::clamp(seen.z, -1.0f, 1.0f));

  //Far off, the arrow says how to turn. Close by, it points at the spot itself
  float turn = std::remainder(coreAzimuth - yaw, glm::radians(360.0f));
  glm::vec2 byTurning = glm::vec2(turn * std::cos(coreAltitude), coreAltitude - pitch);
  glm::vec2 onScreen = glm::vec2(seen.x, seen.y);
  byTurning /= std::max(glm::length(byTurning), 0.00001f);
  onScreen /= std::max(glm::length(onScreen), 0.00001f);
  arrow = glm::mix(byTurning, onScreen, 1.0f - glm::smoothstep(0.4f, 0.75f, apart));
  arrow /= std::max(glm::length(arrow), 0.00001f);

  corePosition = glm::vec2(-10000.0f);
  if (seen.z > 0.1f)
  {
    corePosition = getCenter() + glm::vec2(seen.x, -seen.y) * focalLength / seen.z;
  }
}

void SkyView::lock(float _deltaTime)
{
  bool wasLocked = isLocked;
  float reach = getRadius() * 0.8f;
  if (wasLocked == true)
  {
    reach = getRadius() * 1.05f;
  }
  isLocked = glm::length(corePosition - getCenter()) < reach;

  if (isLocked == true && !wasLocked)
  {
    tell(0, glm::degrees(coreAltitude), glm::degrees(coreAzimuth), 0.0f);
  }
  else if (!isLocked && isMoved == true && !isHeld && speed == glm::vec2(0.0f) && clock - movedTime > 0.5f)
  {
    isMoved = false;
    tell(1, glm::degrees(apart), arrow.x, arrow.y);
  }
  else if (!isLocked && wasLocked == true)
  {
    tell(2, 0.0f, 0.0f, 0.0f);
  }

  //The reticle closes around it
  float goal = (float)isLocked;
  if (closed != goal)
  {
    closed += (goal - closed) * (1.0f - std::exp(-12.0f * _deltaTime));
    if (isCalm == true || std::abs(goal - closed) < 0.01f)
    {
      closed = goal;
    }
    stillFrames = 0;
  }
  spot = getCenter();
  if (isLocked == true)
  {
    spot = glm::mix(getCenter(), glm::clamp(corePosition, glm::vec2(0.0f), size), closed);
  }
}

void SkyView::updateCamera()
{
  float near = 0.5f;
  glm::vec2 center = getCenter();
  cameraContext->setProjection(glm::frustum(-near * center.x / focalLength, near * (size.x - center.x) / focalLength, -near * (size.y - center.y) / focalLength, near * center.y / focalLength, near, 2000.0f));
  glm::mat4 view = glm::rotate(glm::mat4(1.0f), -pitch, glm::vec3(1.0f, 0.0f, 0.0f));
  cameraContext->setView(glm::rotate(view, yaw, glm::vec3(0.0f, 1.0f, 0.0f)));
}

void SkyView::onTick()
{
  //A page in the background doesn't draw, don't jump when it comes back
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  clock += deltaTime;
  stillFrames++;

  glm::vec2 oldSize = size;
  measure();
  if (size != oldSize || isHeld == true)
  {
    stillFrames = 0;
  }

  readKeys();
  move(deltaTime);
  if (light != lightTarget)
  {
    light += glm::clamp(lightTarget - light, -3.5f * deltaTime, 3.5f * deltaTime);
    if (isCalm == true)
    {
      light = lightTarget;
    }
    stillFrames = 0;
  }
  aim();
  lock(deltaTime);
  updateCamera();

#ifdef __EMSCRIPTEN__
  //Nothing changes any more, so stop drawing until the page wakes it up. This frame is still drawn
  if (stillFrames > 3 && !isMoved)
  {
    isAsleep = true;
    emscripten_pause_main_loop();
  }
#endif
}

std::shared_ptr<olivera::CurrentCamera> SkyView::getCurrentContext()
{
  return cameraContext;
}

glm::mat3 SkyView::getFrame()
{
  glm::vec3 right = glm::vec3(std::cos(yaw), -std::sin(yaw), 0.0f);
  glm::vec3 up = glm::vec3(-std::sin(yaw) * std::sin(pitch), -std::cos(yaw) * std::sin(pitch), std::cos(pitch));
  return glm::transpose(glm::mat3(right, up, getDirection(yaw, pitch)));
}

glm::mat3 SkyView::getGalaxy()
{
  return galaxy;
}

glm::vec3 SkyView::getPaper()
{
  return paper;
}

glm::vec3 SkyView::getInk()
{
  return ink;
}

glm::vec2 SkyView::getSize()
{
  return size;
}

glm::vec2 SkyView::getCenter()
{
  return glm::vec2(size.x, size.y + strip) / 2.0f;
}

glm::vec2 SkyView::getSpot()
{
  return spot;
}

glm::vec2 SkyView::getArrow()
{
  return arrow;
}

float SkyView::getFocalLength()
{
  return focalLength;
}

float SkyView::getStrip()
{
  return strip;
}

float SkyView::getRadius()
{
  if (size.x < 560.0f)
  {
    return 54.0f;
  }
  return 72.0f;
}

float SkyView::getYaw()
{
  return yaw;
}

float SkyView::getCoreAzimuth()
{
  return coreAzimuth;
}

float SkyView::getApart()
{
  return apart;
}

float SkyView::getClosed()
{
  return closed;
}

float SkyView::getLight()
{
  return light;
}

float SkyView::getStep(const float* _values)
{
  int step = std::min((int)light, 8);
  return glm::mix(_values[step - 1], _values[step], light - step);
}

float SkyView::getLimit()
{
  //What the Bortle scale gives for each of its nine steps, the middle of its range
  const float LIMITS[9] = { 7.8f, 7.3f, 6.8f, 6.3f, 5.8f, 5.3f, 4.8f, 4.3f, 3.9f };
  return getStep(LIMITS);
}

float SkyView::getMilk()
{
  const float MILK[9] = { 1.3f, 1.2f, 1.1f, 1.0f, 0.72f, 0.40f, 0.07f, 0.0f, 0.0f };
  return getStep(MILK);
}

glm::vec3 SkyView::getAir()
{
  const float HORIZON[9] = { 0.34f, 0.55f, 0.80f, 1.02f, 1.10f, 1.10f, 1.05f, 0.95f, 0.85f };
  const float REACH[9] = { 5.0f, 6.5f, 8.0f, 9.5f, 12.5f, 16.0f, 22.0f, 28.0f, 34.0f };
  const float ABOVE[9] = { -0.09f, 0.0f, 0.12f, 0.25f, 0.33f, 0.42f, 0.55f, 0.75f, 0.98f };
  return glm::vec3(getStep(HORIZON), getStep(REACH), getStep(ABOVE));
}

bool SkyView::getIsLocked()
{
  return isLocked;
}

bool SkyView::getIsTouched()
{
  return isTouched;
}

int SkyView::getTurns()
{
  return turns;
}

void SkyView::tell(int _event, float _first, float _second, float _third)
{
#ifdef __EMSCRIPTEN__
  EM_ASM({ if (Module['onSky']) { Module['onSky']($0, $1, $2, $3); } }, _event, _first, _second, _third);
#endif
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void skyHold(float _x, float _y, float _time)
{
  SkyView::pageView.lock()->hold(_x, _y, _time);
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyDrag(float _x, float _y, float _time)
{
  SkyView::pageView.lock()->drag(_x, _y, _time);
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyRelease(float _time)
{
  SkyView::pageView.lock()->release(_time);
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyLetGoOfKeys()
{
  SkyView::pageView.lock()->letGoOfKeys();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyTurn()
{
  SkyView::pageView.lock()->turnSky();
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyLight(float _light)
{
  SkyView::pageView.lock()->setLight(_light);
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyCalm(int _isCalm)
{
  SkyView::pageView.lock()->setIsCalm(_isCalm != 0);
  SkyView::pageView.lock()->wake();
}

//Six numbers from 0 to 255, first the paper and then the ink
extern "C" EMSCRIPTEN_KEEPALIVE void skyColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  SkyView::pageView.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue) / 255.0f, glm::vec3(_inkRed, _inkGreen, _inkBlue) / 255.0f);
  SkyView::pageView.lock()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyWake()
{
  SkyView::pageView.lock()->wake();
}
#endif

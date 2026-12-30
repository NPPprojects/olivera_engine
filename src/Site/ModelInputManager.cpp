#include "ModelInputManager.h"
#include "ModelCamera.h"
#include "ModelEngraving.h"
#include "ModelShape.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<ModelInputManager> ModelInputManager::pageInput;

void ModelInputManager::onInitialise(std::shared_ptr<ModelCamera> _camera, std::shared_ptr<ModelEngraving> _engraving)
{
  camera = _camera;
  engraving = _engraving;
  pageInput = getEntity()->getComponent<ModelInputManager>();
  moved = 0.0f;
  lastMove = 0.0;
  lastTap = -1.0;
  lastPosition = glm::vec2(0.0f);
  lastTapPosition = glm::vec2(0.0f);

#ifdef __EMSCRIPTEN__
  //The page passes on what is meant for the model. SDL would keep the wheel, Tab and Escape from the page
  SDL_EventState(SDL_MOUSEMOTION, SDL_IGNORE);
  SDL_EventState(SDL_MOUSEBUTTONDOWN, SDL_IGNORE);
  SDL_EventState(SDL_MOUSEBUTTONUP, SDL_IGNORE);
  SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);
  SDL_EventState(SDL_FINGERDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  SDL_EventState(SDL_FINGERUP, SDL_IGNORE);
  SDL_EventState(SDL_KEYDOWN, SDL_IGNORE);
  SDL_EventState(SDL_KEYUP, SDL_IGNORE);
#else
  //The engine's Mouse doesn't know about buttons
  SDL_AddEventWatch(hearEvent, this);
#endif
}

int ModelInputManager::hearEvent(void* _inputManager, SDL_Event* _event)
{
  ModelInputManager* inputManager = (ModelInputManager*)_inputManager;
  double time = _event->common.timestamp / 1000.0;

  if (_event->type == SDL_MOUSEBUTTONDOWN && _event->button.button == SDL_BUTTON_LEFT)
  {
    inputManager->press(0, glm::vec2(_event->button.x, _event->button.y));
  }
  if (_event->type == SDL_MOUSEMOTION)
  {
    inputManager->move(0, glm::vec2(_event->motion.x, _event->motion.y), time);
  }
  if (_event->type == SDL_MOUSEBUTTONUP && _event->button.button == SDL_BUTTON_LEFT)
  {
    inputManager->release(0, time, false);
  }
  if (_event->type == SDL_MOUSEWHEEL)
  {
    inputManager->getCamera()->zoomBy(std::exp(_event->wheel.preciseY * 0.1f));
  }
  if (_event->type == SDL_KEYDOWN)
  {
    std::string key = SDL_GetKeyName(_event->key.keysym.sym);
    if (key == "Left" || key == "Right" || key == "Up" || key == "Down")
    {
      key = "Arrow" + key;
    }
    if (key == "W")
    {
      inputManager->getEngraving()->setIsWire(!inputManager->getEngraving()->getIsWire());
    }
    inputManager->pressKey(key);
  }
  return 0;
}

void ModelInputManager::press(int _finger, glm::vec2 _position)
{
  fingers[_finger] = _position;
  lastPosition = _position;
  camera.lock()->hold();
  camera.lock()->stop();
  camera.lock()->setIsHeld(true);
  moved = 0.0f;
  if (fingers.size() > 1)
  {
    moved = 99.0f;
  }
}

void ModelInputManager::move(int _finger, glm::vec2 _position, double _time)
{
  if (fingers.count(_finger) == 0)
  {
    return;
  }
  glm::vec2 before = fingers[_finger];
  glm::vec2 change = _position - before;

  if (fingers.size() > 1)
  {
    //Two fingers zoom by how far they are apart
    for (auto it : fingers)
    {
      if (it.first != _finger)
      {
        camera.lock()->zoomBy(glm::length(_position - it.second) / std::max(1.0f, glm::length(before - it.second)));
        break;
      }
    }
  }
  else
  {
    float turn = 5.2f / camera.lock()->getPageWidth() / std::max(1.0f, std::pow(camera.lock()->getZoom(), 0.7f));
    glm::vec2 turned = glm::vec2(-change.x, change.y) * turn;
    camera.lock()->turn(turned.x, turned.y);
    moved += glm::length(change);

    //Remember how fast it went, it goes on turning a little after you let go
    float passed = std::max(0.004, _time - lastMove);
    camera.lock()->setSpeed(glm::mix(camera.lock()->getSpeed(), turned / passed, 0.4f));
  }
  lastMove = _time;
  lastPosition = _position;
  fingers[_finger] = _position;
}

void ModelInputManager::release(int _finger, double _time, bool _isCancelled)
{
  if (fingers.erase(_finger) == 0)
  {
    return;
  }
  camera.lock()->setIsHeld(!fingers.empty());
  if (_isCancelled == true || camera.lock()->getIsCalm() == true || _time - lastMove > 0.06 || (moved > 98.0f && !fingers.empty()))
  {
    camera.lock()->stop();
  }

  if (moved >= 6.0f || _isCancelled == true)
  {
    lastTap = -1.0;
    return;
  }

  //Two taps in the same place put it back
  camera.lock()->stop();
  if (lastTap >= 0.0 && _time - lastTap < 0.38 && glm::length(lastPosition - lastTapPosition) < 30.0f)
  {
    lastTap = -1.0;
    camera.lock()->goHome();
  }
  else
  {
    lastTap = _time;
    lastTapPosition = lastPosition;
  }
}

bool ModelInputManager::pressKey(std::string _key)
{
  glm::vec2 step = glm::vec2(0.0f);
  if (_key == "ArrowLeft")
  {
    step.x = 1.0f;
  }
  else if (_key == "ArrowRight")
  {
    step.x = -1.0f;
  }
  else if (_key == "ArrowUp")
  {
    step.y = -1.0f;
  }
  else if (_key == "ArrowDown")
  {
    step.y = 1.0f;
  }
  else if (_key == "+" || _key == "=")
  {
    camera.lock()->zoomBy(1.2f);
    return true;
  }
  else if (_key == "-" || _key == "_")
  {
    camera.lock()->zoomBy(1.0f / 1.2f);
    return true;
  }
  else if (_key == "Home" || _key == "0")
  {
    camera.lock()->goHome();
    return true;
  }
  else
  {
    return false;
  }

  camera.lock()->hold();
  if (camera.lock()->getIsCalm() == true)
  {
    camera.lock()->turn(step.x * 0.16f, step.y * 0.12f);
  }
  else
  {
    camera.lock()->setSpeed(glm::clamp(camera.lock()->getSpeed() + step * glm::vec2(0.8f, 0.6f), glm::vec2(-2.0f, -1.5f), glm::vec2(2.0f, 1.5f)));
  }
  return true;
}

std::shared_ptr<ModelCamera> ModelInputManager::getCamera()
{
  return camera.lock();
}

std::shared_ptr<ModelEngraving> ModelInputManager::getEngraving()
{
  return engraving.lock();
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void modelWake()
{
  ModelInputManager::pageInput.lock()->getEngraving()->wake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelPress(int _finger, float _x, float _y)
{
  ModelInputManager::pageInput.lock()->press(_finger, glm::vec2(_x, _y));
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelMove(int _finger, float _x, float _y, double _time)
{
  ModelInputManager::pageInput.lock()->move(_finger, glm::vec2(_x, _y), _time);
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelRelease(int _finger, double _time, bool _isCancelled)
{
  ModelInputManager::pageInput.lock()->release(_finger, _time, _isCancelled);
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelZoom(float _times)
{
  ModelInputManager::pageInput.lock()->getCamera()->zoomBy(_times);
  modelWake();
}

//Says whether the model has a use for the key, the page can have the others
extern "C" EMSCRIPTEN_KEEPALIVE bool modelKey(const char* _key)
{
  bool isUsed = ModelInputManager::pageInput.lock()->pressKey(_key);
  modelWake();
  return isUsed;
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelSetCalm(bool _isCalm)
{
  ModelInputManager::pageInput.lock()->getCamera()->setIsCalm(_isCalm);
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelSetWire(bool _isWire)
{
  ModelInputManager::pageInput.lock()->getEngraving()->setIsWire(_isWire);
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE void modelSetColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  ModelInputManager::pageInput.lock()->getEngraving()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
  modelWake();
}

extern "C" EMSCRIPTEN_KEEPALIVE int modelGetTriangles()
{
  return ModelInputManager::pageInput.lock()->getEngraving()->getShape()->getTriangles();
}

extern "C" EMSCRIPTEN_KEEPALIVE float modelGetSize(int _axis)
{
  return ModelInputManager::pageInput.lock()->getEngraving()->getShape()->getSize()[_axis];
}

extern "C" EMSCRIPTEN_KEEPALIVE const char* modelGetUnit()
{
  static std::string unit;
  unit = ModelInputManager::pageInput.lock()->getEngraving()->getShape()->getUnit();
  return unit.c_str();
}
#endif

#include "SneezeCamera.h"
#include "SneezeSound.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

//How far down the landscape is seen from when nobody turns it, in radians
const float REST = 0.70f;

void SneezeCamera::onInitialise(std::shared_ptr<SneezeSound> _sound)
{
  core = getCore();
  sound = _sound;
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);

  pageSize = glm::vec2(1000.0f, 486.0f);
  pixelRatio = 1.0f;
  turn = 0.0f;
  tilt = REST;
  mouseX = 0;
  mouseY = 0;
  isHeld = false;
  isLaidOut = false;
  placeLabels();
}

void SneezeCamera::onStart()
{
  //The mouse stays free, and the page keeps its wheel, its swipes and every key. This only looks at what is held down
  SDL_SetRelativeMouseMode(SDL_FALSE);
  SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);
  SDL_EventState(SDL_FINGERDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  SDL_EventState(SDL_FINGERUP, SDL_IGNORE);
  SDL_EventState(SDL_KEYDOWN, SDL_IGNORE);
  SDL_EventState(SDL_KEYUP, SDL_IGNORE);
}

void SneezeCamera::readInput(float _deltaTime)
{
  int x, y;
  bool isPressed = (SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
  if (isPressed == true && isHeld == true)
  {
    turn += (x - mouseX) / pixelRatio;
    tilt += (y - mouseY) / pixelRatio * 0.004f;
  }
  mouseX = x;
  mouseY = y;
  isHeld = isPressed;

  const Uint8* keys = SDL_GetKeyboardState(NULL);
  glm::vec2 step = glm::vec2(keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT], keys[SDL_SCANCODE_DOWN] - keys[SDL_SCANCODE_UP]);
  if (keys[SDL_SCANCODE_RIGHT] || keys[SDL_SCANCODE_LEFT] || keys[SDL_SCANCODE_DOWN] || keys[SDL_SCANCODE_UP])
  {
    isHeld = true;
  }
  turn += step.x * 110.0f * _deltaTime;
  tilt += step.y * 0.7f * _deltaTime;

  float widest = 80.0f;
  if (getIsSmall() == true)
  {
    widest = 55.0f;
  }
  turn = glm::clamp(turn, -widest, widest);
  tilt = glm::clamp(tilt, 0.22f, 0.80f);
}

void SneezeCamera::turnBack(float _deltaTime)
{
  float left = std::exp(-6.0f * _deltaTime);
  if (sound.lock()->getIsCalm() == true || (std::abs(turn) < 0.1f && std::abs(tilt - REST) < 0.001f))
  {
    left = 0.0f;
  }
  turn *= left;
  tilt = REST + (tilt - REST) * left;
}

void SneezeCamera::onTick()
{
  core.lock()->fillWindow();
  pixelRatio = core.lock()->getPixelRatio();
  glm::vec2 size = glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) / pixelRatio;
  isLaidOut = size == pageSize;
  pageSize = size;

  //The first frame after a pause comes late
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  readInput(deltaTime);
  if (!isHeld)
  {
    turnBack(deltaTime);
  }

  cameraContext->setProjection(getProjection());
  cameraContext->setView(getView(0));
  placeLabels();
}

glm::mat4 SneezeCamera::getProjection()
{
  return glm::ortho(0.0f, pageSize.x, 0.0f, pageSize.y, -2000.0f, 2000.0f);
}

//From x = seconds into the row, y = up and z = towards you to the page. Turning slides the back sideways
glm::mat4 SneezeCamera::getView(int _row)
{
  float gutter = 84.0f;
  float head = 42.0f;
  if (getIsSmall() == true)
  {
    gutter = 62.0f;
    head = 28.0f;
  }
  float rowHeight = (pageSize.y + 6.0f) / getRowCount();
  float front = pageSize.y - _row * rowHeight - head - getDepth() * std::sin(REST);

  glm::mat4 slide = glm::mat4(1.0f);
  slide[0][0] = (getWidth() - std::abs(turn)) / getRowLength();
  slide[2][0] = -turn / getDepth();

  glm::mat4 view = glm::translate(glm::mat4(1.0f), glm::vec3(gutter + std::max(-turn, 0.0f), front, 0.0f));
  view = glm::rotate(view, tilt, glm::vec3(1.0f, 0.0f, 0.0f));
  return view * slide;
}

glm::vec2 SneezeCamera::project(int _row, float _time, float _height, float _depth)
{
  glm::vec4 place = getView(_row) * glm::vec4(_time - _row * getRowLength(), _height, -_depth, 1.0f);
  return glm::vec2(place.x, place.y);
}

bool SneezeCamera::getIsSmall()
{
  return pageSize.x < 600.0f;
}

int SneezeCamera::getRowCount()
{
  if (getIsSmall() == true)
  {
    return 3;
  }
  return 2;
}

int SneezeCamera::getLineCount()
{
  if (getIsSmall() == true)
  {
    return 17;
  }
  return 35;
}

//Seconds in a row
float SneezeCamera::getRowLength()
{
  return SneezeSound::LENGTH / getRowCount();
}

float SneezeCamera::getWidth()
{
  if (getIsSmall() == true)
  {
    return std::max(pageSize.x - 68.0f, 1.0f);
  }
  return std::max(pageSize.x - 91.0f, 1.0f);
}

//From the lowest line in front to the highest in the back
float SneezeCamera::getDepth()
{
  if (getIsSmall() == true)
  {
    return 4.0f * (getLineCount() - 1) / std::sin(REST);
  }
  return 4.0f * (getLineCount() - 1) / std::sin(REST);
}

//Height of the loudest sound
float SneezeCamera::getPeak()
{
  if (getIsSmall() == true)
  {
    return 32.0f;
  }
  return 48.0f;
}

float SneezeCamera::getLaneSpace()
{
  if (getIsSmall() == true)
  {
    return 12.0f;
  }
  return 18.0f;
}

//How far a lane is below the front of its row
float SneezeCamera::getLane(int _lane)
{
  if (getIsSmall() == true)
  {
    return 12.0f + getLaneSpace() * _lane;
  }
  return 15.0f + getLaneSpace() * _lane;
}

float SneezeCamera::getPixelRatio()
{
  return pixelRatio;
}

bool SneezeCamera::getIsStill()
{
  return isLaidOut == true && !isHeld && turn == 0.0f && tilt == REST;
}

//Where the page puts its words, from its top left: high, low and the three lanes of every row
void SneezeCamera::placeLabels()
{
  labels.clear();

  //The edge leans when the landscape is turned, keep the words off it
  float lean = turn / (getDepth() * std::sin(tilt)) * 14.0f;
  glm::vec2 high = glm::vec2(-std::max(lean, 0.0f), -6.0f);
  glm::vec2 low = glm::vec2(std::min(lean, 0.0f), 6.0f);

  for (int i = 0; i < getRowCount(); i++)
  {
    float start = i * getRowLength();
    std::vector<glm::vec2> places;
    places.push_back(project(i, start, 0.0f, getDepth()) + high);
    places.push_back(project(i, start, 0.0f, 0.0f) + low);
    for (int j = 0; j < 3; j++)
    {
      places.push_back(project(i, start, 0.0f, 0.0f) - glm::vec2(0.0f, getLane(j)));
    }

    for (glm::vec2 place : places)
    {
      labels.push_back(place.x);
      labels.push_back(pageSize.y - place.y);
    }
  }
}

float* SneezeCamera::getLabels()
{
  return labels.data();
}

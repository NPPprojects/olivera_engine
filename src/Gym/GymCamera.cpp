#include "GymCamera.h"
#include "GymLamp.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

const float GymCamera::DISTANCE = 5.0f;
const float GymCamera::SCALE = 0.329877f;
bool GymCamera::isWatched = false;
bool GymCamera::isCalm = false;

void GymCamera::onInitialise(std::shared_ptr<GymLamp> _lamp)
{
  lamp = _lamp;
  core = getCore();
  //The text screen comes first: it draws into a framebuffer, and the window is cleared after that
  textContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(textContext);
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);
  transform = getEntity()->getComponent<olivera::Transform>();
  transform.lock()->setPosition(glm::vec3(0.0f, 0.0f, DISTANCE));

  progress = 0.0f;
  target = 0.0f;
  side = 0.0f;
  sideTarget = 0.0f;
  restTime = 0.0f;
  lookAmount = 0.0f;
  yaw = 0.0f;
  pitch = 0.0f;
  across = 0.0f;
  heading = glm::vec2(0.0f);
  isHeld = false;
  isMouseOld = false;
  lastMouse = glm::ivec2(0);
  isWatching = false;
  watchTime = 0.0f;
  watchShare = 0.0f;
}

void GymCamera::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);

  std::vector<std::shared_ptr<olivera::Entity>> entities;
  core.lock()->GetEntities<olivera::Collision>(entities);
  for (auto it : entities)
  {
    things.push_back(it->getComponent<olivera::Collision>());
  }
}

void GymCamera::readKeys()
{
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_W || key == SDL_SCANCODE_UP)
    {
      keys.forward = true;
    }
    if (key == SDL_SCANCODE_S || key == SDL_SCANCODE_DOWN)
    {
      keys.backward = true;
    }
    if (key == SDL_SCANCODE_A || key == SDL_SCANCODE_LEFT)
    {
      keys.left = true;
    }
    if (key == SDL_SCANCODE_D || key == SDL_SCANCODE_RIGHT)
    {
      keys.right = true;
    }
  }

  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_W || key == SDL_SCANCODE_UP)
    {
      keys.forward = false;
    }
    if (key == SDL_SCANCODE_S || key == SDL_SCANCODE_DOWN)
    {
      keys.backward = false;
    }
    if (key == SDL_SCANCODE_A || key == SDL_SCANCODE_LEFT)
    {
      keys.left = false;
    }
    if (key == SDL_SCANCODE_D || key == SDL_SCANCODE_RIGHT)
    {
      keys.right = false;
    }
  }
}

void GymCamera::walk(float _deltaTime)
{
  float step = core.lock()->getMouse()->takeScroll() * -0.18f;

  if (keys.forward == true)
  {
    step += 0.75f * _deltaTime;
  }
  if (keys.backward == true)
  {
    step -= 0.75f * _deltaTime;
  }

  target += step;
  restTime += _deltaTime;
  if (step != 0.0f)
  {
    restTime = 0.0f;
    isHeld = false;
  }

  //Stand still anywhere in the room, but don't stop with your nose against the picture
  if (restTime > 0.25f && isHeld == false && (target < 0.0f || target > 0.55f))
  {
    target = std::round(target);
  }

  //Stand in the middle and face the picture again before stepping back out of the room
  if (progress <= 0.0f && target < 0.0f)
  {
    sideTarget = 0.0f;
  }
  if (progress <= 0.0f && target < 0.0f && (lookAmount > 0.01f || std::abs(across) > 0.002f || glm::length(heading) > 0.002f))
  {
    moveTo(progress, _deltaTime);
    return;
  }

  float next = progress + (target - progress) * (1.0f - std::exp(-5.0f * _deltaTime));
  if (std::abs(target - next) < 0.0005f)
  {
    next = target;
  }
  moveTo(next, _deltaTime);

  //From here the picture fills the view, and shows the same as the room does from the start
  while (progress >= 1.0f)
  {
    side = 0.0f;
    sideTarget = 0.0f;
    across = 0.0f;
    heading = glm::vec2(0.0f);
    progress -= 1.0f;
    target -= 1.0f;
  }
  while (progress < 0.0f)
  {
    progress += 1.0f;
    target += 1.0f;
  }
}

void GymCamera::moveTo(float _progress, float _deltaTime)
{
  if (keys.forward == true || keys.backward == true || keys.left == true || keys.right == true || std::abs(target - progress) > 0.01f)
  {
    heading *= std::exp(-2.5f * _deltaTime);
  }

  //Whoever leaves the room has to be in the middle and look straight ahead by then, because that's how they arrive in the next one
  if (std::abs(across) > 0.002f || glm::length(heading) > 0.002f)
  {
    float last = 1.0f - std::max(std::abs(across) * 0.2f, glm::length(heading) * 0.6f);
    _progress = std::min(_progress, std::max(last, progress));
    _progress = std::max(_progress, std::min(progress, 0.0f));
  }
  if (lookAmount > 0.01f)
  {
    _progress = std::max(_progress, std::min(progress, 0.0f));
  }

  //Go around what stands in the way a little before you get there
  float distance = DISTANCE * std::pow(SCALE, progress);
  float ahead = 0.0f;
  if (target > progress + 0.01f)
  {
    ahead = -0.35f;
  }
  if (target < progress - 0.01f)
  {
    ahead = 0.35f;
  }
  glm::vec2 gap = findGap(distance);
  glm::vec2 gapAhead = findGap(glm::clamp(distance + ahead, DISTANCE * SCALE, DISTANCE));
  float wanted = side * getSideShare(_progress);
  wanted = glm::clamp(wanted, std::max(gap.x, gapAhead.x), std::min(gap.y, gapAhead.y));
  across += (wanted - across) * (1.0f - std::exp(-9.0f * _deltaTime));
  if (std::abs(wanted - across) < 0.001f)
  {
    across = wanted;
  }

  //In small steps, so that nobody gets through a thing between two frames
  int steps = std::ceil(std::abs(_progress - progress) / 0.01f);
  float start = progress;
  for (int i = 1; i <= steps; i++)
  {
    float next = start + (_progress - start) * i / steps;
    if (i == steps)
    {
      next = _progress;
    }

    //Outside of this room is the next one, or the one before
    float inside = next - std::floor(next);
    if (isBlocked(glm::vec2(across, DISTANCE * std::pow(SCALE, inside))))
    {
      break;
    }
    progress = next;
  }
}

bool GymCamera::isBlocked(glm::vec2 _place)
{
  //A visitor is 30 cm wide, from the shins to the head
  for (auto it : things)
  {
    if (it.lock()->isColliding(glm::vec3(_place.x, -0.55f, _place.y), glm::vec3(0.15f, 0.70f, 0.15f)))
    {
      return true;
    }
  }
  return false;
}

glm::vec2 GymCamera::findGap(float _distance)
{
  //Between the bench and the rack there is always room
  const float middle = 0.40f;
  const float step = 0.02f;
  glm::vec2 gap = glm::vec2(middle);
  while (gap.x > -2.0f && !isBlocked(glm::vec2(gap.x - step, _distance)))
  {
    gap.x -= step;
  }
  while (gap.y < 2.0f && !isBlocked(glm::vec2(gap.y + step, _distance)))
  {
    gap.y += step;
  }
  return gap;
}

float GymCamera::getSideShare(float _progress)
{
  //The picture only looks like the room from right in front of it, so everyone ends up in the middle
  return 1.0f - glm::smoothstep(0.45f, 0.97f, _progress);
}

void GymCamera::walkSideways(float _deltaTime)
{
  sideTarget += core.lock()->getMouse()->takeSideScroll() * 0.45f;

  if (keys.left == true)
  {
    sideTarget -= 1.8f * _deltaTime;
  }
  if (keys.right == true)
  {
    sideTarget += 1.8f * _deltaTime;
  }

  //The walls are in the way anyway, but don't want to be behind them
  sideTarget = glm::clamp(sideTarget, -1.84f, 1.84f);
  side += (sideTarget - side) * (1.0f - std::exp(-6.0f * _deltaTime));
}

void GymCamera::look(float _deltaTime)
{
  //The rooms only line up when seen straight on, so look ahead while walking
  float wanted = 1.0f;
  if (std::abs(target - progress) > 0.01f || target < 0.0f || (target > 0.55f && isHeld == false) || lamp.lock()->getIsCarried() == true)
  {
    wanted = 0.0f;
  }
  lookAmount += (wanted - lookAmount) * (1.0f - std::exp(-7.0f * _deltaTime));
  if (progress > 0.0f)
  {
    lookAmount = std::min(lookAmount, (1.0f - progress) / 0.3f);
  }

  //After the walk by itself, a mouse that nobody touched doesn't turn anything
  glm::ivec2 mouse = glm::ivec2(core.lock()->getMouse()->getXCoordinate(), core.lock()->getMouse()->getYCoordinate());
  if (mouse != lastMouse)
  {
    isMouseOld = false;
  }

  if (core.lock()->getMouse()->getMouseState() == true && isMouseOld == false)
  {
    float x = (float)core.lock()->getMouse()->getXCoordinate() / core.lock()->getScreenWidth() - 0.5f;
    float y = (float)core.lock()->getMouse()->getYCoordinate() / core.lock()->getScreenHeight() - 0.5f;

    //The mouse can still be where a bigger window was, and a narrow one needs less turning
    x = glm::clamp(x, -0.5f, 0.5f) * std::min((float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight(), 1.0f);
    y = glm::clamp(y, -0.5f, 0.5f);
    yaw += (x * -0.50f - yaw) * (1.0f - std::exp(-5.0f * _deltaTime));
    pitch += (y * -0.24f - pitch) * (1.0f - std::exp(-5.0f * _deltaTime));
  }
}

glm::vec2 GymCamera::getHeading()
{
  return heading + glm::vec2(yaw, pitch) * lookAmount;
}

GymCamera::Pose GymCamera::getWatchPose(float _time)
{
  //Where to stand, and what to look at from there: the picture, the bench, the rings, the rack
  const int count = 8;
  const glm::vec2 places[count] = { glm::vec2(0.0f, 4.75f), glm::vec2(-0.95f, 4.15f), glm::vec2(-1.10f, 3.45f), glm::vec2(-0.50f, 3.30f), glm::vec2(0.20f, 3.40f), glm::vec2(0.85f, 3.30f), glm::vec2(1.35f, 3.85f), glm::vec2(0.85f, 4.55f) };
  const glm::vec3 views[count] = { glm::vec3(0.0f, 0.0f, 0.0f), glm::vec3(-0.75f, -0.45f, 1.5f), glm::vec3(-0.65f, -0.55f, 1.5f), glm::vec3(-0.15f, 0.46f, 1.9f), glm::vec3(0.00f, 0.46f, 1.9f), glm::vec3(1.25f, 0.05f, 1.6f), glm::vec3(0.75f, -0.10f, 1.6f), glm::vec3(0.0f, -0.10f, 1.0f) };

  int first = (int)std::floor(_time);
  float part = _time - first;
  glm::vec4 shares = glm::vec4(-part + 2.0f * part * part - part * part * part, 2.0f - 5.0f * part * part + 3.0f * part * part * part, part + 4.0f * part * part - 3.0f * part * part * part, -part * part + part * part * part) * 0.5f;
  Pose pose;
  pose.place = glm::vec2(0.0f);
  glm::vec3 seen = glm::vec3(0.0f);
  for (int i = 0; i < 4; i++)
  {
    int stop = (first + i - 1 + count) % count;
    pose.place += places[stop] * shares[i];
    seen += views[stop] * shares[i];
  }

  glm::vec3 direction = seen - glm::vec3(pose.place.x, 0.0f, pose.place.y);
  pose.heading = glm::vec2(std::atan2(-direction.x, -direction.z), std::atan2(direction.y, glm::length(glm::vec2(direction.x, direction.z))));
  return pose;
}

void GymCamera::startWatching()
{
  isWatching = true;
  watchShare = 0.0f;
  watchStart.place = glm::vec2(across, DISTANCE * std::pow(SCALE, progress));
  watchStart.heading = getHeading();

  //Join the walk where it is closest
  float closest = 100.0f;
  for (float time = 0.0f; time < 8.0f; time += 0.05f)
  {
    float distance = glm::length(getWatchPose(time).place - watchStart.place);
    if (distance < closest)
    {
      closest = distance;
      watchTime = time;
    }
  }
}

void GymCamera::stopWatching()
{
  //A visitor who walks on from here stands in the same place, and wants to be there
  isWatching = false;
  isHeld = true;
  isMouseOld = true;
  lastMouse = glm::ivec2(core.lock()->getMouse()->getXCoordinate(), core.lock()->getMouse()->getYCoordinate());
  target = progress;
  side = 0.0f;
  if (getSideShare(progress) > 0.05f)
  {
    side = across / getSideShare(progress);
  }
  sideTarget = side;
  keys = KeyHeld();
}

void GymCamera::watch(float _deltaTime)
{
  //Whoever only watches has no keys, mouse or wheel
  core.lock()->getMouse()->takeScroll();
  core.lock()->getMouse()->takeSideScroll();
  if (isCalm == true)
  {
    return;
  }

  watchTime += _deltaTime / 8.0f;
  if (watchTime >= 8.0f)
  {
    watchTime -= 8.0f;
  }
  watchShare = std::min(watchShare + _deltaTime / 6.0f, 1.0f);

  Pose pose = getWatchPose(watchTime);
  float share = watchShare * watchShare * (3.0f - 2.0f * watchShare);
  glm::vec2 place = glm::mix(watchStart.place, pose.place, share);
  glm::vec2 gap = findGap(place.y);
  across = glm::clamp(place.x, gap.x, gap.y);
  progress = std::log(place.y / DISTANCE) / std::log(SCALE);
  heading = glm::mix(watchStart.heading, pose.heading, share);
  yaw = 0.0f;
  pitch = 0.0f;
}

void GymCamera::onTick()
{
  core.lock()->fillWindow();

  //A page in the background doesn't draw, don't jump when it comes back
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  readKeys();
  if (isWatched != isWatching)
  {
    if (isWatched == true)
    {
      startWatching();
    }
    else
    {
      stopWatching();
    }
  }
  if (isWatching == true)
  {
    watch(deltaTime);
  }
  else
  {
    walkSideways(deltaTime);
    walk(deltaTime);
    look(deltaTime);
  }
  glm::vec3 position = glm::vec3(across, 0.0f, DISTANCE * std::pow(SCALE, progress));
  transform.lock()->setPosition(position);

  //As much of the opening as fits, its middle is a little left of and below the vanishing point
  float aspect = (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight();
  float halfHeight = std::min(1.0f / aspect, 0.66f) * 0.72f;
  float middle = -0.04f * 0.72f;
  float near = 0.05f;
  cameraContext->setProjection(glm::frustum(near * (middle - halfHeight * aspect), near * (middle + halfHeight * aspect), near * (middle - halfHeight), near * (middle + halfHeight), near, 30.0f));

  glm::mat4 view = glm::rotate(glm::mat4(1.0f), -getHeading().y, glm::vec3(1.0f, 0.0f, 0.0f));
  view = glm::rotate(view, -getHeading().x, glm::vec3(0.0f, 1.0f, 0.0f));
  cameraContext->setView(glm::translate(view, -position));

  textContext->setProjection(cameraContext->getProjection());
  textContext->setView(cameraContext->getView());
}

std::shared_ptr<olivera::CurrentCamera> GymCamera::getTextContext()
{
  return textContext;
}

std::shared_ptr<olivera::CurrentCamera> GymCamera::getCurrentContext()
{
  return cameraContext;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void gymWatch(int _isWatched)
{
  GymCamera::isWatched = _isWatched != 0;
}

extern "C" EMSCRIPTEN_KEEPALIVE void gymCalm(int _isCalm)
{
  GymCamera::isCalm = _isCalm != 0;
}
#endif

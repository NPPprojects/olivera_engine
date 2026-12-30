#include "GymCamera.h"
#include "GymLamp.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

const float GymCamera::DISTANCE = 5.0f;
const float GymCamera::SCALE = 0.329877f;

void GymCamera::onInitialise(std::shared_ptr<GymLamp> _lamp)
{
  lamp = _lamp;
  core = getCore();
  //The terminal comes first: it draws into a framebuffer, and the window is cleared after that
  terminalContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(terminalContext);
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
}

void GymCamera::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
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
  }

  //Stand still anywhere in the room, but don't stop with your nose against the picture
  if (restTime > 0.25f && (target < 0.0f || target > 0.55f))
  {
    target = std::round(target);
  }

  //Stand in the middle and face the picture again before stepping back out of the room
  if (progress <= 0.0f && target < 0.0f)
  {
    sideTarget = 0.0f;
  }
  if (progress <= 0.0f && target < 0.0f && (lookAmount > 0.01f || std::abs(side) > 0.005f))
  {
    return;
  }

  progress += (target - progress) * (1.0f - std::exp(-5.0f * _deltaTime));
  if (std::abs(target - progress) < 0.0005f)
  {
    progress = target;
  }

  //From here the picture fills the view, and shows the same as the room does from the start
  while (progress >= 1.0f)
  {
    side = 0.0f;
    sideTarget = 0.0f;
    progress -= 1.0f;
    target -= 1.0f;
  }
  while (progress < 0.0f)
  {
    progress += 1.0f;
    target += 1.0f;
  }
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

  //Stay out of the walls
  sideTarget = glm::clamp(sideTarget, -1.35f, 1.35f);
  side += (sideTarget - side) * (1.0f - std::exp(-6.0f * _deltaTime));
}

void GymCamera::look(float _deltaTime)
{
  //The rooms only line up when seen straight on, so look ahead while walking
  float wanted = 1.0f;
  if (std::abs(target - progress) > 0.01f || target < 0.0f || target > 0.55f || lamp.lock()->getIsCarried() == true)
  {
    wanted = 0.0f;
  }
  lookAmount += (wanted - lookAmount) * (1.0f - std::exp(-7.0f * _deltaTime));
  if (progress > 0.0f)
  {
    lookAmount = std::min(lookAmount, (1.0f - progress) / 0.3f);
  }

  if (core.lock()->getMouse()->getMouseState() == true)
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

void GymCamera::onTick()
{
  core.lock()->fillWindow();

  //A page in the background doesn't draw, don't jump when it comes back
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  readKeys();
  walkSideways(deltaTime);
  walk(deltaTime);
  look(deltaTime);

  //The picture only looks like the room from right in front of it, so everyone ends up in the middle
  float middleOfRoom = side * (1.0f - glm::smoothstep(0.45f, 0.97f, progress));
  glm::vec3 position = glm::vec3(middleOfRoom, 0.0f, DISTANCE * std::pow(SCALE, progress));
  transform.lock()->setPosition(position);

  //As much of the opening as fits, its middle is a little left of and below the vanishing point
  float aspect = (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight();
  float halfHeight = std::min(1.0f / aspect, 0.66f) * 0.72f;
  float middle = -0.04f * 0.72f;
  float near = 0.05f;
  cameraContext->setProjection(glm::frustum(near * (middle - halfHeight * aspect), near * (middle + halfHeight * aspect), near * (middle - halfHeight), near * (middle + halfHeight), near, 30.0f));

  glm::mat4 view = glm::rotate(glm::mat4(1.0f), -pitch * lookAmount, glm::vec3(1.0f, 0.0f, 0.0f));
  view = glm::rotate(view, -yaw * lookAmount, glm::vec3(0.0f, 1.0f, 0.0f));
  cameraContext->setView(glm::translate(view, -position));

  terminalContext->setProjection(cameraContext->getProjection());
  terminalContext->setView(cameraContext->getView());
}

std::shared_ptr<olivera::CurrentCamera> GymCamera::getTerminalContext()
{
  return terminalContext;
}

std::shared_ptr<olivera::CurrentCamera> GymCamera::getCurrentContext()
{
  return cameraContext;
}

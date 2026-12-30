#include "ModelCamera.h"
#include "ModelShape.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

const float HOME_YAW = -0.62f;
const float HOME_PITCH = 0.60f;
const float TURN = 6.2831853f;
const float LENS = 0.25f; // half the height of the picture at a distance of 1

void ModelCamera::onInitialise(std::shared_ptr<ModelShape> _shape)
{
  core = getCore();
  shape = _shape;
  transform = getEntity()->getComponent<olivera::Transform>();
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);

  yaw = HOME_YAW;
  pitch = HOME_PITCH;
  zoom = 1.0f;
  speed = glm::vec2(0.0f);
  isTouched = false;
  isHeld = false;
  isGoingHome = false;
  isCalm = false;
}

void ModelCamera::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
}

void ModelCamera::onTick()
{
  core.lock()->fillWindow();

  //A page in the background doesn't draw, don't jump when it comes back
  move(std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f));
  place();
}

void ModelCamera::move(float _deltaTime)
{
  if (isTouched != true && isCalm != true)
  {
    turn(0.16f * _deltaTime, 0.0f);
  }

  if (isHeld != true && speed != glm::vec2(0.0f))
  {
    turn(speed.x * _deltaTime, speed.y * _deltaTime);
    speed *= std::exp(-4.5f * _deltaTime);
    if (glm::length(speed) < 0.004f)
    {
      speed = glm::vec2(0.0f);
    }
  }

  if (isGoingHome == true)
  {
    glm::vec3 left = glm::vec3(HOME_YAW - yaw, HOME_PITCH - pitch, 1.0f - zoom);
    float share = 1.0f - std::exp(-7.0f * _deltaTime);
    if (std::abs(left.x) + std::abs(left.y) + std::abs(left.z) < 0.002f)
    {
      share = 1.0f;
      isGoingHome = false;
    }
    yaw += left.x * share;
    pitch += left.y * share;
    zoom += left.z * share;
  }
}

void ModelCamera::place()
{
  float aspect = (float)core.lock()->getScreenWidth() / std::max(core.lock()->getScreenHeight(), 1);
  float radius = std::max(shape.lock()->getRadius(), 0.01f);
  float halfHeight = shape.lock()->getHalfHeight();
  glm::vec3 back = -getFront();
  glm::vec3 right = getRight();
  glm::vec3 up = getUp();

  //As close as a drum around the turning model allows, so that nothing jumps while it turns
  float tangentY = LENS * 0.90f;
  float tangentX = tangentY * aspect;
  float top = 0.0f;
  float bottom = 0.0f;
  float wide = 0.0f;
  for (int i = 0; i < 48; i++)
  {
    float angle = i / 48.0f * TURN;
    for (int side = -1; side < 2; side += 2)
    {
      glm::vec3 point = glm::vec3(radius * std::cos(angle), radius * std::sin(angle), halfHeight * side);
      float height = glm::dot(point, up);
      float nearer = glm::dot(point, back);
      top = std::max(top, height + tangentY * nearer);
      bottom = std::max(bottom, tangentY * nearer - height);
      wide = std::max(wide, std::abs(glm::dot(point, right)) + tangentX * nearer);
    }
  }
  float distance = std::max((top + bottom) / 2.0f / tangentY, wide / tangentX);
  glm::vec3 position = back * distance + up * ((top - bottom) / 2.0f / zoom);
  transform.lock()->setPosition(position);

  float nearPlane = std::max(0.05f, distance - 1.6f * glm::length(glm::vec2(radius, halfHeight)) * 1.04f);
  cameraContext->setProjection(glm::perspective(2.0f * std::atan(LENS / zoom), aspect, nearPlane, distance + 14.0f));
  cameraContext->setView(glm::lookAt(position, position - back, up));
}

void ModelCamera::turn(float _yaw, float _pitch)
{
  yaw += _yaw;
  pitch = glm::clamp(pitch + _pitch, -1.5f, 1.5f);
}

void ModelCamera::zoomBy(float _times)
{
  hold();
  zoom = glm::clamp(zoom * _times, 0.6f, 12.0f);
}

void ModelCamera::goHome()
{
  hold();
  stop();

  //The shortest way back, not all the turns it has made
  yaw = HOME_YAW + std::remainder(yaw - HOME_YAW, TURN);
  isGoingHome = true;
  if (isCalm == true)
  {
    yaw = HOME_YAW;
    pitch = HOME_PITCH;
    zoom = 1.0f;
    isGoingHome = false;
  }
}

void ModelCamera::hold()
{
  isTouched = true;
  isGoingHome = false;
}

void ModelCamera::stop()
{
  speed = glm::vec2(0.0f);
}

void ModelCamera::setSpeed(glm::vec2 _speed)
{
  speed = _speed;
}

glm::vec2 ModelCamera::getSpeed()
{
  return speed;
}

void ModelCamera::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

bool ModelCamera::getIsCalm()
{
  return isCalm;
}

void ModelCamera::setIsHeld(bool _isHeld)
{
  isHeld = _isHeld;
}

float ModelCamera::getZoom()
{
  return zoom;
}

float ModelCamera::getPitch()
{
  return pitch;
}

float ModelCamera::getPageWidth()
{
  return std::max(core.lock()->getScreenWidth() / core.lock()->getPixelRatio(), 1.0f);
}

float ModelCamera::getPixelSize()
{
  return 2.0f * LENS / zoom / std::max(core.lock()->getScreenHeight(), 1);
}

glm::vec3 ModelCamera::getFront()
{
  return -glm::vec3(std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch));
}

glm::vec3 ModelCamera::getRight()
{
  return glm::vec3(-std::sin(yaw), std::cos(yaw), 0.0f);
}

glm::vec3 ModelCamera::getUp()
{
  return glm::vec3(-std::sin(pitch) * std::cos(yaw), -std::sin(pitch) * std::sin(yaw), std::cos(pitch));
}

std::shared_ptr<olivera::CurrentCamera> ModelCamera::getCurrentContext()
{
  return cameraContext;
}

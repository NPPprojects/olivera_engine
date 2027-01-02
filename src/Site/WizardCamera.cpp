#include "WizardCamera.h"
#include "WizardLayout.h"

#include <algorithm>
#include <cmath>

void WizardCamera::onInitialise()
{
  core = getCore();
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);
  layout = std::make_shared<WizardLayout>();
  offset = glm::vec2(0.0f);
  position = glm::vec3(0.0f, 0.0f, WizardLayout::DISTANCE);
  shaking = 0.0f;
  time = 0.0f;
  version = 0;
  isCalm = false;
}

void WizardCamera::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
}

void WizardCamera::fit()
{
  core.lock()->fillWindow();
  float pixelRatio = core.lock()->getPixelRatio();
  float width = std::max(core.lock()->getScreenWidth() / pixelRatio, 100.0f);
  float height = std::max(core.lock()->getScreenHeight() / pixelRatio, 100.0f);

  //The canvas can be part of a pixel bigger than the page says
  if (std::abs(width - layout->width) > 1.0f || std::abs(height - layout->height) > 1.0f)
  {
    layout->setSize(width, height);
    version++;
  }
}

void WizardCamera::onTick()
{
  fit();

  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  time += deltaTime;

  glm::vec2 wanted = glm::vec2(0.0f);
  if (!isCalm && core.lock()->getMouse()->getMouseState() == true)
  {
    wanted.x = glm::clamp((float)core.lock()->getMouse()->getXCoordinate() / core.lock()->getScreenWidth() - 0.5f, -0.5f, 0.5f) * 1.5f;
    wanted.y = glm::clamp(0.5f - (float)core.lock()->getMouse()->getYCoordinate() / core.lock()->getScreenHeight(), -0.5f, 0.5f) * 0.5f;
  }
  offset += (wanted - offset) * (1.0f - std::exp(-3.0f * deltaTime));

  shaking *= std::exp(-4.5f * deltaTime);
  if (isCalm == true)
  {
    shaking = 0.0f;
    offset = glm::vec2(0.0f);
  }

  position = layout->eye + glm::vec3(offset, 0.0f) + glm::vec3(std::sin(time * 47.0f), std::sin(time * 59.0f + 1.0f), 0.0f) * shaking;

  float near = 0.5f;
  glm::vec2 half = glm::vec2(layout->width, layout->height) * 0.5f / layout->unit;
  glm::vec2 low = (-half - glm::vec2(position.x, position.y)) * near / position.z;
  glm::vec2 high = (half - glm::vec2(position.x, position.y)) * near / position.z;
  cameraContext->setProjection(glm::frustum(low.x, high.x, low.y, high.y, near, 100.0f));
  cameraContext->setView(glm::translate(glm::mat4(1.0f), -position));
}

std::shared_ptr<WizardLayout> WizardCamera::getLayout()
{
  return layout;
}

std::shared_ptr<olivera::CurrentCamera> WizardCamera::getCurrentContext()
{
  return cameraContext;
}

glm::vec3 WizardCamera::getPosition()
{
  return position;
}

int WizardCamera::getVersion()
{
  return version;
}

void WizardCamera::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

bool WizardCamera::getIsCalm()
{
  return isCalm;
}

void WizardCamera::shake(float _amount)
{
  shaking = _amount;
}

#include "GymLamp.h"

#include <algorithm>
#include <cmath>

void GymLamp::onInitialise()
{
  core = getCore();
  transform = getEntity()->getComponent<olivera::Transform>();
  transform.lock()->setPosition(glm::vec3(0.35f, 1.47f, 2.75f));
  isCarried = false;
  ambient = 0.30f;
}

void GymLamp::onTick()
{
  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_L)
    {
      isCarried = !isCarried;
    }
  }

  //On the ceiling, unless somebody carries it
  glm::vec3 wanted = glm::vec3(0.35f, 1.47f, 2.75f);
  float wantedAmbient = 0.30f;

  if (isCarried == true)
  {
    //Under the mouse, as seen from the start. It can't depend on where the camera is, or it would jump where the room repeats
    wanted = glm::vec3(0.0f, 0.4f, 2.2f);
    wantedAmbient = 0.10f;
    if (core.lock()->getMouse()->getMouseState() == true)
    {
      float aspect = (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight();
      float halfHeight = std::min(1.0f / aspect, 0.66f) * 0.72f;
      float x = (float)core.lock()->getMouse()->getXCoordinate() / core.lock()->getScreenWidth() * 2.0f - 1.0f;
      float y = 1.0f - (float)core.lock()->getMouse()->getYCoordinate() / core.lock()->getScreenHeight() * 2.0f;
      wanted.x = glm::clamp(x * halfHeight * aspect * 2.8f, -1.75f, 1.75f);
      wanted.y = glm::clamp(y * halfHeight * 2.8f, -1.10f, 1.47f);
    }
  }

  float share = 1.0f - std::exp(-9.0f * std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f));
  transform.lock()->setPosition(glm::mix(transform.lock()->getPosition(), wanted, share));
  ambient += (wantedAmbient - ambient) * share;
}

bool GymLamp::getIsCarried()
{
  return isCarried;
}

float GymLamp::getAmbient()
{
  return ambient;
}

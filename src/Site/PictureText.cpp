#include "PictureText.h"
#include "PictureFireball.h"

void PictureText::onInitialise(std::shared_ptr<PictureWalk> _walk, std::shared_ptr<olivera::TextScreen> _textScreen)
{
  core = getCore();
  walk = _walk;
  textScreen = _textScreen;
  start = 1.0f;
}

void PictureText::setFireball(std::shared_ptr<PictureFireball> _fireball)
{
  fireball = _fireball;
}

void PictureText::onTick()
{
  float pixelRatio = core.lock()->getPixelRatio();
  glm::vec2 window = glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) / pixelRatio;
  glm::vec4 plate = glm::vec4(walk.lock()->getPlate());

  //The plate is measured from the top, and the engine's window from the bottom. The line around it stays as it is
  glm::vec4 area = glm::vec4(plate.x + 1.5f, window.y - plate.y - plate.w + 1.5f, plate.z - 3.0f, plate.w - 3.0f);
  textScreen.lock()->setArea(area / glm::vec4(window, window));

  //On the way to the monitor the text makes room, because the desktop there has to be readable
  float shownStart = glm::mix(start, 1.0f, (float)walk.lock()->getState()->zoom);
  textScreen.lock()->setDivider((plate.x + plate.z * shownStart) / window.x);

  glm::vec2 gap = glm::vec2(fireball.lock()->getPlace());
  textScreen.lock()->setGap(glm::vec2(gap.x, window.y - gap.y) / window, fireball.lock()->getGap(), fireball.lock()->getHeat());
  //Fire and lightning keep their colors, the rest is grey anyway
  textScreen.lock()->setTint(1.0f);
}

void PictureText::setStart(float _start)
{
  start = glm::clamp(_start, 0.0f, 1.0f);
}

bool PictureText::getIsEverywhere()
{
  return start <= 0.0f && walk.lock()->getState()->zoom <= 0.0;
}

bool PictureText::getIsOn()
{
  return start < 1.0f && walk.lock()->getState()->zoom < 1.0;
}

#include "SkyScene.h"

void SkyScene::sceneSetup()
{
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);
  engine->start();
}

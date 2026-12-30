#include "PictureScene.h"

void PictureScene::sceneSetup()
{
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);
  engine->start();
}

#include "WizardScene.h"

void WizardScene::sceneSetup()
{
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);
  engine->start();
}

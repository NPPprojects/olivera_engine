#include "SkyScene.h"
#include "SkyView.h"
#include "SkyDome.h"
#include "SkyLand.h"
#include "SkySigns.h"

void SkyScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("skyDomeShader"), std::string("../resources/shaders/skyDomeShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("skyStarShader"), std::string("../resources/shaders/skyStarShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("skyLandShader"), std::string("../resources/shaders/skyLandShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("skyLineShader"), std::string("../resources/shaders/skyLineShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("skySignShader"), std::string("../resources/shaders/skySignShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //The square that the sky is drawn on
  engine->getResources()->create<olivera::VertexArray>(std::string("PostProcessingSquare"), std::string("../resources/objects/postProcessingSquare.data"));

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<SkyView> view = cameraEntity->addComponent<SkyView>();
  SkyView::pageView = view;

  //Sky, drawn first because everything else is in front of it
  std::shared_ptr<olivera::Entity> sky = engine->addEntity();
  std::shared_ptr<SkyDome> dome = sky->addComponent<SkyDome>(view, "skyDomeShader", "skyStarShader", "PostProcessingSquare");

  //Land
  std::shared_ptr<olivera::Entity> land = engine->addEntity();
  std::shared_ptr<SkyLand> skyLand = land->addComponent<SkyLand>(view, "skyLandShader", "skyLineShader");

  //Compass and reticle
  std::shared_ptr<olivera::Entity> signs = engine->addEntity();
  std::shared_ptr<SkySigns> skySigns = signs->addComponent<SkySigns>(view, "skySignShader");
  SkySigns::pageSigns = skySigns;

  engine->start();
}

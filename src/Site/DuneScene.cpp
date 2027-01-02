#include "DuneScene.h"
#include "DuneArcs.h"
#include "DuneCamera.h"
#include "DuneExposure.h"
#include "DuneFlame.h"
#include "DuneHold.h"
#include "DuneLand.h"
#include "DuneLights.h"
#include "DuneSand.h"
#include "DuneSparks.h"
#include "DuneWind.h"

void DuneScene::sceneSetup()
{
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneSkyShader"), std::string("../resources/shaders/duneSkyShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneLandShader"), std::string("../resources/shaders/duneLandShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneMoveShader"), std::string("../resources/shaders/duneMoveShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneSandShader"), std::string("../resources/shaders/duneSandShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneFlameShader"), std::string("../resources/shaders/duneFlameShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneSolidShader"), std::string("../resources/shaders/duneSolidShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneDepthShader"), std::string("../resources/shaders/duneDepthShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneBakeShader"), std::string("../resources/shaders/duneBakeShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneArcShader"), std::string("../resources/shaders/duneArcShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneGlowShader"), std::string("../resources/shaders/duneGlowShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneDevelopShader"), std::string("../resources/shaders/duneDevelopShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Mesh Resources
  engine->getResources()->create<olivera::VertexArray>(std::string("square"), std::string("../resources/objects/postProcessingSquare.data"));

  //Entities draw in this order. The picture is caught first and developed last
  std::shared_ptr<olivera::Entity> exposureEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> windEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> lightEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> land = engine->addEntity();
  std::shared_ptr<olivera::Entity> flameEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> holdEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> sandEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> sparkEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> lensEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> arcEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> developEntity = engine->addEntity();

  //Camera
  std::shared_ptr<olivera::Transform> cameraTransform = cameraEntity->addComponent<olivera::Transform>();
  std::shared_ptr<DuneCamera> camera = cameraEntity->addComponent<DuneCamera>();
  std::shared_ptr<DuneExposure> exposure = exposureEntity->addComponent<DuneExposure>();
  std::shared_ptr<DuneDevelop> develop = developEntity->addComponent<DuneDevelop>(exposure, camera);

  //Wind and light
  std::shared_ptr<DuneWind> wind = windEntity->addComponent<DuneWind>(camera);
  std::shared_ptr<DuneLights> lights = lightEntity->addComponent<DuneLights>();

  //Land and flame
  std::shared_ptr<olivera::Transform> flameTransform = flameEntity->addComponent<olivera::Transform>();
  std::shared_ptr<DuneFlame> flame = flameEntity->addComponent<DuneFlame>(camera, wind, lights);
  std::shared_ptr<DuneLand> landComponent = land->addComponent<DuneLand>(camera, lights, exposure);
  flameTransform->setPosition(glm::vec3(0.0f, landComponent->getHeight(0.0f, 0.0f), 0.0f));

  //The Frame and the hands
  std::shared_ptr<DuneHold> hold = holdEntity->addComponent<DuneHold>(camera, lights, exposure);
  std::shared_ptr<DuneLenses> lenses = lensEntity->addComponent<DuneLenses>(hold);
  std::shared_ptr<DuneArcs> arcs = arcEntity->addComponent<DuneArcs>(camera);
  std::shared_ptr<DuneSparks> sparks = sparkEntity->addComponent<DuneSparks>(camera, wind, hold, lights);
  sparks->setPlace(arcs, landComponent);
  landComponent->setHold(hold);

  //Sand
  std::shared_ptr<DuneSand> sand = sandEntity->addComponent<DuneSand>(camera, wind, hold, landComponent);
  sand->setLights(lights, exposure);
  hold->setSand(sand);
  hold->setArcs(arcs);

  engine->prepare([exposure]() { exposure->findFormat(); return true; });
  engine->start();
}

#include "DuneScene.h"
#include "DuneCamera.h"
#include "DuneFlame.h"
#include "DuneLand.h"
#include "DuneSand.h"
#include "DuneWind.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

void DuneScene::sceneSetup()
{
  int samples = 4;
#ifdef __EMSCRIPTEN__
  //On a sharp screen the edges are smooth already, and the graphics chip has enough to do
  if (emscripten_get_device_pixel_ratio() >= 1.5)
  {
    samples = 0;
  }
#endif
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, samples / 4);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, samples);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneSkyShader"), std::string("../resources/shaders/duneSkyShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneLandShader"), std::string("../resources/shaders/duneLandShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneMoveShader"), std::string("../resources/shaders/duneMoveShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneSandShader"), std::string("../resources/shaders/duneSandShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("duneFlameShader"), std::string("../resources/shaders/duneFlameShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Mesh Resources
  engine->getResources()->create<olivera::VertexArray>(std::string("square"), std::string("../resources/objects/postProcessingSquare.data"));

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<olivera::Transform> cameraTransform = cameraEntity->addComponent<olivera::Transform>();
  std::shared_ptr<DuneCamera> camera = cameraEntity->addComponent<DuneCamera>();

  //Wind
  std::shared_ptr<olivera::Entity> windEntity = engine->addEntity();
  std::shared_ptr<DuneWind> wind = windEntity->addComponent<DuneWind>(camera);

  //Flame, made before the land that it lights, and drawn after it
  std::shared_ptr<olivera::Entity> land = engine->addEntity();
  std::shared_ptr<olivera::Entity> sandEntity = engine->addEntity();
  std::shared_ptr<olivera::Entity> flameEntity = engine->addEntity();
  std::shared_ptr<olivera::Transform> flameTransform = flameEntity->addComponent<olivera::Transform>();
  std::shared_ptr<DuneFlame> flame = flameEntity->addComponent<DuneFlame>(camera, wind);

  //Land
  std::shared_ptr<DuneLand> landComponent = land->addComponent<DuneLand>(camera, flame);
  flameTransform->setPosition(glm::vec3(0.0f, landComponent->getHeight(0.0f, 0.0f), 0.0f));

  //Sand
  std::shared_ptr<DuneSand> sand = sandEntity->addComponent<DuneSand>(camera, wind, flame, landComponent);

  engine->start();
}

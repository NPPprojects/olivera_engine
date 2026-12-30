#include "ModelScene.h"
#include "ModelCamera.h"
#include "ModelEngraving.h"
#include "ModelInputManager.h"
#include "ModelShape.h"

void ModelScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("modelSurfaceShader"), std::string("../resources/shaders/modelSurfaceShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("modelGroundShader"), std::string("../resources/shaders/modelGroundShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("modelEdgeShader"), std::string("../resources/shaders/modelEdgeShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("modelDepthShader"), std::string("../resources/shaders/modelDepthShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //The page puts its model here before the scene starts. Without a page, MODEL=part.obj shows another one
  std::string path = "../resources/objects/Site/modelNut.obj";
#ifdef __EMSCRIPTEN__
  path = "/model.obj";
#else
  if (SDL_getenv("MODEL") != NULL)
  {
    path = SDL_getenv("MODEL");
  }
#endif

  /**********************************************************MODEL RESOURCES*************************************************************************/

  std::shared_ptr<ModelShape> shape = engine->getResources()->create<ModelShape>(std::string("part"), path);

  /**********************************************************MODEL RESOURCES*************************************************************************/

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<olivera::Transform> cameraTransform = cameraEntity->addComponent<olivera::Transform>();
  std::shared_ptr<ModelCamera> camera = cameraEntity->addComponent<ModelCamera>(shape);

  //Model
  std::shared_ptr<olivera::Entity> part = engine->addEntity();
  std::shared_ptr<olivera::Transform> partTransform = part->addComponent<olivera::Transform>();
  std::shared_ptr<ModelEngraving> engraving = part->addComponent<ModelEngraving>(shape, camera);
  std::shared_ptr<ModelInputManager> input = cameraEntity->addComponent<ModelInputManager>(camera, engraving);

  engine->start();
}

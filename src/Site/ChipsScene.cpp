#include "ChipsScene.h"
#include "ChipsCamera.h"
#include "ChipsInput.h"
#include "ChipsRenderer.h"
#include "ChipsTable.h"

void ChipsScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("chipsShader"), std::string("../resources/shaders/chipsShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("chipsOutlineShader"), std::string("../resources/shaders/chipsOutlineShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("chipsDepthShader"), std::string("../resources/shaders/chipsDepthShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("chipsTableShader"), std::string("../resources/shaders/chipsTableShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("chipsSignShader"), std::string("../resources/shaders/chipsSignShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<ChipsCamera> camera = cameraEntity->addComponent<ChipsCamera>();

  //Table
  std::shared_ptr<olivera::Entity> tableEntity = engine->addEntity();
  std::shared_ptr<ChipsTable> table = tableEntity->addComponent<ChipsTable>(camera);
  std::shared_ptr<ChipsRenderer> renderer = tableEntity->addComponent<ChipsRenderer>(camera, table);
  std::shared_ptr<ChipsInput> input = tableEntity->addComponent<ChipsInput>(camera, table, renderer);

  engine->prepareShaders();
  engine->start();
}

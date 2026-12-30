#include "GymScene.h"
#include "DividerInputManager.h"
#include "GymCamera.h"
#include "GymLamp.h"
#include "RoomWithin.h"

void GymScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("engravingShader"), std::string("../resources/shaders/engravingShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("outlineShader"), std::string("../resources/shaders/outlineShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("textScreenShader"), std::string("../resources/shaders/textScreenShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("depthShader"), std::string("../resources/shaders/DepthShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Texture Resources
  engine->getResources()->create<olivera::Texture>(std::string("characters"), std::string("../resources/textures/characters.png"));

  //Post Processing Resources
  engine->getResources()->create<olivera::VertexArray>(std::string("PostProcessingSquare"), std::string("../resources/objects/postProcessingSquare.data"));

  /**********************************************************MODEL RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::Model>(std::string("gym"), std::string("../resources/objects/Gym/Gym.obj"));

  /**********************************************************MODEL RESOURCES*************************************************************************/

  //Light
  std::shared_ptr<olivera::Entity> light = engine->addEntity();
  std::shared_ptr<olivera::Transform> lightTransform = light->addComponent<olivera::Transform>();
  std::shared_ptr<GymLamp> lamp = light->addComponent<GymLamp>();
  std::vector<std::shared_ptr<olivera::Entity>> lightSources;
  lightSources.push_back(light);

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<olivera::Transform> cameraTransform = cameraEntity->addComponent<olivera::Transform>();
  std::shared_ptr<GymCamera> cameraComponent = cameraEntity->addComponent<GymCamera>(lamp);

  //Text Screen
  std::shared_ptr<olivera::Entity> textEntity = engine->addEntity();
  cameraComponent->getTextContext()->setViewport(glm::vec4(0, 0, windowWidth, windowHeight));
  cameraComponent->getTextContext()->setFrameBuffer(engine, "textScreenShader", "PostProcessingSquare");
  std::shared_ptr<olivera::TextScreen> textScreen = textEntity->addComponent<olivera::TextScreen>(cameraComponent->getTextContext(), "textScreenShader", "characters");
  std::shared_ptr<DividerInputManager> dividerInput = textEntity->addComponent<DividerInputManager>(textScreen);
  textScreen->setColors(glm::vec3(29, 32, 33) / 255.0f, glm::vec3(89, 89, 89) / 255.0f, glm::vec3(235, 219, 178) / 255.0f, glm::vec3(236, 160, 93) / 255.0f);
  textScreen->setDivider(0.6f);

  //Gym
  std::shared_ptr<olivera::Entity> gym = engine->addEntity();
  std::shared_ptr<olivera::Transform> gymTransform = gym->addComponent<olivera::Transform>();
  std::shared_ptr<olivera::Shadows> gymShadows = gym->addComponent<olivera::Shadows>("depthShader", lightSources, engine->getResources());
  std::shared_ptr<RoomWithin> roomWithin = gym->addComponent<RoomWithin>("gym", "engravingShader", "outlineShader", light);
  std::shared_ptr<olivera::MeshRenderer> gymRenderer = gym->addComponent<olivera::MeshRenderer>("gym", "engravingShader", "depthShader", engine->getResources());

  engine->start();
}

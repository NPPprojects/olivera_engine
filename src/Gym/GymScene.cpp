#include "GymScene.h"
#include "DividerInputManager.h"
#include "GymCamera.h"
#include "GymLamp.h"
#include "RoomWithin.h"

#include <cmath>

void GymScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);
  core = engine;

  //The window alone takes half a frame, so everything else waits for the next ones
  engine->prepare([this]() { addResources(); return true; });
  engine->prepareNewFrame();
  engine->prepare([this]() { return core.lock()->getResources()->load<olivera::Model>("gym")->loadStep("../resources/objects/Gym/Gym.obj"); });

  //Some things use their shaders when they are made, so that comes after them
  engine->prepareShaders();
  engine->prepare([this]() { addEverything(); return true; });
  engine->start();
}

void GymScene::addResources()
{
  std::shared_ptr<olivera::Core> engine = core.lock();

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

  //It's read afterwards, in a few steps
  engine->getResources()->create<olivera::Model>(std::string("gym"), std::string());

  /**********************************************************MODEL RESOURCES*************************************************************************/
}

void GymScene::addEverything()
{
  std::shared_ptr<olivera::Core> engine = core.lock();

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

  //Walls, bench, rack and shelf
  addThings();

  //Text Screen
  std::shared_ptr<olivera::Entity> textEntity = engine->addEntity();
  cameraComponent->getTextContext()->setViewport(glm::vec4(0, 0, windowWidth, windowHeight));
  cameraComponent->getTextContext()->setFrameBuffer(engine, "textScreenShader", "PostProcessingSquare");
  std::shared_ptr<olivera::TextScreen> textScreen = textEntity->addComponent<olivera::TextScreen>(cameraComponent->getTextContext(), "textScreenShader", "characters");
  std::shared_ptr<DividerInputManager> dividerInput = textEntity->addComponent<DividerInputManager>(textScreen);
  textScreen->setColors(glm::vec3(29, 32, 33) / 255.0f, glm::vec3(89, 89, 89) / 255.0f, glm::vec3(235, 219, 178) / 255.0f, glm::vec3(236, 160, 93) / 255.0f);
  textScreen->setDivider(0.6f);
  textScreen->setNeighbour(cameraComponent->getCurrentContext());

  //Gym
  std::shared_ptr<olivera::Entity> gym = engine->addEntity();
  std::shared_ptr<olivera::Transform> gymTransform = gym->addComponent<olivera::Transform>();
  std::shared_ptr<olivera::Shadows> gymShadows = gym->addComponent<olivera::Shadows>("depthShader", lightSources, engine->getResources());
  gymShadows->setIsStill(true);
  std::shared_ptr<RoomWithin> roomWithin = gym->addComponent<RoomWithin>("gym", "engravingShader", "outlineShader", light);
  std::shared_ptr<olivera::MeshRenderer> gymRenderer = gym->addComponent<olivera::MeshRenderer>("gym", "engravingShader", "depthShader", engine->getResources());
}

void GymScene::addThings()
{
  //Walls
  addThing(glm::vec3(-2.5f, 1.45f, 3.5f), glm::vec3(0.5f, 1.45f, 4.5f));
  addThing(glm::vec3(2.5f, 1.45f, 3.5f), glm::vec3(0.5f, 1.45f, 4.5f));
  addThing(glm::vec3(0.0f, 1.45f, -0.5f), glm::vec3(2.0f, 1.45f, 0.5f));
  addThing(glm::vec3(0.0f, 1.45f, 7.5f), glm::vec3(2.0f, 1.45f, 0.5f));

  //The bench stands at an angle, so it is cut into slices from the head to the feet
  for (int i = 0; i < 14; i++)
  {
    float along = -0.12f + 0.08f * i;
    addThing(glm::vec3(-0.78f + 0.714f * along, 0.24f, 1.50f + 0.700f * along), glm::vec3(0.134f, 0.24f, 0.135f));
  }

  //Its foot, uprights, bar and plates, from one end to the other
  for (int i = 0; i < 5; i++)
  {
    float along = -0.18f + 0.09f * i;
    addThing(glm::vec3(-0.209f + 0.700f * along, 0.03f, 2.060f - 0.714f * along), glm::vec3(0.054f, 0.03f, 0.055f));
  }
  for (int i = 0; i < 13; i++)
  {
    float along = -0.54f + 0.09f * i;
    float high = 0.03f;
    if (std::abs(along) > 0.40f)
    {
      high = 0.23f;
    }
    addThing(glm::vec3(-0.78f + 0.700f * along, 0.90f, 1.50f - 0.714f * along), glm::vec3(0.054f + (high - 0.03f) * 0.8f, high, 0.055f + (high - 0.03f) * 0.8f));
  }
  addThing(glm::vec3(-1.047f, 0.46f, 1.708f), glm::vec3(0.040f, 0.46f, 0.040f));
  addThing(glm::vec3(-0.578f, 0.46f, 1.229f), glm::vec3(0.040f, 0.46f, 0.040f));

  //Rack uprights with their feet and safety arms, then the bar and the plates
  for (int i = -1; i < 2; i += 2)
  {
    glm::vec3 middle = glm::vec3(1.35f + 0.339f * i, 0.0f, 1.70f - 0.086f * i);
    addThing(middle + glm::vec3(0.0f, 1.08f, 0.0f), glm::vec3(0.044f, 1.08f, 0.044f));
    addThing(middle + glm::vec3(0.005f, 0.03f, 0.02f), glm::vec3(0.125f, 0.03f, 0.36f));
    addThing(middle + glm::vec3(0.054f, 0.80f, 0.204f), glm::vec3(0.070f, 0.03f, 0.192f));
    addThing(glm::vec3(1.371f + 0.481f * i, 1.42f, 1.782f - 0.123f * i), glm::vec3(0.105f, 0.23f, 0.235f));
  }
  addThing(glm::vec3(1.371f, 1.42f, 1.782f), glm::vec3(0.45f, 0.02f, 0.13f));

  //Dumbbells
  addThing(glm::vec3(-1.78f, 0.65f, 1.26f), glm::vec3(0.20f, 0.65f, 0.57f));
}

void GymScene::addThing(glm::vec3 _middle, glm::vec3 _halfSize)
{
  std::shared_ptr<olivera::Entity> thing = core.lock()->addEntity();
  std::shared_ptr<olivera::Transform> transform = thing->addComponent<olivera::Transform>();
  transform->setPosition(_middle - glm::vec3(0.0f, 1.28f, 0.0f));
  std::shared_ptr<olivera::Collision> collision = thing->addComponent<olivera::Collision>(false);
  collision->setScale(_halfSize);
  collision->setIsFixed(true);
}

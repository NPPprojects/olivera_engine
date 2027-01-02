#include "WizardScene.h"
#include "WizardCamera.h"
#include "WizardFire.h"
#include "WizardSpell.h"
#include "WizardWorld.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

#ifdef __EMSCRIPTEN__
static std::weak_ptr<WizardCamera> pageCamera;
#endif

void WizardScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

#ifdef __EMSCRIPTEN__
  //The page listens to the keys, the wheel and the fingers itself, or nobody could scroll or tab past the canvas
  for (int event : { SDL_KEYDOWN, SDL_KEYUP, SDL_TEXTINPUT, SDL_MOUSEWHEEL, SDL_MOUSEBUTTONDOWN, SDL_MOUSEBUTTONUP, SDL_FINGERDOWN, SDL_FINGERUP, SDL_FINGERMOTION })
  {
    SDL_EventState(event, SDL_IGNORE);
  }
#endif

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("wizardEngravingShader"), std::string("../resources/shaders/wizardEngravingShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("wizardOutlineShader"), std::string("../resources/shaders/wizardOutlineShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("wizardSkyShader"), std::string("../resources/shaders/wizardSkyShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("wizardMoonShader"), std::string("../resources/shaders/wizardMoonShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("wizardInkShader"), std::string("../resources/shaders/wizardInkShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("depthShader"), std::string("../resources/shaders/DepthShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Sky
  engine->getResources()->create<olivera::VertexArray>(std::string("PostProcessingSquare"), std::string("../resources/objects/postProcessingSquare.data"));

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<WizardCamera> camera = cameraEntity->addComponent<WizardCamera>();
#ifdef __EMSCRIPTEN__
  pageCamera = camera;
#endif

  //Spell
  std::shared_ptr<olivera::Entity> spellEntity = engine->addEntity();
  std::shared_ptr<WizardSpell> spell = spellEntity->addComponent<WizardSpell>(camera);

  //World
  std::shared_ptr<olivera::Entity> worldEntity = engine->addEntity();
  std::shared_ptr<WizardWorld> world = worldEntity->addComponent<WizardWorld>(camera, spell);

  //Fire
  std::shared_ptr<olivera::Entity> fireEntity = engine->addEntity();
  std::shared_ptr<WizardFire> fire = fireEntity->addComponent<WizardFire>(camera, spell, "wizardInkShader");

  engine->prepareShaders();
  engine->prepare([camera]() { camera->fit(); return true; });
  engine->prepare([world]() { return world->build(); });
  engine->start();
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void wizardCalm(int _isCalm)
{
  if (!pageCamera.expired())
  {
    pageCamera.lock()->setIsCalm(_isCalm != 0);
  }
}
#endif

#include "FilmScene.h"
#include "FilmScreen.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

void FilmScene::sceneSetup()
{
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

#ifdef __EMSCRIPTEN__
  //The page has the buttons, and listens to the keys, the wheel and the fingers itself. It keeps the mouse too: after a click
  //on "play" the browser would give it to the core, which asks for it when it starts
  emscripten_html5_remove_all_event_listeners();
  EM_ASM({ Module['canvas'].requestPointerLock = null; });
#endif

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("filmScreenShader"), std::string("../resources/shaders/filmScreenShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Post Processing Resources
  engine->getResources()->create<olivera::VertexArray>(std::string("PostProcessingSquare"), std::string("../resources/objects/postProcessingSquare.data"));

  //Camera
  std::shared_ptr<olivera::CurrentCamera> camera = std::make_shared<olivera::CurrentCamera>();
  engine->getCameraList()->addCamera(camera);

  //Screen
  std::shared_ptr<olivera::Entity> screenEntity = engine->addEntity();
  std::shared_ptr<FilmScreen> screen = screenEntity->addComponent<FilmScreen>("filmScreenShader", "PostProcessingSquare");

  engine->prepareShaders();
  engine->start();
}

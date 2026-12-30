#include "PictureScene.h"
#include "PicturePage.h"
#include "PicturePainter.h"
#include "PictureWalk.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

void PictureScene::sceneSetup()
{
  //You can look through the hole in the paper, and nothing in here needs depth
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

#ifdef __EMSCRIPTEN__
  //Clicks, keys and touches belong to the page here, which has links on top of the picture. Don't take the mouse either
  emscripten_html5_remove_all_event_listeners();
  EM_ASM({ Module['canvas'].requestPointerLock = null; });
#endif

  //Post Processing Resources
  engine->getResources()->create<olivera::VertexArray>(std::string("PostProcessingSquare"), std::string("../resources/objects/postProcessingSquare.data"));

  //Picture
  std::shared_ptr<olivera::Entity> picture = engine->addEntity();
  std::shared_ptr<PictureWalk> walk = picture->addComponent<PictureWalk>();
  std::shared_ptr<PicturePainter> painter = picture->addComponent<PicturePainter>(walk);
  PicturePage::walk = walk;
  PicturePage::painter = painter;

#ifndef __EMSCRIPTEN__
  //The page does this one step at a time, and says so
  engine->fillWindow();
  if (!painter->loadShaders())
  {
    throw std::exception();
  }
  painter->bake();
#endif

  engine->start();
}

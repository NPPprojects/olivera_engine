#include "PictureScene.h"
#include "PictureFireball.h"
#include "PicturePage.h"
#include "PicturePainter.h"
#include "PictureRooms.h"
#include "PictureText.h"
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

  engine->getResources()->create<olivera::ShaderProgram>(std::string("textScreenShader"), std::string("../resources/shaders/textScreenShader.txt"));
  engine->getResources()->create<olivera::Texture>(std::string("characters"), std::string("../resources/textures/characters.png"));

  //The text goes first in the list of cameras: it draws into a framebuffer of its own, and after that the window is cleared
  std::shared_ptr<olivera::CurrentCamera> textContext = std::make_shared<olivera::CurrentCamera>();
  textContext->setViewport(glm::vec4(0, 0, windowWidth, windowHeight));
  textContext->setFrameBuffer(engine, "textScreenShader", "PostProcessingSquare");
  textContext->getFrameBuffer()->setIsOnTop(true);
  engine->getCameraList()->addCamera(textContext);

  //Where you are goes first, everything else follows from it
  std::shared_ptr<olivera::Entity> viewer = engine->addEntity();
  std::shared_ptr<PictureWalk> walk = viewer->addComponent<PictureWalk>();

  //Fireball, and the boxes it can hit
  std::shared_ptr<PictureRooms> rooms = std::make_shared<PictureRooms>(engine);
  std::shared_ptr<olivera::Entity> ball = engine->addEntity();
  std::shared_ptr<olivera::Transform> ballTransform = ball->addComponent<olivera::Transform>();
  std::shared_ptr<olivera::Collision> ballCollision = ball->addComponent<olivera::Collision>(false);
  std::shared_ptr<PictureFireball> fireball = ball->addComponent<PictureFireball>(walk, rooms);

  //Picture
  std::shared_ptr<olivera::Entity> picture = engine->addEntity();
  std::shared_ptr<PicturePainter> painter = picture->addComponent<PicturePainter>(walk);

  //Text
  std::shared_ptr<olivera::Entity> textEntity = engine->addEntity();
  std::shared_ptr<olivera::TextScreen> textScreen = textEntity->addComponent<olivera::TextScreen>(textContext, "textScreenShader", "characters");
  textScreen->setColors(glm::vec3(29, 32, 33) / 255.0f, glm::vec3(89, 89, 89) / 255.0f, glm::vec3(235, 219, 178) / 255.0f, glm::vec3(236, 160, 93) / 255.0f);
  std::shared_ptr<PictureText> text = picture->addComponent<PictureText>(walk, textScreen);
  painter->setText(text, textContext);
  painter->setFireball(fireball);
  text->setFireball(fireball);

  PicturePage::walk = walk;
  PicturePage::text = text;
  PicturePage::fireball = fireball;
  PicturePage::painter = painter;

#ifndef __EMSCRIPTEN__
  //The page does this one step at a time, and says so
  engine->fillWindow();
  if (!painter->loadShaders())
  {
    throw std::exception();
  }
  fireball->setIsReady(painter->loadBall());
  painter->bake();
#endif

  engine->start();
}

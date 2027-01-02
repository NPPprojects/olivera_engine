#include "SneezeScene.h"
#include "SneezeSound.h"
#include "SneezeCamera.h"
#include "SneezeRidges.h"
#include "SneezeMarks.h"

#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

//What the page talks to
static std::weak_ptr<SneezeSound> pageSound;
static std::weak_ptr<SneezeCamera> pageCamera;
#endif

void SneezeScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);

  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("sneezeRidgeShader"), std::string("../resources/shaders/sneezeRidgeShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("sneezeMarkShader"), std::string("../resources/shaders/sneezeMarkShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Sound
  std::shared_ptr<olivera::Entity> soundEntity = engine->addEntity();
  std::shared_ptr<SneezeSound> sound = soundEntity->addComponent<SneezeSound>();

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<SneezeCamera> camera = cameraEntity->addComponent<SneezeCamera>(sound);

  //Landscape
  std::shared_ptr<olivera::Entity> landscape = engine->addEntity();
  std::shared_ptr<SneezeRidges> ridges = landscape->addComponent<SneezeRidges>("sneezeRidgeShader", sound, camera);
  std::shared_ptr<SneezeMarks> marks = landscape->addComponent<SneezeMarks>("sneezeMarkShader", sound, camera);

#ifdef __EMSCRIPTEN__
  pageSound = sound;
  pageCamera = camera;
#endif

  engine->prepareShaders();
  engine->start();
}

#ifdef __EMSCRIPTEN__
//The power of the sound for every frame and every step of pitch, frame after frame
extern "C" EMSCRIPTEN_KEEPALIVE void sneezeHear(const float* _power, int _frameCount, int _binCount, float _binWidth, float _frameLength, float _firstFrame)
{
  pageSound.lock()->hear(_power, _frameCount, _binCount, _binWidth, _frameLength, _firstFrame);
}

//0 before the sound, 1 while it plays, 2 when it's over and 3 for an example that nobody plays
extern "C" EMSCRIPTEN_KEEPALIVE void sneezeState(int _state)
{
  pageSound.lock()->setState(_state);
}

extern "C" EMSCRIPTEN_KEEPALIVE void sneezeTime(float _time)
{
  pageSound.lock()->setTime(_time);
}

//0 for a sneeze, 1 for you and 2 for the detector
extern "C" EMSCRIPTEN_KEEPALIVE void sneezeMark(int _lane, float _start, float _length, int _isRight)
{
  pageSound.lock()->addMark(_lane, _start, _length, _isRight != 0);
}

extern "C" EMSCRIPTEN_KEEPALIVE void sneezeUnmark()
{
  pageSound.lock()->clearMarks();
}

extern "C" EMSCRIPTEN_KEEPALIVE void sneezeColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  pageSound.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
}

extern "C" EMSCRIPTEN_KEEPALIVE void sneezeCalm(int _isCalm)
{
  pageSound.lock()->setIsCalm(_isCalm != 0);
}

//Whether the next frame would look the same, so the page can pause the scene
extern "C" EMSCRIPTEN_KEEPALIVE int sneezeIsStill()
{
  return pageSound.lock()->getIsStill() && pageCamera.lock()->getIsStill();
}

extern "C" EMSCRIPTEN_KEEPALIVE int sneezeRows()
{
  return pageCamera.lock()->getRowCount();
}

//The right end and the middle of five words in every row: high, low, Sneeze, You and Detector
extern "C" EMSCRIPTEN_KEEPALIVE float* sneezeLabels()
{
  return pageCamera.lock()->getLabels();
}
#endif

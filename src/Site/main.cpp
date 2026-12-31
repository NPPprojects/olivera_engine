#include "../Gym/GymScene.h"
#include "PictureScene.h"
#include "ModelScene.h"
#include "DuneScene.h"
#include "SkyScene.h"
#include "ChipsScene.h"
#include "WizardScene.h"
#include "MazeScene.h"
#include "SneezeScene.h"
#include "FilmScene.h"

#include <string>

#ifdef __APPLE__
#include <unistd.h>
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>

//The page stops a scene that nobody sees, and lets it go on later
extern "C" EMSCRIPTEN_KEEPALIVE void pauseScene()
{
  emscripten_pause_main_loop();
}

extern "C" EMSCRIPTEN_KEEPALIVE void resumeScene()
{
  emscripten_resume_main_loop();
}

//SDL only lets go of the keys when the whole window loses the focus, and not when another part of the page gets it
extern "C" EMSCRIPTEN_KEEPALIVE void letGoOfKeys()
{
  SDL_ResetKeyboard();
}
#endif

//The first argument is the name of the scene
int main(int _argc, char* _argv[])
{
  std::string name = "gym";
  if (_argc > 1)
  {
    name = _argv[1];
  }

#ifdef __APPLE__
  //Resource paths start from the bin folder, go there wherever the program was launched from
  char* binPath = SDL_GetBasePath();
  if (!binPath || chdir(binPath) != 0)
  {
    std::cout << "Failed to find the folder of the program" << std::endl;
  }
  SDL_free(binPath);
#endif

  //Before the scenes, because starting the video part of SDL forgets how they want their window
  SDL_Init(SDL_INIT_VIDEO);

  std::unique_ptr<olivera::Scene> scene;
  if (name == "picture")
  {
    scene = std::make_unique<PictureScene>();
  }
  else if (name == "model")
  {
    scene = std::make_unique<ModelScene>();
  }
  else if (name == "dune")
  {
    scene = std::make_unique<DuneScene>();
  }
  else if (name == "sky")
  {
    scene = std::make_unique<SkyScene>();
  }
  else if (name == "chips")
  {
    scene = std::make_unique<ChipsScene>();
  }
  else if (name == "wizard")
  {
    scene = std::make_unique<WizardScene>();
  }
  else if (name == "maze")
  {
    scene = std::make_unique<MazeScene>();
  }
  else if (name == "film")
  {
    scene = std::make_unique<FilmScene>();
  }
  else if (name == "sneeze")
  {
    scene = std::make_unique<SneezeScene>();
  }
  else
  {
    scene = std::make_unique<GymScene>();
  }

  scene->onInitialise(1500, 960);
  scene->sceneSetup();
  return 0;
}

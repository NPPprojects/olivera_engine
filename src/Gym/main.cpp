#include "GymScene.h"

#ifdef __APPLE__
#include <unistd.h>
#endif

int main()
{
#ifdef __APPLE__
  //Resource paths start from the bin folder, go there wherever the program was launched from
  char* binPath = SDL_GetBasePath();
  if (!binPath || chdir(binPath) != 0)
  {
    std::cout << "Failed to find the folder of the program" << std::endl;
  }
  SDL_free(binPath);
#endif

  std::unique_ptr<GymScene> gym = std::make_unique<GymScene>();
  gym->onInitialise(1500, 960);
  gym->sceneSetup();
  return 0;
}

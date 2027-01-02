#include "Component.h"
#include "Environment.h"
#include <SDL2/SDL.h>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace olivera
{
  double Environment::getSeconds()
  {
#ifdef __EMSCRIPTEN__
    //When the screen shows this frame, and not when the code got to run. Whole milliseconds would show as a tremble:
    //a frame of a screen with 90 a second would last 11 of them, or 12
    return EM_ASM_DOUBLE({ return Module['frameTime'] ?? document.timeline.currentTime ?? performance.now(); }) / 1000.0;
#else
    return SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
#endif
  }

  float Environment::getDeltaTime()
  {
    return deltaTime;
  }

  void Environment::initialise() 
  {
    lastTime = getSeconds();
    deltaTime = 0.0f;
    idealTime = 1.0f / 60.0f;
  }
  void Environment::tick() 
  {
    double time = getSeconds();
    deltaTime = time - lastTime;
    lastTime = time;
#ifndef __EMSCRIPTEN__
    //The browser decides when the next frame starts
    if (idealTime > deltaTime)
    {
      // Sleep off remaining time
      SDL_Delay((idealTime - deltaTime) * 1000.0f);
    }
#endif
  }
}
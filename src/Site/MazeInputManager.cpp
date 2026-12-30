#include "MazeInputManager.h"
#include "MazeBreeder.h"
#include "MazeRace.h"
#include "MazeTable.h"
#include "MazeWalls.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<MazeInputManager> MazeInputManager::pageInput;

void MazeInputManager::onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeWalls> _walls, std::shared_ptr<MazeTable> _table)
{
  core = getCore();
  race = _race;
  walls = _walls;
  table = _table;
  isPressed = false;
}

void MazeInputManager::onTick()
{
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_RIGHT)
    {
      walls.lock()->choose(0);
    }
    if (key == SDL_SCANCODE_DOWN)
    {
      walls.lock()->choose(1);
    }
    if (key == SDL_SCANCODE_LEFT)
    {
      walls.lock()->choose(2);
    }
    if (key == SDL_SCANCODE_UP)
    {
      walls.lock()->choose(3);
    }
  }

  //Once for each time a key goes up, because one that is held down is reported again and again
  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_SPACE)
    {
      walls.lock()->toggle();
    }
    if (key == SDL_SCANCODE_RETURN)
    {
      race.lock()->press();
    }
    if (key == SDL_SCANCODE_N)
    {
      race.lock()->startNewMaze();
    }
  }

#ifndef __EMSCRIPTEN__
  //Without a page around it the mouse comes from the window
  int x, y;
  bool isHeld = (SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
  glm::vec2 pixel = glm::vec2(x, y);
  if (isHeld == true && !isPressed)
  {
    walls.lock()->press(pixel);
  }
  else if (isHeld == true)
  {
    walls.lock()->drag(pixel);
  }
  else
  {
    walls.lock()->release();
  }
  isPressed = isHeld;
#endif
}

int* MazeInputManager::getState()
{
  std::shared_ptr<MazeRace> current = race.lock();
  std::shared_ptr<MazeBreeder> breeder = current->getBreeder();
  state[0] = current->getPhase();
  state[1] = current->getIsAlone();
  state[2] = current->getShortest();
  state[3] = breeder->getGeneration();
  state[4] = breeder->getBestLeft();
  state[5] = breeder->getStepsPerGeneration();
  state[6] = current->getRaceNumber();
  for (int i = 0; i < 3; i++)
  {
    state[7 + i * 3] = current->getSolver(i)->getLooked();
    state[8 + i * 3] = current->getSolver(i)->getIsDone();
    state[9 + i * 3] = current->getSolver(i)->getRoute().size() - 1;
  }
  state[16] = -1;
  if (walls.lock()->getIsChosen() == true)
  {
    state[16] = walls.lock()->getChosenDirection();
  }
  state[17] = walls.lock()->getChosenCell();
  state[18] = walls.lock()->getIsChosenWall();
  return state;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void mazeNew(int _size, unsigned int _seed)
{
  MazeInputManager::pageInput.lock()->race.lock()->startNewMaze(_size, _seed);
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeAnother()
{
  MazeInputManager::pageInput.lock()->race.lock()->startNewMaze();
}

//Start, pause, go on, or start again when it is over
extern "C" EMSCRIPTEN_KEEPALIVE void mazeGo()
{
  MazeInputManager::pageInput.lock()->race.lock()->press();
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  MazeInputManager::pageInput.lock()->table.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeCalm(int _isCalm)
{
  MazeInputManager::pageInput.lock()->race.lock()->setIsCalm(_isCalm != 0);
}

//Places are in pixels of the canvas, from its top left
extern "C" EMSCRIPTEN_KEEPALIVE void mazePress(float _x, float _y)
{
  MazeInputManager::pageInput.lock()->walls.lock()->press(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeDrag(float _x, float _y)
{
  MazeInputManager::pageInput.lock()->walls.lock()->drag(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeRelease()
{
  MazeInputManager::pageInput.lock()->walls.lock()->release();
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeHover(float _x, float _y)
{
  MazeInputManager::pageInput.lock()->walls.lock()->hover(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void mazeLeave()
{
  MazeInputManager::pageInput.lock()->walls.lock()->clearChoice();
}

//19 whole numbers, see MazeInputManager::getState
extern "C" EMSCRIPTEN_KEEPALIVE int* mazeState()
{
  return MazeInputManager::pageInput.lock()->getState();
}
#endif

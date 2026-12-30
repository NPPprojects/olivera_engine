#include "MazeRace.h"
#include "MazeBreeder.h"
#include "MazeGrid.h"
#include "MazeRandom.h"
#include "MazeSearch.h"

#include <algorithm>
#include <cmath>

const int MazeRace::PACE;

void MazeRace::onInitialise()
{
  core = getCore();
  raceNumber = 0;
  isCalm = false;
  startNewMaze(14, 2019);
}

void MazeRace::startNewMaze(int _size, unsigned int _seed)
{
  random = std::make_shared<MazeRandom>(_seed);
  grid = std::make_shared<MazeGrid>(_size, random);
  reset();
}

void MazeRace::startNewMaze()
{
  grid = std::make_shared<MazeGrid>(grid->getSize(), random);
  reset();
}

void MazeRace::reset()
{
  dijkstra = std::make_shared<MazeSearch>(grid, false);
  aStar = std::make_shared<MazeSearch>(grid, true);
  breeder = std::make_shared<MazeBreeder>(grid, random);
  phase = READY;
  owed = 0.0;
  alone = 0.0;
  raceNumber++;

  std::shared_ptr<MazeSearch> test = std::make_shared<MazeSearch>(grid, true);
  while (!test->getIsDone())
  {
    test->step();
  }
  shortest = std::max((int)test->getRoute().size() - 1, 0);
}

void MazeRace::setWall(int _side, int _cell, bool _isWall)
{
  if (grid->isWall(_side, _cell) != _isWall)
  {
    grid->setWall(_side, _cell, _isWall);
    reset();
  }
}

void MazeRace::press()
{
  if (phase == RUNNING)
  {
    phase = PAUSED;
    return;
  }

  if (phase == OVER)
  {
    reset();
  }
  phase = RUNNING;
}

void MazeRace::step()
{
  dijkstra->step();
  aStar->step();
  breeder->step();
}

void MazeRace::onTick()
{
  if (phase != RUNNING)
  {
    return;
  }

  double pace = PACE;
  if (dijkstra->getIsDone() == true && aStar->getIsDone() == true)
  {
    //Nobody left to be fair to
    alone += getDeltaTime();
    pace = std::min(PACE * std::pow(2.0, alone / 0.35), breeder->getStepsPerGeneration() * 10.0);
  }

  owed += getDeltaTime() * pace;
  while (owed >= 1.0 && (!dijkstra->getIsDone() || !aStar->getIsDone() || !breeder->getIsDone()))
  {
    step();
    owed -= 1.0;
  }

  if (dijkstra->getIsDone() == true && aStar->getIsDone() == true && breeder->getIsDone() == true)
  {
    phase = OVER;
  }
}

std::shared_ptr<MazeGrid> MazeRace::getGrid()
{
  return grid;
}

std::shared_ptr<MazeSolver> MazeRace::getSolver(int _index)
{
  if (_index == 2)
  {
    return breeder;
  }
  return getSearch(_index);
}

std::shared_ptr<MazeSearch> MazeRace::getSearch(int _index)
{
  if (_index == 1)
  {
    return aStar;
  }
  return dijkstra;
}

std::shared_ptr<MazeBreeder> MazeRace::getBreeder()
{
  return breeder;
}

MazeRace::Phase MazeRace::getPhase()
{
  return phase;
}

bool MazeRace::getIsAlone()
{
  return alone > 0.0;
}

int MazeRace::getShortest()
{
  return shortest;
}

int MazeRace::getRaceNumber()
{
  return raceNumber;
}

bool MazeRace::getIsCalm()
{
  return isCalm;
}

void MazeRace::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

float MazeRace::getDeltaTime()
{
  return std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
}

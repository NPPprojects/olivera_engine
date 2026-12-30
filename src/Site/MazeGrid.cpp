#include "MazeGrid.h"
#include "MazeRandom.h"

#include <algorithm>
#include <cstdlib>

MazeGrid::MazeGrid(int _size, std::shared_ptr<MazeRandom> _random)
{
  size = _size;
  right = std::vector<bool>(size * size, true);
  down = std::vector<bool>(size * size, true);

  std::vector<bool> visited(size * size, false);
  std::vector<int> live;
  live.push_back(_random->nextBelow(size * size));
  visited.at(live.at(0)) = true;

  //Mostly dig on from the newest cell, sometimes from any
  while (!live.empty())
  {
    int index = live.size() - 1;
    if (_random->next() >= 0.7)
    {
      index = _random->nextBelow(live.size());
    }

    int cell = live.at(index);
    std::vector<int> ways;
    for (int direction = 0; direction < 4; direction++)
    {
      bool isInside = true;
      if (direction == 0)
      {
        isInside = cell % size < size - 1;
      }
      else if (direction == 1)
      {
        isInside = cell / size < size - 1;
      }
      else if (direction == 2)
      {
        isInside = cell % size > 0;
      }
      else
      {
        isInside = cell / size > 0;
      }

      if (isInside == true && !visited.at(move(cell, direction)))
      {
        ways.push_back(direction);
      }
    }

    if (ways.empty())
    {
      live.erase(live.begin() + index);
      continue;
    }

    int direction = ways.at(_random->nextBelow(ways.size()));
    int next = move(cell, direction);
    open(cell, direction);
    visited.at(next) = true;
    live.push_back(next);
  }

  //Up to here there is one way only, so knock out some walls
  int remaining = (int)(size * size * 0.14);
  while (remaining > 0)
  {
    int cell = _random->nextBelow(size * size);
    int side = _random->nextBelow(2);
    int position = cell % size;
    if (side == 1)
    {
      position = cell / size;
    }

    if (position < size - 1 && isWall(side, cell) == true)
    {
      setWall(side, cell, false);
      remaining--;
    }
  }
}

int MazeGrid::getSize()
{
  return size;
}

int MazeGrid::getStart()
{
  return 0;
}

int MazeGrid::getExit()
{
  return size * size - 1;
}

bool MazeGrid::canGo(int _cell, int _direction)
{
  int column = _cell % size;
  int row = _cell / size;

  if (_direction == 0)
  {
    return column < size - 1 && !right[_cell];
  }
  if (_direction == 1)
  {
    return row < size - 1 && !down[_cell];
  }
  if (_direction == 2)
  {
    return column > 0 && !right[_cell - 1];
  }
  return row > 0 && !down[_cell - size];
}

int MazeGrid::move(int _cell, int _direction)
{
  if (_direction == 0)
  {
    return _cell + 1;
  }
  if (_direction == 1)
  {
    return _cell + size;
  }
  if (_direction == 2)
  {
    return _cell - 1;
  }
  return _cell - size;
}

int MazeGrid::measureApart(int _first, int _second)
{
  return std::abs(_first % size - _second % size) + std::abs(_first / size - _second / size);
}

bool MazeGrid::isWall(int _side, int _cell)
{
  if (_side == 0)
  {
    return right.at(_cell);
  }
  return down.at(_cell);
}

void MazeGrid::setWall(int _side, int _cell, bool _isWall)
{
  if (_side == 0)
  {
    right.at(_cell) = _isWall;
  }
  else
  {
    down.at(_cell) = _isWall;
  }
}

void MazeGrid::open(int _cell, int _direction)
{
  int first = std::min(_cell, move(_cell, _direction));
  setWall(_direction % 2, first, false);
}

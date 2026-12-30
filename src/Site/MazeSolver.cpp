#include "MazeSolver.h"

MazeSolver::MazeSolver(std::shared_ptr<MazeGrid> _grid)
{
  grid = _grid;
  isDone = false;
  looked = 0;
  currentCell = -1;
}

bool MazeSolver::getIsDone()
{
  return isDone;
}

int MazeSolver::getLooked()
{
  return looked;
}

int MazeSolver::getCurrentCell()
{
  return currentCell;
}

const std::vector<int>& MazeSolver::getRoute()
{
  return route;
}

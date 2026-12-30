#include "MazeSearch.h"
#include "MazeGrid.h"

MazeSearch::MazeSearch(std::shared_ptr<MazeGrid> _grid, bool _isGuessing) : MazeSolver(_grid)
{
  isGuessing = _isGuessing;
  int count = grid->getSize() * grid->getSize();
  distances = std::vector<int>(count, 1000000000);
  origins = std::vector<int>(count, -1);
  order = std::vector<int>(count, -1);
  addCandidate(grid->getStart(), 0);
}

void MazeSearch::addCandidate(int _cell, int _distance)
{
  distances.at(_cell) = _distance;

  Candidate candidate;
  candidate.cell = _cell;
  candidate.distance = _distance;
  candidate.total = _distance;
  if (isGuessing == true)
  {
    candidate.total += grid->measureApart(_cell, grid->getExit());
  }
  candidates.push_back(candidate);
}

bool MazeSearch::isBetter(int _index, int _best)
{
  if (_best < 0 || candidates.at(_index).total < candidates.at(_best).total)
  {
    return true;
  }
  return isGuessing == true && candidates.at(_index).total == candidates.at(_best).total && candidates.at(_index).distance > candidates.at(_best).distance;
}

void MazeSearch::step()
{
  if (isDone == true)
  {
    return;
  }

  int best = -1;
  for (int i = 0; i < candidates.size(); i++)
  {
    if (order.at(candidates.at(i).cell) == -1 && isBetter(i, best) == true)
    {
      best = i;
    }
  }

  //Every cell that can be reached was looked at
  if (best < 0)
  {
    isDone = true;
    currentCell = -1;
    return;
  }

  Candidate chosen = candidates.at(best);
  candidates.erase(candidates.begin() + best);
  order.at(chosen.cell) = looked;
  looked++;
  currentCell = chosen.cell;

  if (chosen.cell == grid->getExit())
  {
    //Walk back to the way in
    for (int cell = chosen.cell; cell != -1; cell = origins.at(cell))
    {
      route.insert(route.begin(), cell);
    }
    isDone = true;
    return;
  }

  for (int direction = 0; direction < 4; direction++)
  {
    if (grid->canGo(chosen.cell, direction) == true)
    {
      int next = grid->move(chosen.cell, direction);
      if (chosen.distance + 1 < distances.at(next))
      {
        origins.at(next) = chosen.cell;
        addCandidate(next, chosen.distance + 1);
      }
    }
  }
}

int MazeSearch::getOrder(int _cell)
{
  return order.at(_cell);
}

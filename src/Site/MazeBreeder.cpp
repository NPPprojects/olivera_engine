#include "MazeBreeder.h"
#include "MazeGrid.h"
#include "MazeRandom.h"

const int MazeBreeder::CROWD;
const int MazeBreeder::LAST;

MazeBreeder::MazeBreeder(std::shared_ptr<MazeGrid> _grid, std::shared_ptr<MazeRandom> _random) : MazeSolver(_grid)
{
  random = _random;
  geneCount = grid->getSize() * 6;
  generation = 1;
  walker = 0;
  gene = 0;
  shownBest = -1;
  bestLeft = 0;
  currentCell = grid->getStart();
  trail.push_back(currentCell);

  for (int i = 0; i < CROWD; i++)
  {
    std::vector<unsigned char> genes;
    for (int j = 0; j < geneCount; j++)
    {
      genes.push_back(random->nextBelow(4));
    }
    crowd.push_back(genes);
  }
}

const std::vector<unsigned char>& MazeBreeder::pickParent(double _sum)
{
  double chance = random->next() * _sum;
  for (int i = 0; i < ranked.size(); i++)
  {
    chance -= fitness.at(i);
    if (chance <= 0.0)
    {
      return ranked.at(i);
    }
  }
  return ranked.at(0);
}

void MazeBreeder::breedNext()
{
  //Those that ended nearer come first, and equal ones stay in the order they walked
  ranked.clear();
  fitness.clear();
  double sum = 0.0;
  for (int distance = 0; distance <= grid->getSize() * 2; distance++)
  {
    for (int i = 0; i < left.size(); i++)
    {
      if (left.at(i) == distance)
      {
        double fit = 1.0 / ((1.0 + distance) * (1.0 + distance));
        ranked.push_back(crowd.at(i));
        fitness.push_back(fit);
        sum += fit;
      }
    }
  }

  //The two best live on as they are
  crowd.clear();
  crowd.push_back(ranked.at(0));
  crowd.push_back(ranked.at(1));
  while (crowd.size() < CROWD)
  {
    const std::vector<unsigned char>& first = pickParent(sum);
    const std::vector<unsigned char>& second = pickParent(sum);
    int cut = geneCount;
    if (random->next() < 0.7)
    {
      cut = random->nextBelow(geneCount);
    }

    std::vector<unsigned char> genes;
    for (int i = 0; i < geneCount; i++)
    {
      if (random->next() < 0.02)
      {
        genes.push_back(random->nextBelow(4));
      }
      else if (i < cut)
      {
        genes.push_back(first.at(i));
      }
      else
      {
        genes.push_back(second.at(i));
      }
    }
    crowd.push_back(genes);
  }

  trails.clear();
  left.clear();
  walker = 0;
}

void MazeBreeder::step()
{
  if (isDone == true)
  {
    return;
  }

  int direction = crowd.at(walker).at(gene);
  gene++;
  looked++;
  if (grid->canGo(currentCell, direction) == true)
  {
    currentCell = grid->move(currentCell, direction);
    trail.push_back(currentCell);
  }

  bool isOut = currentCell == grid->getExit();
  if (!isOut && gene < geneCount)
  {
    return;
  }

  trails.push_back(trail);
  left.push_back(grid->measureApart(currentCell, grid->getExit()));

  if (isOut == true || trails.size() == CROWD || generation == 1)
  {
    shownTrails = trails;
    shownBest = 0;
    for (int i = 1; i < left.size(); i++)
    {
      if (left.at(i) < left.at(shownBest))
      {
        shownBest = i;
      }
    }
    bestLeft = left.at(shownBest);
  }

  if (isOut == true)
  {
    route = trail;
    isDone = true;
    return;
  }

  gene = 0;
  walker++;
  if (trails.size() == CROWD)
  {
    if (generation == LAST)
    {
      isDone = true;
      return;
    }
    breedNext();
    generation++;
  }
  currentCell = grid->getStart();
  trail.clear();
  trail.push_back(currentCell);
}

int MazeBreeder::getGeneration()
{
  return generation;
}

int MazeBreeder::getStepsPerGeneration()
{
  return geneCount * CROWD;
}

const std::vector<int>& MazeBreeder::getTrail()
{
  return trail;
}

const std::vector<std::vector<int>>& MazeBreeder::getShownTrails()
{
  return shownTrails;
}

int MazeBreeder::getShownBest()
{
  return shownBest;
}

int MazeBreeder::getBestLeft()
{
  return bestLeft;
}

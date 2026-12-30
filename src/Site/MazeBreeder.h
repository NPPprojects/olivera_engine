#include "MazeSolver.h"

class MazeRandom;

//The genetic algorithm. A chromosome is a list of moves, and a move into a wall does nothing.
//Fitness is how near the last cell is to the way out
class MazeBreeder : public MazeSolver
{

public:
  MazeBreeder(std::shared_ptr<MazeGrid> _grid, std::shared_ptr<MazeRandom> _random);

  void step();

  int getGeneration();

  int getStepsPerGeneration();

  //Where the one that walks now has been
  const std::vector<int>& getTrail();

  //Where the last whole generation went. The first one shows while it is still walking
  const std::vector<std::vector<int>>& getShownTrails();

  int getShownBest();

  //How far from the way out the best of them ended
  int getBestLeft();

  static const int CROWD = 50;
  static const int LAST = 300;

private:
  void breedNext();

  const std::vector<unsigned char>& pickParent(double _sum);

  std::shared_ptr<MazeRandom> random;

  int geneCount;
  int generation;
  int walker;
  int gene;

  std::vector<std::vector<unsigned char>> crowd;
  std::vector<std::vector<int>> trails;
  std::vector<int> left;
  std::vector<int> trail;

  //The generation before, from the best to the worst
  std::vector<std::vector<unsigned char>> ranked;
  std::vector<double> fitness;

  std::vector<std::vector<int>> shownTrails;
  int shownBest;
  int bestLeft;
};

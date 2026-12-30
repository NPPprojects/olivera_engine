#include "MazeSolver.h"

//Dijkstra, and with a guess of what is left to go it is A*
class MazeSearch : public MazeSolver
{

public:
  MazeSearch(std::shared_ptr<MazeGrid> _grid, bool _isGuessing);

  void step();

  //When a cell was looked at, counted from 0, or -1
  int getOrder(int _cell);

private:
  struct Candidate
  {
    int cell;
    int distance;
    int total;
  };

  void addCandidate(int _cell, int _distance);

  //Compares two places in the list. A* takes the furthest along when both are as good
  bool isBetter(int _index, int _best);

  bool isGuessing;
  std::vector<int> distances;
  std::vector<int> origins;
  std::vector<int> order;
  std::vector<Candidate> candidates;
};

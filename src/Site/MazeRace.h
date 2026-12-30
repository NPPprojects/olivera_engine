#include <olivera/olivera.h>

class MazeGrid;

class MazeRandom;

class MazeSolver;

class MazeSearch;

class MazeBreeder;

//Dijkstra, A* and the genetic algorithm in the same maze, one cell at a time
class MazeRace : public olivera::Component
{

public:
  enum Phase
  {
    READY,
    RUNNING,
    PAUSED,
    OVER
  };

  void onInitialise();

  void onTick();

  void startNewMaze(int _size, unsigned int _seed);

  //Another maze of the same size
  void startNewMaze();

  //Start, pause, go on, or start again when it is over
  void press();

  //Everybody goes back to the start, because the maze is another one now
  void setWall(int _side, int _cell, bool _isWall);

  void step();

  std::shared_ptr<MazeGrid> getGrid();

  //0 is Dijkstra, 1 is A* and 2 the genetic one
  std::shared_ptr<MazeSolver> getSolver(int _index);

  std::shared_ptr<MazeSearch> getSearch(int _index);

  std::shared_ptr<MazeBreeder> getBreeder();

  Phase getPhase();

  //True once the other two are done, and the genetic one runs faster
  bool getIsAlone();

  //Length of the shortest route, 0 if there is no way out
  int getShortest();

  //Goes up by one each time that everybody goes back to the start
  int getRaceNumber();

  bool getIsCalm();

  void setIsCalm(bool _isCalm);

  //Seconds since the last frame, but never a jump
  float getDeltaTime();

  //Cells a second
  static const int PACE = 30;

private:
  void reset();

  std::weak_ptr<olivera::Core> core;

  std::shared_ptr<MazeGrid> grid;
  std::shared_ptr<MazeRandom> random;
  std::shared_ptr<MazeSearch> dijkstra;
  std::shared_ptr<MazeSearch> aStar;
  std::shared_ptr<MazeBreeder> breeder;

  Phase phase;
  double owed;
  double alone;
  int shortest;
  int raceNumber;
  bool isCalm;
};

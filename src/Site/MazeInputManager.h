#include <olivera/olivera.h>

class MazeRace;

class MazeTable;

class MazeWalls;

//Arrow keys choose a wall, space draws it or takes it away, Return starts the race and N makes another maze
class MazeInputManager : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeWalls> _walls, std::shared_ptr<MazeTable> _table);

  void onTick();

  //Everything the page writes down, as whole numbers
  int* getState();

  //The page around the canvas has the buttons and the pointer, and gets to the maze through this
  static std::weak_ptr<MazeInputManager> pageInput;

  std::weak_ptr<MazeRace> race;
  std::weak_ptr<MazeWalls> walls;
  std::weak_ptr<MazeTable> table;

private:
  std::weak_ptr<olivera::Core> core;

  bool isPressed;
  int state[24];
};

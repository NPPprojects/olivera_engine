#include <olivera/olivera.h>

class MazeRandom;

//A maze is size by size cells. The way in is the first cell, the way out the last
class MazeGrid
{

public:
  MazeGrid(int _size, std::shared_ptr<MazeRandom> _random);

  int getSize();

  int getStart();

  int getExit();

  //Directions are 0 right, 1 down, 2 left and 3 up
  bool canGo(int _cell, int _direction);

  int move(int _cell, int _direction);

  int measureApart(int _first, int _second);

  //Every inner wall is on the right of a cell (side 0) or below it (side 1)
  bool isWall(int _side, int _cell);

  void setWall(int _side, int _cell, bool _isWall);

private:
  void open(int _cell, int _direction);

  int size;
  std::vector<bool> right;
  std::vector<bool> down;
};

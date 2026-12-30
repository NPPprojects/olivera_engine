#ifndef MAZESOLVER_H
#define MAZESOLVER_H

#include <olivera/olivera.h>

class MazeGrid;

//What the three ways out of a maze have in common. One step is one cell looked at
class MazeSolver
{

public:
  MazeSolver(std::shared_ptr<MazeGrid> _grid);

  virtual ~MazeSolver() {}

  virtual void step() = 0;

  bool getIsDone();

  int getLooked();

  //The cell it looked at last, or -1
  int getCurrentCell();

  //From the way in to the way out, empty if there is none yet
  const std::vector<int>& getRoute();

protected:
  std::shared_ptr<MazeGrid> grid;

  bool isDone;
  int looked;
  int currentCell;
  std::vector<int> route;
};

#endif

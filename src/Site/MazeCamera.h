#include <olivera/olivera.h>

class MazeRace;

//Three cameras, one in front of each maze. They all see theirs from the same side, so that nobody looks further ahead
//than they are. A wide window has the mazes next to each other on one table, a narrow one below each other on three
class MazeCamera : public olivera::Component
{

public:
  struct Table
  {
    float left;
    float right;
    float back;
    float front;
  };

  void onInitialise(std::shared_ptr<MazeRace> _race);

  void onStart();

  void onTick();

  std::shared_ptr<olivera::CurrentCamera> getContext(int _index);

  //Draw into the part of the window that belongs to this maze
  void useViewport(int _index);

  //The table as this camera sees it, in cells from the middle of its maze
  Table getTable(int _index);

  //Which maze is at that place on the window, in pixels from the top left, or -1
  int findMaze(glm::vec2 _pixel);

  //The point at that height that shows at that place on the window, in cells from the top left of the maze
  glm::vec2 findCell(int _index, glm::vec2 _pixel, float _height);

  //Pixels of the window from one cell to the next, in the middle of a maze
  float getCellSize();

  //Cells between the walls outside and the edge of the board
  static const float MARGIN;

  //Of the board that the maze stands on
  static const float THICKNESS;

  //Cells from the edge of the board to the end of the table
  static const float REACH;

  static const float TABLE_THICKNESS;

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<MazeRace> race;
  std::vector<std::shared_ptr<olivera::CurrentCamera>> contexts;
};

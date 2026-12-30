#include <olivera/olivera.h>

class MazeRace;

class MazeCamera;

class MazeMesh;

//The walls of the maze, which stand on all three boards, and the place where the next one goes
class MazeWalls : public olivera::Component
{

public:
  struct Edge
  {
    int side;
    int cell;
  };

  void onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeCamera> _camera);

  void onTick();

  //Draws them with the shader that is in use
  void draw();

  //Draw a wall or take it away. The first one touched decides which of the two the whole stroke does
  void press(glm::vec2 _pixel);

  void drag(glm::vec2 _pixel);

  void release();

  //Show what a press would do there
  void hover(glm::vec2 _pixel);

  //Choose the wall on that side of the chosen cell, or go on to the next cell. Directions are those of MazeGrid
  void choose(int _direction);

  //Draw the chosen wall or take it away
  void toggle();

  void clearChoice();

  bool getIsChosen();

  //Only the keyboard chooses a cell and a direction, with the mouse the direction is -1
  int getChosenCell();

  int getChosenDirection();

  bool getIsChosenWall();

  std::shared_ptr<MazeRace> getRace();

  static const float HEIGHT;
  static const float HALF_WIDTH;

private:
  //The wall that shows at that place, false if there is none
  bool findWall(int _index, glm::vec2 _pixel, Edge &_edge);

  //The nearest place for an inner wall, false if a strict one isn't near enough
  bool findEdge(glm::vec2 _point, bool _isStrict, Edge &_edge);

  bool isOnBoard(glm::vec2 _point);

  //True if there is nothing on that side of the chosen cell but the wall outside
  bool isOutside(int _direction);

  void addWall(std::vector<float> &_vertices, Edge _edge, float _height, float _topMaterial, float _sideMaterial, float _wider);

  std::weak_ptr<MazeRace> race;
  std::weak_ptr<MazeCamera> camera;
  std::shared_ptr<MazeMesh> mesh;

  //How far up every wall is, from 0 to 1
  std::vector<float> heights[2];
  bool isChanged;

  bool isStroke;
  bool isDrawing;
  int strokeMaze;
  glm::vec2 strokePixel;

  bool isChosen;
  Edge chosen;
  int chosenCell;
  int chosenDirection;
};

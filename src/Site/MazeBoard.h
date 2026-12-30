#include <olivera/olivera.h>

class MazeCamera;

class MazeMesh;

class MazeRace;

class MazeTable;

class MazeWalls;

//One of the three mazes: the cells that were looked at, the routes and everybody who walks in it
class MazeBoard : public olivera::Component
{

public:
  void onInitialise(int _index, std::shared_ptr<MazeWalls> _walls, std::shared_ptr<MazeCamera> _camera, std::shared_ptr<MazeTable> _table);

  void onTick();

  void onDisplay();

private:
  //Everybody goes back to the start
  void reset();

  //A new generation to show, which walks its lists all at once if it isn't there yet
  void showGeneration(bool _isWalking);

  void updateGeneration();

  void updateFloor();

  void updateLines();

  void updateWalkers();

  void addLines(std::vector<float> &_lines, const std::vector<int>& _trail, glm::vec2 _offset);

  void markRoute(std::vector<unsigned char> &_texels, const std::vector<int>& _trail);

  //The middle of a cell, from the middle of the maze
  glm::vec2 findMiddle(int _cell);

  //Where somebody is who left the start that many cells ago
  glm::vec2 findPlace(const std::vector<int>& _trail, float _walked);

  void addWalker(glm::vec2 _place, float _size, bool _isInk, float _walked);

  //So that fifty of them don't walk on top of each other
  glm::vec2 getOffset(int _walker);

  void setShader(std::string _name);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<MazeRace> race;
  std::weak_ptr<MazeCamera> camera;
  std::weak_ptr<MazeTable> table;
  std::weak_ptr<MazeWalls> walls;
  std::shared_ptr<olivera::ShaderProgram> shader;

  std::shared_ptr<MazeMesh> floor;
  std::shared_ptr<MazeMesh> crowdLines;
  std::shared_ptr<MazeMesh> trailLine;
  std::shared_ptr<MazeMesh> figures;
  std::vector<float> walkers;
  GLuint cells;

  int index;
  int raceNumber;

  std::vector<std::vector<int>> trails;
  int best;
  bool isFinished;

  //Cells that everybody has walked since the generation started
  float walked;

  //Where the one that walks now shows, a little behind where it is
  glm::vec2 current;
};

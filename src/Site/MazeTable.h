#include <olivera/olivera.h>

class MazeCamera;

class MazeMesh;

class MazeRace;

//The paper, and the table on it that the mazes stand on
class MazeTable : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeCamera> _camera, std::string _shader);

  void onTick();

  void onDisplay();

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  glm::vec3 getPaper();

  glm::vec3 getInk();

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<MazeRace> race;
  std::weak_ptr<MazeCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::vector<std::shared_ptr<MazeMesh>> meshes;

  glm::vec3 paper;
  glm::vec3 ink;
};

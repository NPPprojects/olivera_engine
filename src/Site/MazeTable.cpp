#include "MazeTable.h"
#include "MazeCamera.h"
#include "MazeGrid.h"
#include "MazeMesh.h"
#include "MazeRace.h"

void MazeTable::onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeCamera> _camera, std::string _shader)
{
  core = getCore();
  race = _race;
  camera = _camera;
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_shader);
  setColors(glm::vec3(231, 230, 222) / 255.0f, glm::vec3(19, 18, 15) / 255.0f);

  for (int i = 0; i < 3; i++)
  {
    meshes.push_back(std::make_shared<MazeMesh>(std::vector<int>{ 3, 3, 2, 2, 1 }, std::vector<int>()));
  }
}

void MazeTable::onTick()
{
  float board = race.lock()->getGrid()->getSize() / 2.0f + MazeCamera::MARGIN;
  float top = -MazeCamera::THICKNESS;
  for (int i = 0; i < 3; i++)
  {
    MazeCamera::Table table = camera.lock()->getTable(i);
    std::vector<float> vertices;
    MazeMesh::addBox(vertices, glm::vec3(table.left, top - MazeCamera::TABLE_THICKNESS, table.back), glm::vec3(table.right, top, table.front), 0.0f, 1.0f);

    //The side of the board, the maze itself draws its top
    MazeMesh::addFace(vertices, glm::vec3(-board, top, board), glm::vec3(board * 2.0f, 0.0f, 0.0f), glm::vec3(0.0f, -top, 0.0f), 2.0f);
    meshes.at(i)->setVertices(vertices);
  }
}

void MazeTable::onDisplay()
{
  glClearColor(paper.r, paper.g, paper.b, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT);

  shader.lock()->useShader();
  shader.lock()->setVec3("paper", paper);
  shader.lock()->setVec3("ink", ink);
  shader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio());
  shader.lock()->setFloat("board", race.lock()->getGrid()->getSize() / 2.0f + MazeCamera::MARGIN);
  shader.lock()->setFloat("thickness", MazeCamera::THICKNESS);

  for (int i = 0; i < 3; i++)
  {
    camera.lock()->useViewport(i);
    shader.lock()->setFloat("cellSize", camera.lock()->getCellSize());
    shader.lock()->setMat4("projection", camera.lock()->getContext(i)->getProjection());
    shader.lock()->setMat4("view", camera.lock()->getContext(i)->getView());
    meshes.at(i)->draw();
  }
  glUseProgram(0);
}

void MazeTable::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

glm::vec3 MazeTable::getPaper()
{
  return paper;
}

glm::vec3 MazeTable::getInk()
{
  return ink;
}

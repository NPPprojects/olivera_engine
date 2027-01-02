#include "MazeScene.h"
#include "MazeBoard.h"
#include "MazeCamera.h"
#include "MazeInputManager.h"
#include "MazeRace.h"
#include "MazeTable.h"
#include "MazeWalls.h"

void MazeScene::sceneSetup()
{
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
  SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
  std::shared_ptr<olivera::Core> engine = olivera::Core::initialise(windowWidth, windowHeight);

  /**********************************************************SHADER RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::ShaderProgram>(std::string("mazeSolidShader"), std::string("../resources/shaders/mazeSolidShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("mazeFloorShader"), std::string("../resources/shaders/mazeFloorShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("mazeLineShader"), std::string("../resources/shaders/mazeLineShader.txt"));
  engine->getResources()->create<olivera::ShaderProgram>(std::string("mazeWalkerShader"), std::string("../resources/shaders/mazeWalkerShader.txt"));

  /**********************************************************SHADER RESOURCES*************************************************************************/

  //Race
  std::shared_ptr<olivera::Entity> raceEntity = engine->addEntity();
  std::shared_ptr<MazeRace> race = raceEntity->addComponent<MazeRace>();

  //Camera
  std::shared_ptr<olivera::Entity> cameraEntity = engine->addEntity();
  std::shared_ptr<MazeCamera> camera = cameraEntity->addComponent<MazeCamera>(race);

  //Table
  std::shared_ptr<olivera::Entity> tableEntity = engine->addEntity();
  std::shared_ptr<MazeTable> table = tableEntity->addComponent<MazeTable>(race, camera, "mazeSolidShader");

  //Walls
  std::shared_ptr<olivera::Entity> wallsEntity = engine->addEntity();
  std::shared_ptr<MazeWalls> walls = wallsEntity->addComponent<MazeWalls>(race, camera);
  std::shared_ptr<MazeInputManager> input = wallsEntity->addComponent<MazeInputManager>(race, walls, table);
  MazeInputManager::pageInput = input;

  //Dijkstra, A* and the genetic algorithm
  for (int i = 0; i < 3; i++)
  {
    std::shared_ptr<olivera::Entity> boardEntity = engine->addEntity();
    std::shared_ptr<MazeBoard> board = boardEntity->addComponent<MazeBoard>(i, walls, camera, table);
  }

  engine->prepareShaders();
  engine->start();
}

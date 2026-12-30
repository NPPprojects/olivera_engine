#include "MazeBoard.h"
#include "MazeBreeder.h"
#include "MazeCamera.h"
#include "MazeGrid.h"
#include "MazeMesh.h"
#include "MazeRace.h"
#include "MazeSearch.h"
#include "MazeTable.h"
#include "MazeWalls.h"

#include <algorithm>
#include <cmath>

void MazeBoard::onInitialise(int _index, std::shared_ptr<MazeWalls> _walls, std::shared_ptr<MazeCamera> _camera, std::shared_ptr<MazeTable> _table)
{
  core = getCore();
  index = _index;
  race = _walls->getRace();
  camera = _camera;
  table = _table;
  walls = _walls;
  raceNumber = 0;

  floor = std::make_shared<MazeMesh>(std::vector<int>{ 3, 3, 2, 2, 1 }, std::vector<int>());

  //A line is a flat strip, and each copy goes from one cell to the next
  std::vector<float> strip = { 0.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 0.0f, -1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
  crowdLines = std::make_shared<MazeMesh>(std::vector<int>{ 2 }, std::vector<int>{ 4 });
  crowdLines->setVertices(strip);
  trailLine = std::make_shared<MazeMesh>(std::vector<int>{ 2 }, std::vector<int>{ 4 });
  trailLine->setVertices(strip);

  //A pawn turned on a lathe: how far from the middle and how high each ring is
  const glm::vec2 rings[12] = { glm::vec2(0.27f, 0.0f), glm::vec2(0.27f, 0.10f), glm::vec2(0.19f, 0.18f), glm::vec2(0.15f, 0.34f), glm::vec2(0.13f, 0.52f), glm::vec2(0.17f, 0.56f), glm::vec2(0.14f, 0.60f), glm::vec2(0.17f, 0.67f), glm::vec2(0.21f, 0.78f), glm::vec2(0.18f, 0.90f), glm::vec2(0.10f, 0.97f), glm::vec2(0.0f, 1.0f) };
  const int sides = 14;
  std::vector<float> vertices;
  for (int i = 0; i < 11; i++)
  {
    glm::vec2 slope = glm::normalize(glm::vec2(rings[i + 1].y - rings[i].y, rings[i].x - rings[i + 1].x));
    for (int j = 0; j < sides; j++)
    {
      const glm::ivec2 corners[6] = { glm::ivec2(0, 0), glm::ivec2(1, 1), glm::ivec2(1, 0), glm::ivec2(0, 0), glm::ivec2(0, 1), glm::ivec2(1, 1) };
      for (glm::ivec2 corner : corners)
      {
        float turn = glm::radians(360.0f) * (j + corner.x) / sides;
        glm::vec2 ring = rings[i + corner.y];
        std::vector<float> vertex = { ring.x * std::cos(turn), ring.y, ring.x * std::sin(turn), slope.x * std::cos(turn), slope.y, slope.x * std::sin(turn) };
        vertices.insert(vertices.end(), vertex.begin(), vertex.end());
      }
    }
  }
  figures = std::make_shared<MazeMesh>(std::vector<int>{ 3, 3 }, std::vector<int>{ 4, 1 });
  figures->setVertices(vertices);

  //What happened in each cell goes to the shader as a small picture
  glGenTextures(1, &cells);
  glBindTexture(GL_TEXTURE_2D, cells);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glBindTexture(GL_TEXTURE_2D, 0);
}

glm::vec2 MazeBoard::findMiddle(int _cell)
{
  int size = race.lock()->getGrid()->getSize();
  return glm::vec2(_cell % size + 0.5f, _cell / size + 0.5f) - size / 2.0f;
}

glm::vec2 MazeBoard::findPlace(const std::vector<int>& _trail, float _walked)
{
  int last = _trail.size() - 1;
  float walkedHere = glm::clamp(_walked, 0.0f, (float)last);
  int from = std::floor(walkedHere);
  return glm::mix(findMiddle(_trail.at(from)), findMiddle(_trail.at(std::min(from + 1, last))), walkedHere - from);
}

glm::vec2 MazeBoard::getOffset(int _walker)
{
  return glm::vec2(_walker * 5 % 9 - 4, _walker * 7 % 9 - 4) / 4.0f * 0.30f;
}

void MazeBoard::reset()
{
  raceNumber = race.lock()->getRaceNumber();
  trails.clear();
  best = -1;
  isFinished = false;
  walked = 0.0f;
  current = findMiddle(race.lock()->getGrid()->getStart());
  updateLines();

  int size = race.lock()->getGrid()->getSize();
  float half = size / 2.0f + MazeCamera::MARGIN;
  std::vector<float> vertices;
  MazeMesh::addFace(vertices, glm::vec3(-half, 0.0f, half), glm::vec3(half * 2.0f, 0.0f, 0.0f), glm::vec3(0.0f, 0.0f, -half * 2.0f), 0.0f);
  floor->setVertices(vertices);
}

void MazeBoard::showGeneration(bool _isWalking)
{
  trails = race.lock()->getBreeder()->getShownTrails();
  best = race.lock()->getBreeder()->getShownBest();
  walked = 0.0f;
  if (!_isWalking || race.lock()->getIsCalm() == true)
  {
    walked = 1000.0f;
  }
  updateLines();
}

void MazeBoard::updateGeneration()
{
  std::shared_ptr<MazeBreeder> breeder = race.lock()->getBreeder();
  if (breeder->getIsDone() == true)
  {
    //The last one walks once more, with the one who got out among them
    if (!isFinished)
    {
      showGeneration(true);
    }
    return;
  }

  if (breeder->getGeneration() == 1)
  {
    //They walk one after another, and stay where they end
    if (trails.size() != breeder->getShownTrails().size())
    {
      showGeneration(false);
    }
    return;
  }

  //From here a generation takes less time than its walk. Show one until everybody has arrived, then the newest
  int longest = 0;
  for (const std::vector<int>& trail : trails)
  {
    longest = std::max(longest, (int)trail.size());
  }
  if (walked > longest + MazeRace::PACE * 0.4f && walked < 1000.0f)
  {
    showGeneration(true);
  }
  else if (walked >= 1000.0f + MazeRace::PACE)
  {
    showGeneration(true);
  }
}

void MazeBoard::onTick()
{
  if (raceNumber != race.lock()->getRaceNumber())
  {
    reset();
  }

  std::shared_ptr<MazeSolver> solver = race.lock()->getSolver(index);
  if (index == 2)
  {
    updateGeneration();
  }
  if (solver->getIsDone() == true && !isFinished)
  {
    isFinished = true;
    if (index != 2 && race.lock()->getIsCalm() == true)
    {
      walked = 1000.0f;
    }
  }

  //Once it is done, whoever got out walks the route, even if the race goes on or stops
  bool isWalking = isFinished == true || (index == 2 && race.lock()->getPhase() == MazeRace::RUNNING);
  if (isWalking == true)
  {
    walked += race.lock()->getDeltaTime() * MazeRace::PACE;
  }

  updateFloor();
  updateWalkers();
}

void MazeBoard::markRoute(std::vector<unsigned char> &_texels, const std::vector<int>& _trail)
{
  int size = race.lock()->getGrid()->getSize();
  for (int i = 0; i < _trail.size(); i++)
  {
    _texels.at(_trail.at(i) * 4 + 1) |= 16;
    if (i > 0)
    {
      int step = _trail.at(i) - _trail.at(i - 1);
      int direction = 0;
      if (step == size)
      {
        direction = 1;
      }
      else if (step == -1)
      {
        direction = 2;
      }
      else if (step == -size)
      {
        direction = 3;
      }
      _texels.at(_trail.at(i - 1) * 4 + 1) |= 1 << direction;
      _texels.at(_trail.at(i) * 4 + 1) |= 1 << ((direction + 2) % 4);
    }
  }
}

void MazeBoard::updateFloor()
{
  //Red is how early a cell was looked at, from 1 to 5, green is where the bold line goes from there
  int size = race.lock()->getGrid()->getSize();
  std::vector<unsigned char> texels(size * size * 4, 0);

  if (index != 2)
  {
    for (int cell = 0; cell < size * size; cell++)
    {
      int order = race.lock()->getSearch(index)->getOrder(cell);
      if (order != -1)
      {
        texels.at(cell * 4) = 1 + std::min(4, order * 5 / (size * size));
      }
    }
    markRoute(texels, race.lock()->getSolver(index)->getRoute());
  }
  else if (best != -1)
  {
    markRoute(texels, trails.at(best));
  }

  glBindTexture(GL_TEXTURE_2D, cells);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, size, size, 0, GL_RGBA, GL_UNSIGNED_BYTE, texels.data());
  glBindTexture(GL_TEXTURE_2D, 0);
}

void MazeBoard::addLines(std::vector<float> &_lines, const std::vector<int>& _trail, glm::vec2 _offset)
{
  for (int i = 1; i < _trail.size(); i++)
  {
    glm::vec2 from = findMiddle(_trail.at(i - 1)) + _offset;
    glm::vec2 to = findMiddle(_trail.at(i)) + _offset;
    std::vector<float> line = { from.x, from.y, to.x, to.y };
    _lines.insert(_lines.end(), line.begin(), line.end());
  }
}

void MazeBoard::updateLines()
{
  std::vector<float> lines;
  for (int i = 0; i < trails.size(); i++)
  {
    if (i != best)
    {
      addLines(lines, trails.at(i), getOffset(i));
    }
  }
  crowdLines->setCopies(lines);
}

void MazeBoard::addWalker(glm::vec2 _place, float _size, bool _isInk, float _walked)
{
  //A small hop on every cell
  float height = 0.0f;
  if (!race.lock()->getIsCalm())
  {
    height = std::abs(std::sin(_walked * glm::radians(180.0f))) * 0.12f;
  }

  std::vector<float> walker = { _place.x, height, _place.y, _size, (float)_isInk };
  walkers.insert(walkers.end(), walker.begin(), walker.end());
}

void MazeBoard::updateWalkers()
{
  walkers.clear();
  std::shared_ptr<MazeSolver> solver = race.lock()->getSolver(index);
  std::vector<float> trailLines;

  for (int i = 0; i < trails.size(); i++)
  {
    float last = trails.at(i).size() - 1;
    float here = std::min(walked, last);
    if (i != best)
    {
      addWalker(findPlace(trails.at(i), here) + getOffset(i), 0.62f, false, here);
    }
  }

  if (index == 2 && best != -1)
  {
    float here = std::min(walked, trails.at(best).size() - 1.0f);
    addWalker(findPlace(trails.at(best), here), 1.0f, true, here);
  }
  else if (index != 2 && !solver->getRoute().empty())
  {
    float here = std::min(walked, solver->getRoute().size() - 1.0f);
    addWalker(findPlace(solver->getRoute(), here), 1.0f, true, here);
  }

  //The one that looks at a cell now
  bool isShown = !solver->getIsDone();
  if (index == 2 && race.lock()->getBreeder()->getGeneration() > 1)
  {
    isShown = false;
  }
  if (isShown == true)
  {
    glm::vec2 wanted = current;
    if (solver->getCurrentCell() != -1)
    {
      wanted = findMiddle(solver->getCurrentCell());
    }

    //Walk to the next cell, but don't slide through the maze to one far away
    if (race.lock()->getIsCalm() == true || glm::length(wanted - current) > 1.5f)
    {
      current = wanted;
    }
    current += (wanted - current) * (1.0f - std::exp(-30.0f * race.lock()->getDeltaTime()));
    if (glm::length(wanted - current) < 0.01f)
    {
      current = wanted;
    }
    addWalker(current, 1.0f, true, 0.0f);

    if (index == 2)
    {
      addLines(trailLines, race.lock()->getBreeder()->getTrail(), glm::vec2(0.0f));
    }
  }
  trailLine->setCopies(trailLines);
  figures->setCopies(walkers);
}

void MazeBoard::setShader(std::string _name)
{
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_name);
  shader->useShader();
  shader->setMat4("projection", camera.lock()->getContext(index)->getProjection());
  shader->setMat4("view", camera.lock()->getContext(index)->getView());
  shader->setVec3("paper", table.lock()->getPaper());
  shader->setVec3("ink", table.lock()->getInk());
  shader->setFloat("pixelRatio", core.lock()->getPixelRatio());
  glm::vec4 viewport = camera.lock()->getContext(index)->getViewport();
  shader->setVec2("screen", viewport.z, viewport.w);
}

void MazeBoard::onDisplay()
{
  camera.lock()->useViewport(index);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);

  //Floor
  setShader("mazeFloorShader");
  shader->setInt("cells", 0);
  shader->setInt("size", race.lock()->getGrid()->getSize());
  shader->setFloat("cellSize", camera.lock()->getCellSize());
  shader->setBool("isRoute", false);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, cells);
  floor->draw();

  //The trails lie flat on the floor, so whatever comes later is on top
  glDepthFunc(GL_LEQUAL);
  glDepthMask(GL_FALSE);
  setShader("mazeLineShader");
  shader->setFloat("lineWidth", 1.0f);
  shader->setBool("isDotted", true);
  crowdLines->draw();

  setShader("mazeFloorShader");
  shader->setBool("isRoute", true);
  floor->draw();

  setShader("mazeLineShader");
  shader->setFloat("lineWidth", 1.5f);
  shader->setBool("isDotted", false);
  trailLine->draw();
  glDepthMask(GL_TRUE);
  glDepthFunc(GL_LESS);
  glDisable(GL_BLEND);
  glBindTexture(GL_TEXTURE_2D, 0);

  setShader("mazeSolidShader");
  walls.lock()->draw();

  //Everybody a little bigger and only the back of them, so that just the edges stick out
  setShader("mazeWalkerShader");
  shader->setFloat("lineWidth", 1.2f);
  glCullFace(GL_FRONT);
  figures->draw();
  glCullFace(GL_BACK);
  shader->setFloat("lineWidth", 0.0f);
  figures->draw();
  glUseProgram(0);
}

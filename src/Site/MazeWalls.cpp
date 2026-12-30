#include "MazeWalls.h"
#include "MazeCamera.h"
#include "MazeGrid.h"
#include "MazeMesh.h"
#include "MazeRace.h"

#include <algorithm>
#include <cmath>

const float MazeWalls::HEIGHT = 0.36f;
const float MazeWalls::HALF_WIDTH = 0.085f;

void MazeWalls::onInitialise(std::shared_ptr<MazeRace> _race, std::shared_ptr<MazeCamera> _camera)
{
  race = _race;
  camera = _camera;
  mesh = std::make_shared<MazeMesh>(std::vector<int>{ 3, 3, 2, 2, 1 }, std::vector<int>());
  isChanged = true;
  isStroke = false;
  isDrawing = false;
  strokeMaze = 0;
  isChosen = false;
  chosen.side = 0;
  chosen.cell = 0;
  chosenCell = 0;
  chosenDirection = -1;
}

void MazeWalls::addWall(std::vector<float> &_vertices, Edge _edge, float _height, float _topMaterial, float _sideMaterial, float _wider)
{
  int size = race.lock()->getGrid()->getSize();
  float x = _edge.cell % size - size / 2.0f;
  float z = _edge.cell / size - size / 2.0f;
  float half = HALF_WIDTH + _wider;

  if (_edge.side == 0)
  {
    MazeMesh::addBox(_vertices, glm::vec3(x + 1.0f - half, 0.0f, z - half), glm::vec3(x + 1.0f + half, _height, z + 1.0f + half), _topMaterial, _sideMaterial);
  }
  else
  {
    MazeMesh::addBox(_vertices, glm::vec3(x - half, 0.0f, z + 1.0f - half), glm::vec3(x + 1.0f + half, _height, z + 1.0f + half), _topMaterial, _sideMaterial);
  }
}

void MazeWalls::onTick()
{
  std::shared_ptr<MazeGrid> grid = race.lock()->getGrid();
  int size = grid->getSize();
  int count = size * size;

  //Another size starts with everything in place
  bool isNew = heights[0].size() != count;
  float share = 1.0f - std::exp(-12.0f * race.lock()->getDeltaTime());
  if (isNew == true || race.lock()->getIsCalm() == true)
  {
    share = 1.0f;
  }

  for (int side = 0; side < 2; side++)
  {
    if (isNew == true)
    {
      heights[side] = std::vector<float>(count, 0.0f);
      isChanged = true;
    }
    for (int cell = 0; cell < count; cell++)
    {
      int position = cell % size;
      if (side == 1)
      {
        position = cell / size;
      }

      float wanted = 0.0f;
      if (position < size - 1 && grid->isWall(side, cell) == true)
      {
        wanted = 1.0f;
      }

      float &height = heights[side].at(cell);
      if (height != wanted)
      {
        height += (wanted - height) * share;
        if (std::abs(wanted - height) < 0.01f)
        {
          height = wanted;
        }
        isChanged = true;
      }
    }
  }

  if (!isChanged)
  {
    return;
  }
  isChanged = false;

  std::vector<float> vertices;
  for (int side = 0; side < 2; side++)
  {
    for (int cell = 0; cell < count; cell++)
    {
      if (heights[side].at(cell) > 0.0f)
      {
        Edge edge;
        edge.side = side;
        edge.cell = cell;
        addWall(vertices, edge, heights[side].at(cell) * HEIGHT, 3.0f, 4.0f, 0.0f);
      }
    }
  }

  //The walls outside, with a way in at the top left and a way out at the bottom right
  float half = size / 2.0f;
  float thick = HALF_WIDTH;
  MazeMesh::addBox(vertices, glm::vec3(-half - thick, 0.0f, -half - thick), glm::vec3(half + thick, HEIGHT, -half + thick), 3.0f, 4.0f);
  MazeMesh::addBox(vertices, glm::vec3(-half - thick, 0.0f, half - thick), glm::vec3(half + thick, HEIGHT, half + thick), 3.0f, 4.0f);
  MazeMesh::addBox(vertices, glm::vec3(-half - thick, 0.0f, -half + 1.0f - thick), glm::vec3(-half + thick, HEIGHT, half + thick), 3.0f, 4.0f);
  MazeMesh::addBox(vertices, glm::vec3(half - thick, 0.0f, -half - thick), glm::vec3(half + thick, HEIGHT, half - 1.0f + thick), 3.0f, 4.0f);

  if (isChosen == true)
  {
    addWall(vertices, chosen, HEIGHT + 0.03f, 5.0f, 5.0f, 0.05f);
  }
  mesh->setVertices(vertices);
}

void MazeWalls::draw()
{
  mesh->draw();
}

bool MazeWalls::findWall(int _index, glm::vec2 _pixel, Edge &_edge)
{
  std::shared_ptr<MazeGrid> grid = race.lock()->getGrid();
  glm::vec2 top = camera.lock()->findCell(_index, _pixel, HEIGHT);
  glm::vec2 bottom = camera.lock()->findCell(_index, _pixel, 0.0f);

  //From the top of the walls down to the floor, the first one on the way is the one that shows
  for (int i = 0; i <= 16; i++)
  {
    glm::vec2 point = glm::mix(top, bottom, i / 16.0f);
    Edge edge;
    if (findEdge(point, false, edge) == true && grid->isWall(edge.side, edge.cell) == true)
    {
      float across = point.x;
      if (edge.side == 1)
      {
        across = point.y;
      }
      if (std::abs(across - std::round(across)) < HALF_WIDTH + 0.03f)
      {
        _edge = edge;
        return true;
      }
    }
  }
  return false;
}

bool MazeWalls::findEdge(glm::vec2 _point, bool _isStrict, Edge &_edge)
{
  int size = race.lock()->getGrid()->getSize();
  int lines[2];
  int places[2];
  float distances[2];
  float middles[2];
  for (int side = 0; side < 2; side++)
  {
    float across = _point[side];
    float along = _point[1 - side];
    lines[side] = glm::clamp((int)std::round(across), 1, size - 1);
    places[side] = glm::clamp((int)std::floor(along), 0, size - 1);
    distances[side] = std::abs(across - lines[side]) + std::max(0.0f, std::max(along - size, -along));
    middles[side] = std::abs(along - places[side] - 0.5f);
  }

  _edge.side = 0;
  _edge.cell = places[0] * size + lines[0] - 1;
  if (distances[1] < distances[0])
  {
    _edge.side = 1;
    _edge.cell = (lines[1] - 1) * size + places[1];
  }
  return !_isStrict || (distances[_edge.side] <= 0.28f && middles[_edge.side] <= 0.32f);
}

bool MazeWalls::isOnBoard(glm::vec2 _point)
{
  int size = race.lock()->getGrid()->getSize();
  return _point.x > -0.5f && _point.y > -0.5f && _point.x < size + 0.5f && _point.y < size + 0.5f;
}

void MazeWalls::press(glm::vec2 _pixel)
{
  int index = camera.lock()->findMaze(_pixel);
  if (index == -1)
  {
    return;
  }

  Edge edge;
  if (!findWall(index, _pixel, edge))
  {
    glm::vec2 point = camera.lock()->findCell(index, _pixel, 0.0f);
    if (!isOnBoard(point))
    {
      return;
    }
    findEdge(point, false, edge);
  }

  isStroke = true;
  strokeMaze = index;
  strokePixel = _pixel;
  isDrawing = !race.lock()->getGrid()->isWall(edge.side, edge.cell);
  clearChoice();
  race.lock()->setWall(edge.side, edge.cell, isDrawing);
}

void MazeWalls::drag(glm::vec2 _pixel)
{
  if (!isStroke)
  {
    return;
  }

  //In small steps, so that a quick stroke doesn't jump over a wall
  int parts = std::ceil(glm::length(_pixel - strokePixel) / (camera.lock()->getCellSize() * 0.1f));
  for (int i = 1; i <= parts; i++)
  {
    glm::vec2 pixel = glm::mix(strokePixel, _pixel, (float)i / parts);
    Edge edge;
    bool isFound = false;
    if (isDrawing == true)
    {
      isFound = findEdge(camera.lock()->findCell(strokeMaze, pixel, 0.0f), true, edge);
    }
    else
    {
      isFound = findWall(strokeMaze, pixel, edge);
    }

    if (isFound == true)
    {
      race.lock()->setWall(edge.side, edge.cell, isDrawing);
    }
  }
  strokePixel = _pixel;
}

void MazeWalls::release()
{
  isStroke = false;
}

void MazeWalls::hover(glm::vec2 _pixel)
{
  if (isStroke == true)
  {
    return;
  }

  int index = camera.lock()->findMaze(_pixel);
  Edge edge;
  if (index == -1)
  {
    clearChoice();
    return;
  }
  if (!findWall(index, _pixel, edge))
  {
    glm::vec2 point = camera.lock()->findCell(index, _pixel, 0.0f);
    if (!isOnBoard(point))
    {
      clearChoice();
      return;
    }
    findEdge(point, false, edge);
  }

  if (!isChosen || chosen.side != edge.side || chosen.cell != edge.cell)
  {
    isChanged = true;
  }
  isChosen = true;
  chosen = edge;
  chosenDirection = -1;
}

bool MazeWalls::isOutside(int _direction)
{
  int size = race.lock()->getGrid()->getSize();
  int column = chosenCell % size;
  int row = chosenCell / size;
  return (_direction == 0 && column == size - 1) || (_direction == 1 && row == size - 1) || (_direction == 2 && column == 0) || (_direction == 3 && row == 0);
}

void MazeWalls::choose(int _direction)
{
  int size = race.lock()->getGrid()->getSize();
  if (!isChosen || chosenDirection == -1)
  {
    //Go on from where the mouse was, or start at the way in
    if (!isChosen || chosenCell >= size * size)
    {
      chosenCell = 0;
    }
    else
    {
      chosenCell = chosen.cell;
    }
  }

  if (isChosen == true && chosenDirection == _direction)
  {
    chosenCell = race.lock()->getGrid()->move(chosenCell, _direction);
  }

  //The walls outside stay as they are, so in the last cell there is nothing further on that side
  if (isOutside(_direction) == true)
  {
    if (isChosen == true && chosenDirection != -1 && chosenDirection != _direction)
    {
      return;
    }
    _direction = 1 - _direction % 2;
    if (isOutside(_direction) == true)
    {
      _direction += 2;
    }
  }

  isChosen = true;
  isChanged = true;
  chosenDirection = _direction;
  chosen.side = _direction % 2;
  chosen.cell = std::min(chosenCell, race.lock()->getGrid()->move(chosenCell, _direction));
}

void MazeWalls::toggle()
{
  if (isChosen == true)
  {
    race.lock()->setWall(chosen.side, chosen.cell, !race.lock()->getGrid()->isWall(chosen.side, chosen.cell));
    isChanged = true;
  }
}

void MazeWalls::clearChoice()
{
  if (isChosen == true)
  {
    isChanged = true;
  }
  isChosen = false;
  chosenDirection = -1;
}

bool MazeWalls::getIsChosen()
{
  return isChosen;
}

int MazeWalls::getChosenCell()
{
  return chosenCell;
}

int MazeWalls::getChosenDirection()
{
  return chosenDirection;
}

bool MazeWalls::getIsChosenWall()
{
  return race.lock()->getGrid()->isWall(chosen.side, chosen.cell);
}

std::shared_ptr<MazeRace> MazeWalls::getRace()
{
  return race.lock();
}

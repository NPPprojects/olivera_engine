#include "WizardLand.h"
#include "WizardLayout.h"
#include "WizardShape.h"

#include <algorithm>
#include <cmath>

void WizardLand::build(std::shared_ptr<WizardLayout> _layout, std::shared_ptr<WizardShape> _land, std::shared_ptr<WizardShape> _things)
{
  layout = _layout;
  land = _land;
  things = _things;
  addHills();
  addTower();
  if (layout->isTall == true)
  {
    addFirs(0.33f, 0.52f, 5, 34.0f);
  }
  else
  {
    addFirs(0.46f, 0.60f, 9, 36.0f);
    addFirs(0.66f, 0.73f, 5, 28.0f);
  }
  addGrass();
}

float WizardLand::getHeight(float _x, float _z)
{
  //How high in the picture the land is at each distance, so the hills are where the drawing needs them
  float height = layout->height;
  float ground = layout->tower.y;
  const int count = 9;
  const float depths[count] = { 6.0f, 0.0f, -4.5f, -8.0f, -13.0f, -17.0f, -21.0f, -30.0f, -38.0f };
  float rows[count] = { height * 1.6f, height + 34.0f, glm::mix(ground, height, 0.36f), glm::mix(ground, height, 0.34f), ground + 6.0f * layout->size, ground - 2.0f * layout->size, ground + 5.0f * layout->size, layout->horizon - 14.0f * layout->size, height * 1.1f };

  int i = 0;
  while (i < count - 2 && _z < depths[i + 1])
  {
    i++;
  }
  float share = WizardLayout::smooth(0.0f, 1.0f, (depths[i] - _z) / (depths[i] - depths[i + 1]));
  float row = glm::mix(rows[i], rows[i + 1], share);

  float x = _x * WizardLayout::DISTANCE / (WizardLayout::DISTANCE - _z);
  float far = WizardLayout::smooth(-19.0f, -29.0f, _z);
  row += layout->size * (1.0f - far) * (15.0f * std::sin(x * 0.72f + _z * 0.22f + 2.2f) + 6.0f * std::sin(x * 2.1f - _z * 0.4f)) * WizardLayout::smooth(0.0f, -4.0f, _z);
  row -= layout->size * far * (22.0f * std::sin(x * 0.55f + 0.2f) + 8.0f * std::sin(x * 1.7f + 1.0f));

  //Level ground for the tower
  float tower = (layout->tower.x - layout->width * 0.5f) / layout->unit;
  float near = std::exp(-std::pow((x - tower) / 1.1f, 2.0f) - std::pow((_z - WizardLayout::TOWER_DEPTH) / 3.0f, 2.0f));
  row = glm::mix(row, ground, near);

  return layout->eye.y - (row - layout->horizon) / layout->unit * (WizardLayout::DISTANCE - _z) / WizardLayout::DISTANCE;
}

void WizardLand::addHills()
{
  std::vector<glm::vec3> points;
  const int columns = 130;
  const int rows = 150;
  for (int r = 0; r < rows; r++)
  {
    //Closer together near the camera
    float share = (float)r / (rows - 1);
    float z = 3.0f - 39.0f * std::pow(share, 1.35f);
    float half = (layout->width * 0.5f / layout->unit + 2.0f) * (WizardLayout::DISTANCE - z) / WizardLayout::DISTANCE;
    for (int c = 0; c < columns; c++)
    {
      float x = half * (2.0f * c / (columns - 1) - 1.0f);
      points.push_back(glm::vec3(x, getHeight(x, z), z));
    }
  }
  land->setMaterial(WizardShape::LAND, 0.74f);
  land->setIsAlong(false);
  land->addGrid(points, columns, false, false);
}

void WizardLand::addTower()
{
  const float depth = WizardLayout::TOWER_DEPTH;
  float scale = layout->towerSize / layout->unit * (WizardLayout::DISTANCE - depth) / WizardLayout::DISTANCE;
  glm::vec3 base = layout->toDepth(layout->tower, depth);
  base.y = getHeight(base.x, depth) - 4.0f * scale;

  //How high the wall still stands, going round from the left, over the front to the right and back
  const int columns = 144;
  const float tops[25] = { 1.10f, 0.97f, 1.10f, 1.10f, 0.96f, 1.12f, 1.10f, 0.98f, 0.88f, 0.90f, 0.74f, 0.66f, 0.55f, 0.52f, 0.60f, 0.78f, 0.80f, 0.98f, 0.97f, 1.12f, 1.12f, 0.98f, 0.98f, 1.12f, 1.10f };
  std::vector<float> top;
  for (int c = 0; c < columns; c++)
  {
    //Steps, not slopes
    float place = c * 24.0f / columns;
    float share = WizardLayout::smooth(0.42f, 0.58f, place - std::floor(place));
    top.push_back(glm::mix(tops[(int)place], tops[(int)place + 1], share) + 0.025f * WizardLayout::hash(c / 2, 3.0f));
  }

  const int rows = 48;
  for (int layer = 0; layer < 2; layer++)
  {
    std::vector<glm::vec3> points;
    std::vector<glm::vec2> bricks;
    int last = rows;
    if (layer == 0)
    {
      //The top of the wall, as thick as the wall
      last = rows + 1;
    }
    for (int r = 0; r < last; r++)
    {
      float up = std::min((float)r / (rows - 1), 1.0f);
      for (int c = 0; c < columns; c++)
      {
        float turn = 3.1415927f - c * 6.2831853f / columns;
        float height = std::min(up * 1.16f, top.at(c));
        float radius = 49.0f + 6.0f * std::exp(-height * 9.0f) + 5.0f * WizardLayout::smooth(0.86f, 0.95f, height);
        if (layer == 1 || r == rows)
        {
          radius = 37.0f;
        }
        points.push_back(base + scale * glm::vec3(std::cos(turn) * radius, height * 178.0f, std::sin(turn) * radius));
        bricks.push_back(glm::vec2(c * 6.2831853f / columns, height));
      }
    }
    things->setMaterial(WizardShape::STONE, 1.0f - 0.45f * layer);
    things->setPattern(bricks);
    things->setIsAlong(false);
    things->addGrid(points, columns, true, layer == 1);
  }

  //What fell down
  const float stones[6][4] = { { -72.0f, 14.0f, 13.0f, 1.0f }, { -52.0f, 34.0f, 9.0f, 2.0f }, { 62.0f, 26.0f, 14.0f, 3.0f }, { 84.0f, 14.0f, 9.0f, 4.0f }, { 40.0f, 52.0f, 7.0f, 5.0f }, { -92.0f, 4.0f, 7.0f, 6.0f } };
  for (int i = 0; i < 6; i++)
  {
    glm::vec3 place = base + scale * glm::vec3(stones[i][0], 0.0f, stones[i][1]);
    place.y = getHeight(place.x, place.z) + scale * stones[i][2] * 0.35f;
    things->setMaterial(WizardShape::ROCK, 1.0f);
    things->addBall(place, scale * stones[i][2] * glm::vec3(1.15f, 0.8f, 1.0f), 0.42f, stones[i][3] * 17.0f);
  }
}

void WizardLand::addFirs(float _from, float _to, int _count, float _size)
{
  const float depth = -27.0f;
  float scale = layout->size / layout->unit * (WizardLayout::DISTANCE - depth) / WizardLayout::DISTANCE;
  things->setMaterial(WizardShape::FIR, 0.55f);
  things->setIsAlong(false);
  for (int i = 0; i < _count; i++)
  {
    float share = (i + 0.6f * WizardLayout::hash(i, _from)) / _count;
    float z = depth + 3.0f * WizardLayout::hash(i, _to * 7.0f);
    glm::vec3 base = layout->toDepth(glm::vec2(layout->width * glm::mix(_from, _to, share), layout->horizon), z);
    base.y = getHeight(base.x, z) - 2.0f * scale;
    float tall = _size * scale * (0.75f + 0.65f * WizardLayout::hash(i, 5.0f));

    //A few cones on top of each other
    const int columns = 14;
    std::vector<glm::vec3> points;
    for (int r = 0; r < 11; r++)
    {
      float down = r / 10.0f;
      float reach = tall * 0.25f * (0.06f + down);
      if (r % 2 == 0 && r > 0)
      {
        reach *= 1.28f;
        down += 0.045f;
      }
      else
      {
        reach *= 0.62f;
      }
      for (int c = 0; c < columns; c++)
      {
        float turn = c * 6.2831853f / columns;
        float ragged = 1.0f + 0.22f * (WizardLayout::hash(c + r * 5.0f, i) - 0.5f) * (r % 2 == 0);
        points.push_back(base + glm::vec3(std::cos(turn) * reach * ragged, tall * (1.0f - down) + 0.02f * tall, std::sin(turn) * reach * ragged));
      }
    }
    things->addGrid(points, columns, true, false);
  }
}

void WizardLand::addGrass()
{
  land->setMaterial(WizardShape::INK, 0.0f);
  int count = 90;
  if (layout->isTall == true)
  {
    count = 40;
  }
  for (int i = 0; i < count; i++)
  {
    float z = -2.0f - 13.0f * std::pow(WizardLayout::hash(i, 1.0f), 1.3f);
    float half = layout->width * 0.5f / layout->unit * (WizardLayout::DISTANCE - z) / WizardLayout::DISTANCE;
    float x = half * (2.0f * WizardLayout::hash(i, 2.0f) - 1.0f);
    glm::vec3 base = glm::vec3(x, getHeight(x, z), z);

    //Blades as wide as a line on the page
    float line = 1.0f / layout->unit * (WizardLayout::DISTANCE - z) / WizardLayout::DISTANCE;
    float size = (0.10f + 0.13f * WizardLayout::hash(i, 3.0f)) * (1.0f - z * 0.02f);
    for (int j = -2; j < 3; j++)
    {
      glm::vec3 root = base + glm::vec3(j * 0.022f, -0.02f, 0.0f);
      glm::vec3 middle = base + glm::vec3(j * 0.034f, size * 0.6f, 0.0f);
      glm::vec3 tip = base + glm::vec3(j * 0.060f + 0.02f, size * (1.1f - std::abs(j) * 0.16f), 0.0f);
      glm::vec3 width = glm::vec3(line * 0.62f, 0.0f, 0.0f);
      land->addTriangle(root - width, root + width, middle + width);
      land->addTriangle(root - width, middle + width, middle - width);
      land->addTriangle(middle - width, middle + width, tip);
    }
  }
}

#include "PictureRooms.h"

#include <algorithm>
#include <cmath>

PictureRooms::PictureRooms(std::shared_ptr<olivera::Core> _core)
{
  current = -1;
  things.resize(ROOMS);
  addWalls();
  addGallery(PictureOrder::LIBRARY);
  addGym(PictureOrder::GYM);
  addWorkshop(PictureOrder::WORKSHOP);
  addWork(PictureOrder::WORK);
  addControl(PictureOrder::CONTROL);
  addJourney(PictureOrder::JOURNEY);

  size_t count = 0;
  for (int i = 0; i < ROOMS; i++)
  {
    count = std::max(count, things.at(i).size());
  }

  for (size_t i = 0; i < walls.size() + count; i++)
  {
    std::shared_ptr<olivera::Entity> entity = _core->addEntity();
    std::shared_ptr<olivera::Transform> transform = entity->addComponent<olivera::Transform>();
    std::shared_ptr<olivera::Collision> collision = entity->addComponent<olivera::Collision>(false);
    collision->setIsFixed(true);
    entities.push_back(entity);
    place(i, Box());
  }
}

void PictureRooms::place(int _index, Box _box)
{
  std::shared_ptr<olivera::Entity> entity = entities.at(_index).lock();
  if (_box.half == glm::vec3(0.0f))
  {
    //Not needed in this room, so far away from it
    _box.center = glm::vec3(0.0f, -1000.0f, 0.0f);
  }
  entity->getComponent<olivera::Transform>()->setPosition(_box.center);
  entity->getComponent<olivera::Collision>()->setScale(_box.half);
}

void PictureRooms::enter(int _room)
{
  if (_room == current)
  {
    return;
  }
  current = _room;
  for (size_t i = 0; i < entities.size(); i++)
  {
    Box box;
    if (_room >= 0 && i < walls.size())
    {
      box = walls.at(i);
    }
    else if (_room >= 0 && i - walls.size() < things.at(_room).size())
    {
      box = things.at(_room).at(i - walls.size());
    }
    place(i, box);
  }
}

std::vector<PictureRooms::Box> PictureRooms::getBoxes(int _room)
{
  std::vector<Box> boxes = walls;
  boxes.insert(boxes.end(), things.at(_room).begin(), things.at(_room).end());
  return boxes;
}

double PictureRooms::findHit(int _room, glm::dvec3 _from, glm::dvec3 _to, double _radius)
{
  return std::min(findIn(walls, _from, _to, _radius), findIn(things.at(_room), _from, _to, _radius));
}

double PictureRooms::findThing(int _room, glm::dvec3 _from, glm::dvec3 _to, double _radius)
{
  return findIn(things.at(_room), _from, _to, _radius);
}

double PictureRooms::findIn(const std::vector<Box> &_boxes, glm::dvec3 _from, glm::dvec3 _to, double _radius)
{
  double first = 1.0;
  glm::dvec3 way = _to - _from;
  for (const Box &box : _boxes)
  {
    double enters = 0.0;
    double leaves = 1.0;
    for (int i = 0; i < 3; i++)
    {
      double low = box.center[i] - box.half[i] - _radius - _from[i];
      double high = box.center[i] + box.half[i] + _radius - _from[i];
      if (std::abs(way[i]) < 1e-9)
      {
        if (low > 0.0 || high < 0.0)
        {
          leaves = -1.0;
        }
        continue;
      }
      enters = std::max(enters, std::min(low / way[i], high / way[i]));
      leaves = std::min(leaves, std::max(low / way[i], high / way[i]));
    }
    if (enters <= leaves)
    {
      first = std::min(first, enters);
    }
  }
  return first;
}

/**********************************************************SHAPES*************************************************************************/

void PictureRooms::addBox(int _room, glm::vec3 _center, glm::vec3 _half)
{
  Box box;
  box.center = _center;
  box.half = _half;
  things.at(_room).push_back(box);
}

void PictureRooms::addPair(int _room, glm::vec3 _center, float _distance, glm::vec3 _half)
{
  addBox(_room, _center - glm::vec3(_distance, 0.0f, 0.0f), _half);
  addBox(_room, _center + glm::vec3(_distance, 0.0f, 0.0f), _half);
}

void PictureRooms::addDisc(int _room, glm::vec3 _center, float _radius, float _halfHeight)
{
  addBox(_room, _center, glm::vec3(0.71f * _radius, _halfHeight, 0.71f * _radius));
  addBox(_room, _center, glm::vec3(0.93f * _radius, _halfHeight, 0.38f * _radius));
  addBox(_room, _center, glm::vec3(0.38f * _radius, _halfHeight, 0.93f * _radius));
}

void PictureRooms::addPanel(int _room, glm::vec3 _center, glm::vec3 _half, float _angle, int _slices)
{
  float slice = _half.x / _slices;
  glm::vec3 along = glm::vec3(std::cos(_angle), 0.0f, -std::sin(_angle));
  glm::vec3 half = glm::vec3(std::abs(along.x) * slice + std::abs(along.z) * _half.z, _half.y, std::abs(along.z) * slice + std::abs(along.x) * _half.z);
  for (int i = 0; i < _slices; i++)
  {
    addBox(_room, _center + along * (slice * (2 * i + 1) - _half.x), half);
  }
}

void PictureRooms::addFlight(int _room, glm::vec3 _start, glm::vec3 _along, glm::vec3 _up, int _steps, float _halfWidth, bool _isOpen)
{
  const float RUN = 0.135f;
  const float RISE = 0.120f;
  glm::vec3 across = glm::vec3(1.0f) - glm::abs(_along) - glm::abs(_up);
  for (int i = 0; i < _steps; i++)
  {
    glm::vec3 step = _start + _along * (RUN * (i + 0.5f)) + _up * (RISE * (i + 1));
    addBox(_room, step - _up * 0.085f, glm::abs(_along) * RUN * 0.5f + glm::abs(_up) * 0.085f + across * _halfWidth);

    //The rails
    glm::vec3 rail = glm::abs(_along) * RUN * 0.5f + glm::abs(_up) * 0.05f + across * 0.019f;
    addBox(_room, step + _up * 0.315f - across * (_halfWidth - 0.022f), rail);
    if (!_isOpen)
    {
      addBox(_room, step + _up * 0.315f + across * (_halfWidth - 0.022f), rail);
    }
  }
}

void PictureRooms::addReader(int _room, glm::vec3 _feet, glm::vec3 _up, glm::vec3 _ahead)
{
  glm::vec3 up = glm::abs(_up);
  glm::vec3 ahead = glm::abs(_ahead);
  glm::vec3 across = glm::vec3(1.0f) - up - ahead;
  addBox(_room, _feet + _up * 0.936f + _ahead * 0.021f, across * 0.057f + up * 0.078f + ahead * 0.063f);
  addBox(_room, _feet + _up * 0.672f + _ahead * 0.024f, across * 0.174f + up * 0.150f + ahead * 0.066f);
  addBox(_room, _feet + _up * 0.660f + _ahead * 0.200f, across * 0.120f + up * 0.042f + ahead * 0.060f);
  addBox(_room, _feet + _up * 0.252f, across * 0.084f + up * 0.252f + ahead * 0.100f);
}

void PictureRooms::addWalls()
{
  std::vector<glm::vec3> low = { glm::vec3(-4.0f, -2.0f, -2.0f), glm::vec3(-4.0f, 2.9f, -2.0f), glm::vec3(-4.0f, -2.0f, -2.0f), glm::vec3(2.0f, -2.0f, -2.0f) };
  std::vector<glm::vec3> high = { glm::vec3(4.0f, 0.0f, 9.0f), glm::vec3(4.0f, 5.0f, 9.0f), glm::vec3(-2.0f, 5.0f, 9.0f), glm::vec3(4.0f, 5.0f, 9.0f) };

  //The far wall, around the opening: VMIN and VMAX times W and S of the shader
  float left = -1.04f * 3.6f * 0.329877f;
  float right = 0.96f * 3.6f * 0.329877f;
  float bottom = 1.28f - 0.70f * 3.6f * 0.329877f;
  float top = 1.28f + 0.62f * 3.6f * 0.329877f;
  low.push_back(glm::vec3(-4.0f, -2.0f, -2.0f));
  high.push_back(glm::vec3(left, 5.0f, 0.0f));
  low.push_back(glm::vec3(right, -2.0f, -2.0f));
  high.push_back(glm::vec3(4.0f, 5.0f, 0.0f));
  low.push_back(glm::vec3(left, -2.0f, -2.0f));
  high.push_back(glm::vec3(right, bottom, 0.0f));
  low.push_back(glm::vec3(left, top, -2.0f));
  high.push_back(glm::vec3(right, 5.0f, 0.0f));

  for (size_t i = 0; i < low.size(); i++)
  {
    Box box;
    box.center = (low.at(i) + high.at(i)) / 2.0f;
    box.half = (high.at(i) - low.at(i)) / 2.0f;
    walls.push_back(box);
  }
}

/**********************************************************SHAPES*************************************************************************/

/**********************************************************ROOMS*************************************************************************/

void PictureRooms::addGallery(int _room)
{
  //Everything has its own way up, as in mapGallery of the shader. A ball only knows one, and lands on whatever it finds
  const glm::vec3 X = glm::vec3(1.0f, 0.0f, 0.0f);
  const glm::vec3 Y = glm::vec3(0.0f, 1.0f, 0.0f);
  const glm::vec3 Z = glm::vec3(0.0f, 0.0f, 1.0f);

  //On the left: a few steps up to the visitor
  addFlight(_room, glm::vec3(-0.60f, 0.0f, 1.28f), -X, Y, 4, 0.28f, false);
  addBox(_room, glm::vec3(-1.57f, 0.45f, 0.79f), glm::vec3(0.43f, 0.03f, 0.79f));
  addBox(_room, glm::vec3(-1.47f, 1.416f, 1.276f), glm::vec3(0.060f, 0.078f, 0.060f));
  addPanel(_room, glm::vec3(-1.47f, 1.152f, 1.26f), glm::vec3(0.174f, 0.150f, 0.066f), 0.75f, 4);
  addPanel(_room, glm::vec3(-1.331f, 1.14f, 1.409f), glm::vec3(0.120f, 0.042f, 0.060f), 0.75f, 3);
  addPanel(_room, glm::vec3(-1.47f, 0.732f, 1.26f), glm::vec3(0.084f, 0.252f, 0.035f), 0.75f, 3);

  //The ladder
  for (int i = 0; i < 7; i++)
  {
    float y = 0.16f + 0.32f * i;
    addBox(_room, glm::vec3(-1.66f - 0.1257f * y, y, 1.895f), glm::vec3(0.042f, 0.16f, 0.014f));
    addBox(_room, glm::vec3(-1.66f - 0.1257f * y, y, 2.225f), glm::vec3(0.042f, 0.16f, 0.014f));
  }

  //On the right: the long flight to the doorway
  addFlight(_room, glm::vec3(1.72f, 0.0f, 2.35f), -Z, Y, 13, 0.25f, false);
  addBox(_room, glm::vec3(1.60f, 1.53f, 0.295f), glm::vec3(0.40f, 0.03f, 0.30f));

  //Somebody else walks on the other side of it
  addReader(_room, glm::vec3(1.36f, 1.50f, 0.36f), -Y, X);

  //For those who stand on the left wall
  addFlight(_room, glm::vec3(-2.0f, 1.75f, 0.32f), Y, X, 4, 0.25f, true);
  addBox(_room, glm::vec3(-1.55f, 2.60f, 0.32f), glm::vec3(0.03f, 0.31f, 0.25f));
  addReader(_room, glm::vec3(-1.52f, 2.50f, 0.38f), X, Y);

  //On the ceiling
  addFlight(_room, glm::vec3(0.85f, 2.90f, 0.70f), X, -Y, 4, 0.25f, true);
  addBox(_room, glm::vec3(1.555f, 2.45f, 0.70f), glm::vec3(0.165f, 0.03f, 0.25f));
  addBox(_room, glm::vec3(0.25f, 2.58f, 0.14f), glm::vec3(0.50f, 0.32f, 0.12f));

  //On the right wall: a bookcase, and a desk with a book and a lamp
  addBox(_room, glm::vec3(1.73f, 2.355f, 1.17f), glm::vec3(0.27f, 0.307f, 0.12f));
  addBox(_room, glm::vec3(1.56f, 1.60f, 1.75f), glm::vec3(0.016f, 0.30f, 0.20f));
  addBox(_room, glm::vec3(1.78f, 1.335f, 1.75f), glm::vec3(0.22f, 0.014f, 0.17f));
  addBox(_room, glm::vec3(1.78f, 1.865f, 1.75f), glm::vec3(0.22f, 0.014f, 0.17f));
  addBox(_room, glm::vec3(1.43f, 1.79f, 1.69f), glm::vec3(0.13f, 0.010f, 0.010f));
  addBox(_room, glm::vec3(1.315f, 1.79f, 1.69f), glm::vec3(0.055f, 0.075f, 0.075f));

  //The lectern, and books on the floor
  addBox(_room, glm::vec3(0.72f, 0.26f, 1.98f), glm::vec3(0.022f, 0.26f, 0.022f));
  addBox(_room, glm::vec3(0.72f, 0.02f, 1.98f), glm::vec3(0.10f, 0.02f, 0.10f));
  addPanel(_room, glm::vec3(0.72f, 0.57f, 1.98f), glm::vec3(0.20f, 0.085f, 0.125f), -0.30f, 3);
  addBox(_room, glm::vec3(1.08f, 0.1125f, 1.98f), glm::vec3(0.10f, 0.1125f, 0.11f));
}

void PictureRooms::addGym(int _room)
{
  //Where everything is, and what can be clicked, is in docs/GYM.md of the website

  //Bench pad
  addBox(_room, glm::vec3(-0.828f, 0.435f, 1.453f), glm::vec3(0.172f, 0.042f, 0.172f));
  addBox(_room, glm::vec3(-0.694f, 0.435f, 1.584f), glm::vec3(0.172f, 0.042f, 0.172f));
  addBox(_room, glm::vec3(-0.561f, 0.435f, 1.715f), glm::vec3(0.172f, 0.042f, 0.172f));
  addBox(_room, glm::vec3(-0.428f, 0.435f, 1.845f), glm::vec3(0.172f, 0.042f, 0.172f));
  addBox(_room, glm::vec3(-0.294f, 0.435f, 1.976f), glm::vec3(0.172f, 0.042f, 0.172f));
  addBox(_room, glm::vec3(-0.161f, 0.435f, 2.107f), glm::vec3(0.172f, 0.042f, 0.172f));

  //Bench upright
  addBox(_room, glm::vec3(-1.047f, 0.460f, 1.708f), glm::vec3(0.040f, 0.460f, 0.040f));

  //Bench hook
  addBox(_room, glm::vec3(-1.000f, 0.890f, 1.753f), glm::vec3(0.049f, 0.036f, 0.049f));

  //Bench upright
  addBox(_room, glm::vec3(-0.578f, 0.460f, 1.229f), glm::vec3(0.040f, 0.460f, 0.040f));

  //Bench hook
  addBox(_room, glm::vec3(-0.531f, 0.890f, 1.275f), glm::vec3(0.049f, 0.036f, 0.049f));

  //Bench cross foot
  addBox(_room, glm::vec3(-1.000f, 0.030f, 1.660f), glm::vec3(0.068f, 0.028f, 0.069f));
  addBox(_room, glm::vec3(-0.906f, 0.030f, 1.564f), glm::vec3(0.068f, 0.028f, 0.069f));
  addBox(_room, glm::vec3(-0.812f, 0.030f, 1.468f), glm::vec3(0.068f, 0.028f, 0.069f));
  addBox(_room, glm::vec3(-0.718f, 0.030f, 1.373f), glm::vec3(0.068f, 0.028f, 0.069f));
  addBox(_room, glm::vec3(-0.625f, 0.030f, 1.277f), glm::vec3(0.068f, 0.028f, 0.069f));

  //Bench beam
  addBox(_room, glm::vec3(-0.771f, 0.365f, 1.508f), glm::vec3(0.085f, 0.028f, 0.084f));
  addBox(_room, glm::vec3(-0.640f, 0.365f, 1.637f), glm::vec3(0.085f, 0.028f, 0.084f));
  addBox(_room, glm::vec3(-0.509f, 0.365f, 1.766f), glm::vec3(0.085f, 0.028f, 0.084f));
  addBox(_room, glm::vec3(-0.377f, 0.365f, 1.895f), glm::vec3(0.085f, 0.028f, 0.084f));
  addBox(_room, glm::vec3(-0.246f, 0.365f, 2.024f), glm::vec3(0.085f, 0.028f, 0.084f));

  //Bench leg
  addBox(_room, glm::vec3(-0.209f, 0.200f, 2.060f), glm::vec3(0.040f, 0.190f, 0.040f));
  addBox(_room, glm::vec3(-0.812f, 0.200f, 1.468f), glm::vec3(0.040f, 0.190f, 0.040f));

  //Bench foot
  addBox(_room, glm::vec3(-0.311f, 0.028f, 2.165f), glm::vec3(0.073f, 0.026f, 0.073f));
  addBox(_room, glm::vec3(-0.209f, 0.028f, 2.060f), glm::vec3(0.073f, 0.026f, 0.073f));
  addBox(_room, glm::vec3(-0.106f, 0.028f, 1.955f), glm::vec3(0.073f, 0.026f, 0.073f));

  //Bench bar
  addBox(_room, glm::vec3(-1.031f, 0.900f, 1.756f), glm::vec3(0.062f, 0.017f, 0.063f));
  addBox(_room, glm::vec3(-0.930f, 0.900f, 1.654f), glm::vec3(0.062f, 0.017f, 0.063f));
  addBox(_room, glm::vec3(-0.830f, 0.900f, 1.551f), glm::vec3(0.062f, 0.017f, 0.063f));
  addBox(_room, glm::vec3(-0.730f, 0.900f, 1.449f), glm::vec3(0.062f, 0.017f, 0.063f));
  addBox(_room, glm::vec3(-0.630f, 0.900f, 1.346f), glm::vec3(0.062f, 0.017f, 0.063f));
  addBox(_room, glm::vec3(-0.529f, 0.900f, 1.244f), glm::vec3(0.062f, 0.017f, 0.063f));

  //Bench plates
  addBox(_room, glm::vec3(-1.187f, 0.900f, 1.801f), glm::vec3(0.096f, 0.160f, 0.095f));
  addBox(_room, glm::vec3(-1.073f, 0.900f, 1.913f), glm::vec3(0.096f, 0.160f, 0.095f));
  addBox(_room, glm::vec3(-1.130f, 0.900f, 1.857f), glm::vec3(0.103f, 0.210f, 0.102f));
  addBox(_room, glm::vec3(-1.205f, 0.900f, 1.784f), glm::vec3(0.113f, 0.090f, 0.113f));
  addBox(_room, glm::vec3(-1.055f, 0.900f, 1.930f), glm::vec3(0.113f, 0.090f, 0.113f));
  addBox(_room, glm::vec3(-0.487f, 0.900f, 1.087f), glm::vec3(0.096f, 0.160f, 0.095f));
  addBox(_room, glm::vec3(-0.373f, 0.900f, 1.199f), glm::vec3(0.096f, 0.160f, 0.095f));
  addBox(_room, glm::vec3(-0.430f, 0.900f, 1.143f), glm::vec3(0.103f, 0.210f, 0.102f));
  addBox(_room, glm::vec3(-0.505f, 0.900f, 1.070f), glm::vec3(0.113f, 0.090f, 0.113f));
  addBox(_room, glm::vec3(-0.355f, 0.900f, 1.216f), glm::vec3(0.113f, 0.090f, 0.113f));

  //Rack upright
  addBox(_room, glm::vec3(1.011f, 1.080f, 1.786f), glm::vec3(0.044f, 1.080f, 0.044f));

  //Rack foot
  addBox(_room, glm::vec3(0.971f, 0.034f, 1.631f), glm::vec3(0.079f, 0.032f, 0.183f));
  addBox(_room, glm::vec3(1.060f, 0.034f, 1.980f), glm::vec3(0.079f, 0.032f, 0.183f));

  //Rack hook
  addBox(_room, glm::vec3(1.031f, 1.400f, 1.864f), glm::vec3(0.038f, 0.050f, 0.064f));

  //Rack safety arm
  addBox(_room, glm::vec3(1.039f, 0.800f, 1.898f), glm::vec3(0.047f, 0.030f, 0.098f));
  addBox(_room, glm::vec3(1.086f, 0.800f, 2.082f), glm::vec3(0.047f, 0.030f, 0.098f));

  //Rack upright
  addBox(_room, glm::vec3(1.689f, 1.080f, 1.614f), glm::vec3(0.044f, 1.080f, 0.044f));

  //Rack foot
  addBox(_room, glm::vec3(1.650f, 0.034f, 1.459f), glm::vec3(0.079f, 0.032f, 0.183f));
  addBox(_room, glm::vec3(1.739f, 0.034f, 1.807f), glm::vec3(0.079f, 0.032f, 0.183f));

  //Rack hook
  addBox(_room, glm::vec3(1.709f, 1.400f, 1.691f), glm::vec3(0.038f, 0.050f, 0.064f));

  //Rack safety arm
  addBox(_room, glm::vec3(1.718f, 0.800f, 1.725f), glm::vec3(0.047f, 0.030f, 0.098f));
  addBox(_room, glm::vec3(1.764f, 0.800f, 1.909f), glm::vec3(0.047f, 0.030f, 0.098f));

  //Rack top
  addBox(_room, glm::vec3(1.180f, 2.115f, 1.743f), glm::vec3(0.177f, 0.036f, 0.072f));
  addBox(_room, glm::vec3(1.520f, 2.115f, 1.657f), glm::vec3(0.177f, 0.036f, 0.072f));

  //Rack back foot
  addBox(_room, glm::vec3(1.104f, 0.034f, 1.443f), glm::vec3(0.178f, 0.032f, 0.076f));
  addBox(_room, glm::vec3(1.443f, 0.034f, 1.356f), glm::vec3(0.178f, 0.032f, 0.076f));

  //Rack bar
  addBox(_room, glm::vec3(1.024f, 1.420f, 1.871f), glm::vec3(0.074f, 0.017f, 0.034f));
  addBox(_room, glm::vec3(1.163f, 1.420f, 1.835f), glm::vec3(0.074f, 0.017f, 0.034f));
  addBox(_room, glm::vec3(1.302f, 1.420f, 1.800f), glm::vec3(0.074f, 0.017f, 0.034f));
  addBox(_room, glm::vec3(1.440f, 1.420f, 1.765f), glm::vec3(0.074f, 0.017f, 0.034f));
  addBox(_room, glm::vec3(1.579f, 1.420f, 1.729f), glm::vec3(0.074f, 0.017f, 0.034f));
  addBox(_room, glm::vec3(1.718f, 1.420f, 1.694f), glm::vec3(0.074f, 0.017f, 0.034f));

  //Rack plates
  addBox(_room, glm::vec3(0.867f, 1.420f, 1.828f), glm::vec3(0.073f, 0.160f, 0.091f));
  addBox(_room, glm::vec3(0.906f, 1.420f, 1.983f), glm::vec3(0.073f, 0.160f, 0.091f));
  addBox(_room, glm::vec3(0.886f, 1.420f, 1.906f), glm::vec3(0.076f, 0.210f, 0.101f));
  addBox(_room, glm::vec3(0.861f, 1.420f, 1.804f), glm::vec3(0.079f, 0.090f, 0.115f));
  addBox(_room, glm::vec3(0.912f, 1.420f, 2.008f), glm::vec3(0.079f, 0.090f, 0.115f));
  addBox(_room, glm::vec3(1.836f, 1.420f, 1.581f), glm::vec3(0.073f, 0.160f, 0.091f));
  addBox(_room, glm::vec3(1.875f, 1.420f, 1.736f), glm::vec3(0.073f, 0.160f, 0.091f));
  addBox(_room, glm::vec3(1.855f, 1.420f, 1.659f), glm::vec3(0.076f, 0.210f, 0.101f));
  addBox(_room, glm::vec3(1.830f, 1.420f, 1.557f), glm::vec3(0.079f, 0.090f, 0.115f));
  addBox(_room, glm::vec3(1.881f, 1.420f, 1.761f), glm::vec3(0.079f, 0.090f, 0.115f));

  //Kettlebell, big
  addBox(_room, glm::vec3(0.880f, 0.170f, 0.300f), glm::vec3(0.145f, 0.160f, 0.145f));

  //Its handle
  addBox(_room, glm::vec3(0.880f, 0.400f, 0.300f), glm::vec3(0.130f, 0.100f, 0.030f));

  //Kettlebell, small
  addBox(_room, glm::vec3(0.500f, 0.130f, 0.340f), glm::vec3(0.110f, 0.120f, 0.110f));

  //Its handle
  addBox(_room, glm::vec3(0.500f, 0.310f, 0.340f), glm::vec3(0.100f, 0.075f, 0.025f));

  //Dumbbell shelf
  addBox(_room, glm::vec3(-1.780f, 0.280f, 1.260f), glm::vec3(0.200f, 0.018f, 0.560f));

  //Dumbbells
  addBox(_room, glm::vec3(-1.780f, 0.367f, 1.260f), glm::vec3(0.170f, 0.067f, 0.490f));

  //Dumbbell shelf
  addBox(_room, glm::vec3(-1.780f, 0.700f, 1.260f), glm::vec3(0.200f, 0.018f, 0.560f));

  //Dumbbells
  addBox(_room, glm::vec3(-1.780f, 0.787f, 1.260f), glm::vec3(0.170f, 0.067f, 0.490f));

  //Dumbbell shelf
  addBox(_room, glm::vec3(-1.780f, 1.120f, 1.260f), glm::vec3(0.200f, 0.018f, 0.560f));

  //Dumbbells
  addBox(_room, glm::vec3(-1.780f, 1.207f, 1.260f), glm::vec3(0.170f, 0.067f, 0.490f));

  //Dumbbell post
  addBox(_room, glm::vec3(-1.955f, 0.640f, 0.720f), glm::vec3(0.022f, 0.640f, 0.022f));
  addBox(_room, glm::vec3(-1.605f, 0.640f, 0.720f), glm::vec3(0.022f, 0.640f, 0.022f));

  //Dumbbell post, top
  addBox(_room, glm::vec3(-1.780f, 1.260f, 0.720f), glm::vec3(0.190f, 0.020f, 0.020f));

  //Dumbbell post
  addBox(_room, glm::vec3(-1.955f, 0.640f, 1.800f), glm::vec3(0.022f, 0.640f, 0.022f));
  addBox(_room, glm::vec3(-1.605f, 0.640f, 1.800f), glm::vec3(0.022f, 0.640f, 0.022f));

  //Dumbbell post, top
  addBox(_room, glm::vec3(-1.780f, 1.260f, 1.800f), glm::vec3(0.190f, 0.020f, 0.020f));

  //Ring
  addBox(_room, glm::vec3(-0.410f, 1.835f, 1.900f), glm::vec3(0.080f, 0.028f, 0.040f));
  addBox(_room, glm::vec3(-0.286f, 1.980f, 1.862f), glm::vec3(0.036f, 0.100f, 0.033f));
  addBox(_room, glm::vec3(-0.410f, 2.125f, 1.900f), glm::vec3(0.080f, 0.028f, 0.040f));
  addBox(_room, glm::vec3(-0.534f, 1.980f, 1.938f), glm::vec3(0.036f, 0.100f, 0.033f));

  //Strap
  addBox(_room, glm::vec3(-0.410f, 2.600f, 1.900f), glm::vec3(0.020f, 0.450f, 0.012f));

  //Ring
  addBox(_room, glm::vec3(0.170f, 1.835f, 1.900f), glm::vec3(0.080f, 0.028f, 0.040f));
  addBox(_room, glm::vec3(0.046f, 1.980f, 1.862f), glm::vec3(0.036f, 0.100f, 0.033f));
  addBox(_room, glm::vec3(0.170f, 2.125f, 1.900f), glm::vec3(0.080f, 0.028f, 0.040f));
  addBox(_room, glm::vec3(0.294f, 1.980f, 1.938f), glm::vec3(0.036f, 0.100f, 0.033f));

  //Strap
  addBox(_room, glm::vec3(0.170f, 2.600f, 1.900f), glm::vec3(0.020f, 0.450f, 0.012f));
}

void PictureRooms::addWorkshop(int _room)
{
  //Armour on its stand
  addBox(_room, glm::vec3(-1.20f, 1.68f, 1.22f), glm::vec3(0.145f, 0.19f, 0.165f));
  addBox(_room, glm::vec3(-1.20f, 1.91f, 1.22f), glm::vec3(0.07f, 0.05f, 0.19f));
  addPanel(_room, glm::vec3(-1.20f, 1.36f, 1.22f), glm::vec3(0.40f, 0.115f, 0.11f), -0.34f, 4);
  addBox(_room, glm::vec3(-1.20f, 1.10f, 1.22f), glm::vec3(0.18f, 0.18f, 0.14f));
  addDisc(_room, glm::vec3(-1.20f, 0.85f, 1.22f), 0.235f, 0.12f);
  addBox(_room, glm::vec3(-1.20f, 0.38f, 1.22f), glm::vec3(0.024f, 0.36f, 0.024f));
  addDisc(_room, glm::vec3(-1.20f, 0.02f, 1.22f), 0.22f, 0.024f);

  //Bench, and what stands on it
  addBox(_room, glm::vec3(1.38f, 0.80f, 1.02f), glm::vec3(0.42f, 0.04f, 0.90f));
  addBox(_room, glm::vec3(1.38f, 0.20f, 1.02f), glm::vec3(0.36f, 0.02f, 0.82f));
  addPair(_room, glm::vec3(1.38f, 0.38f, 0.20f), 0.36f, glm::vec3(0.042f, 0.38f, 0.042f));
  addPair(_room, glm::vec3(1.38f, 0.38f, 1.84f), 0.36f, glm::vec3(0.042f, 0.38f, 0.042f));
  addBox(_room, glm::vec3(1.32f, 1.09f, 1.44f), glm::vec3(0.155f, 0.18f, 0.155f));
  addPanel(_room, glm::vec3(1.32f, 1.31f, 1.44f), glm::vec3(0.18f, 0.05f, 0.04f), -0.75f + 1.5708f, 3);
  addBox(_room, glm::vec3(1.54f, 0.92f, 0.92f), glm::vec3(0.062f, 0.08f, 0.062f));
  addBox(_room, glm::vec3(1.34f, 0.89f, 0.76f), glm::vec3(0.046f, 0.05f, 0.046f));
  addBox(_room, glm::vec3(1.54f, 1.11f, 0.925f), glm::vec3(0.05f, 0.10f, 0.02f));

  //Shield and sword on the right
  addBox(_room, glm::vec3(1.94f, 1.95f, 0.98f), glm::vec3(0.06f, 0.35f, 0.15f));
  addBox(_room, glm::vec3(1.94f, 1.95f, 0.98f), glm::vec3(0.06f, 0.15f, 0.35f));
  addBox(_room, glm::vec3(1.94f, 1.95f, 0.98f), glm::vec3(0.06f, 0.27f, 0.27f));
  addBox(_room, glm::vec3(1.87f, 1.95f, 0.98f), glm::vec3(0.065f, 0.065f, 0.065f));
  addBox(_room, glm::vec3(1.735f, 1.72f, 0.06f), glm::vec3(0.044f, 0.58f, 0.02f));
  addBox(_room, glm::vec3(1.735f, 2.32f, 0.06f), glm::vec3(0.15f, 0.024f, 0.026f));
  addBox(_room, glm::vec3(1.735f, 2.45f, 0.06f), glm::vec3(0.03f, 0.15f, 0.03f));

  //Lamp
  addDisc(_room, glm::vec3(0.10f, 2.475f, 1.05f), 0.25f, 0.045f);
  addBox(_room, glm::vec3(0.10f, 2.61f, 1.05f), glm::vec3(0.12f, 0.09f, 0.12f));
  addBox(_room, glm::vec3(0.10f, 2.80f, 1.05f), glm::vec3(0.03f, 0.11f, 0.03f));
}

void PictureRooms::addWork(int _room)
{
  //A hen on a crate
  addPanel(_room, glm::vec3(-1.30f, 0.235f, 1.28f), glm::vec3(0.31f, 0.235f, 0.27f), -0.35f, 2);
  addBox(_room, glm::vec3(-1.32f, 0.775f, 1.27f), glm::vec3(0.23f, 0.16f, 0.19f));
  addBox(_room, glm::vec3(-1.12f, 0.97f, 1.34f), glm::vec3(0.09f, 0.12f, 0.08f));
  addBox(_room, glm::vec3(-1.05f, 1.12f, 1.37f), glm::vec3(0.09f, 0.08f, 0.07f));
  addBox(_room, glm::vec3(-1.60f, 0.95f, 1.17f), glm::vec3(0.09f, 0.08f, 0.05f));

  //A table with piles of chips
  addDisc(_room, glm::vec3(1.27f, 0.70f, 1.18f), 0.526f, 0.034f);
  addBox(_room, glm::vec3(1.27f, 0.35f, 1.18f), glm::vec3(0.045f, 0.34f, 0.045f));
  addDisc(_room, glm::vec3(1.27f, 0.022f, 1.18f), 0.276f, 0.024f);
  std::vector<float> piles = { 11.0f, 7.0f, 14.0f, 5.0f, 9.0f, 3.0f, 6.0f };
  for (int i = 0; i < 7; i++)
  {
    float height = piles.at(i) * 0.0135f;
    float angle = i * 0.8976f + 0.3f;
    glm::vec3 pile = glm::vec3(1.27f, 0.735f + height, 1.18f);
    if (i < 6)
    {
      pile += glm::vec3(std::cos(angle), 0.0f, std::sin(angle)) * 0.255f;
    }
    addBox(_room, pile, glm::vec3(0.08f, height, 0.08f));
  }

  //A phone held up to the stars, in slices along its length
  for (int i = -3; i < 4; i += 2)
  {
    addBox(_room, glm::vec3(-0.66f, 2.30f, 1.05f) + glm::vec3(0.921f, 0.390f, 0.0f) * (0.111f * i), glm::vec3(0.15f, 0.20f, 0.08f));
  }
}

void PictureRooms::addControl(int _room)
{
  //A small screen, and the two big monitors with their stands
  addPanel(_room, glm::vec3(-1.54f, 2.215f, 0.86f), glm::vec3(0.378f, 0.233f, 0.022f), 0.42f, 5);
  addPanel(_room, glm::vec3(-1.325f, 1.47f, 1.033f), glm::vec3(0.70f, 0.445f, 0.018f), 0.30f, 7);
  addPanel(_room, glm::vec3(1.325f, 1.47f, 1.033f), glm::vec3(0.70f, 0.445f, 0.018f), -0.30f, 7);
  addPair(_room, glm::vec3(0.0f, 1.00f, 0.97f), 1.345f, glm::vec3(0.07f, 0.25f, 0.03f));
  addPair(_room, glm::vec3(0.0f, 0.77f, 1.06f), 1.32f, glm::vec3(0.23f, 0.012f, 0.14f));
  addBox(_room, glm::vec3(-1.74f, 0.815f, 1.50f), glm::vec3(0.037f, 0.055f, 0.037f));

  //Two desks with keyboards
  addPair(_room, glm::vec3(0.0f, 0.735f, 1.20f), 1.50f, glm::vec3(0.50f, 0.026f, 1.00f));
  addPair(_room, glm::vec3(0.0f, 0.36f, 0.27f), 1.07f, glm::vec3(0.03f, 0.35f, 0.03f));
  addPair(_room, glm::vec3(0.0f, 0.36f, 2.13f), 1.07f, glm::vec3(0.03f, 0.35f, 0.03f));
  addPanel(_room, glm::vec3(-1.30f, 0.775f, 1.52f), glm::vec3(0.235f, 0.014f, 0.085f), 0.30f, 2);
  addPanel(_room, glm::vec3(1.30f, 0.775f, 1.52f), glm::vec3(0.235f, 0.014f, 0.085f), -0.30f, 2);
  addBox(_room, glm::vec3(1.70f, 0.36f, 2.02f), glm::vec3(0.17f, 0.32f, 0.24f));

  //Chair
  addPanel(_room, glm::vec3(-0.78f, 0.43f, 1.98f), glm::vec3(0.225f, 0.045f, 0.215f), 0.95f, 3);
  addPanel(_room, glm::vec3(-0.59f, 0.76f, 2.117f), glm::vec3(0.20f, 0.215f, 0.032f), 0.95f, 4);
  addPanel(_room, glm::vec3(-0.58f, 0.50f, 2.12f), glm::vec3(0.03f, 0.10f, 0.014f), 0.95f, 1);
  addBox(_room, glm::vec3(-0.78f, 0.24f, 1.98f), glm::vec3(0.026f, 0.16f, 0.026f));
  addDisc(_room, glm::vec3(-0.78f, 0.055f, 1.98f), 0.24f, 0.035f);
}

void PictureRooms::addJourney(int _room)
{
  //The Frame. Its lenses are glass, so nothing flies through them
  addPair(_room, glm::vec3(0.000f, 1.028f, 1.480f), 0.314f, glm::vec3(0.211f, 0.122f, 0.020f));
  addPair(_room, glm::vec3(0.000f, 1.028f, 1.480f), 0.314f, glm::vec3(0.133f, 0.193f, 0.020f));
  addBox(_room, glm::vec3(0.000f, 1.146f, 1.480f), glm::vec3(0.10f, 0.03f, 0.02f));
  addPair(_room, glm::vec3(0.000f, 1.128f, 1.277f), 0.619f, glm::vec3(0.022f, 0.045f, 0.195f));

  //The magus: his sleeve, the palm, the fingers
  addBox(_room, glm::vec3(-1.817f, 1.036f, 1.942f), glm::vec3(0.374f, 0.392f, 0.398f));
  addBox(_room, glm::vec3(-1.786f, 1.266f, 1.856f), glm::vec3(0.204f, 0.174f, 0.174f));
  addBox(_room, glm::vec3(-1.537f, 1.352f, 1.771f), glm::vec3(0.209f, 0.181f, 0.181f));
  addBox(_room, glm::vec3(-1.288f, 1.438f, 1.686f), glm::vec3(0.213f, 0.188f, 0.188f));
  addBox(_room, glm::vec3(-1.058f, 1.519f, 1.637f), glm::vec3(0.089f, 0.078f, 0.080f));
  addBox(_room, glm::vec3(-0.955f, 1.489f, 1.596f), glm::vec3(0.087f, 0.074f, 0.076f));
  addBox(_room, glm::vec3(-0.852f, 1.459f, 1.555f), glm::vec3(0.085f, 0.070f, 0.073f));
  addBox(_room, glm::vec3(-0.748f, 1.429f, 1.513f), glm::vec3(0.082f, 0.067f, 0.069f));
  addBox(_room, glm::vec3(-0.666f, 1.372f, 1.487f), glm::vec3(0.054f, 0.066f, 0.055f));
  addBox(_room, glm::vec3(-0.657f, 1.288f, 1.476f), glm::vec3(0.050f, 0.064f, 0.051f));
  addBox(_room, glm::vec3(-0.649f, 1.204f, 1.465f), glm::vec3(0.046f, 0.062f, 0.047f));
  addBox(_room, glm::vec3(-1.267f, 1.243f, 1.722f), glm::vec3(0.112f, 0.091f, 0.094f));
  addBox(_room, glm::vec3(-1.125f, 1.210f, 1.675f), glm::vec3(0.108f, 0.084f, 0.087f));
  addBox(_room, glm::vec3(-0.984f, 1.178f, 1.629f), glm::vec3(0.104f, 0.076f, 0.080f));
  addBox(_room, glm::vec3(-0.842f, 1.145f, 1.582f), glm::vec3(0.100f, 0.069f, 0.073f));
  addBox(_room, glm::vec3(-0.700f, 1.113f, 1.536f), glm::vec3(0.096f, 0.062f, 0.066f));
  addBox(_room, glm::vec3(-1.098f, 1.696f, 1.569f), glm::vec3(0.106f, 0.086f, 0.083f));
  addBox(_room, glm::vec3(-0.959f, 1.757f, 1.520f), glm::vec3(0.102f, 0.080f, 0.077f));
  addBox(_room, glm::vec3(-0.821f, 1.819f, 1.470f), glm::vec3(0.099f, 0.075f, 0.071f));
  addBox(_room, glm::vec3(-0.682f, 1.880f, 1.421f), glm::vec3(0.095f, 0.069f, 0.065f));
  addBox(_room, glm::vec3(-0.543f, 1.941f, 1.371f), glm::vec3(0.091f, 0.064f, 0.060f));
  addBox(_room, glm::vec3(-1.257f, 1.758f, 1.578f), glm::vec3(0.081f, 0.080f, 0.073f));
  addBox(_room, glm::vec3(-1.175f, 1.838f, 1.532f), glm::vec3(0.077f, 0.077f, 0.068f));
  addBox(_room, glm::vec3(-1.092f, 1.918f, 1.486f), glm::vec3(0.073f, 0.073f, 0.063f));
  addBox(_room, glm::vec3(-1.010f, 1.998f, 1.440f), glm::vec3(0.070f, 0.069f, 0.059f));
  addBox(_room, glm::vec3(-0.927f, 2.078f, 1.394f), glm::vec3(0.066f, 0.065f, 0.054f));

  //The smith: the arm, the palm, the fingers, two loose cables
  addBox(_room, glm::vec3(1.892f, 0.933f, 1.818f), glm::vec3(0.208f, 0.211f, 0.212f));
  addBox(_room, glm::vec3(1.717f, 1.065f, 1.775f), glm::vec3(0.232f, 0.212f, 0.201f));
  addBox(_room, glm::vec3(1.450f, 1.194f, 1.716f), glm::vec3(0.238f, 0.220f, 0.212f));
  addBox(_room, glm::vec3(1.119f, 1.445f, 1.616f), glm::vec3(0.155f, 0.127f, 0.131f));
  addBox(_room, glm::vec3(0.925f, 1.477f, 1.560f), glm::vec3(0.150f, 0.118f, 0.122f));
  addBox(_room, glm::vec3(0.765f, 1.401f, 1.511f), glm::vec3(0.099f, 0.121f, 0.088f));
  addBox(_room, glm::vec3(0.693f, 1.242f, 1.481f), glm::vec3(0.084f, 0.111f, 0.071f));
  addBox(_room, glm::vec3(1.230f, 1.068f, 1.729f), glm::vec3(0.135f, 0.113f, 0.121f));
  addBox(_room, glm::vec3(1.070f, 1.076f, 1.667f), glm::vec3(0.127f, 0.098f, 0.108f));
  addBox(_room, glm::vec3(0.910f, 1.084f, 1.605f), glm::vec3(0.120f, 0.083f, 0.096f));
  addBox(_room, glm::vec3(0.749f, 1.092f, 1.544f), glm::vec3(0.112f, 0.068f, 0.084f));
  addBox(_room, glm::vec3(1.217f, 1.668f, 1.857f), glm::vec3(0.056f, 0.054f, 0.048f));
  addBox(_room, glm::vec3(1.290f, 1.600f, 1.907f), glm::vec3(0.056f, 0.055f, 0.048f));
  addBox(_room, glm::vec3(1.363f, 1.531f, 1.957f), glm::vec3(0.057f, 0.055f, 0.049f));
  addBox(_room, glm::vec3(1.436f, 1.462f, 2.007f), glm::vec3(0.057f, 0.056f, 0.049f));
  addBox(_room, glm::vec3(1.509f, 1.393f, 2.058f), glm::vec3(0.058f, 0.056f, 0.050f));
  addBox(_room, glm::vec3(1.472f, 0.339f, 1.825f), glm::vec3(0.073f, 0.040f, 0.035f));
  addBox(_room, glm::vec3(1.590f, 0.367f, 1.839f), glm::vec3(0.073f, 0.041f, 0.036f));
  addBox(_room, glm::vec3(1.707f, 0.395f, 1.853f), glm::vec3(0.073f, 0.041f, 0.036f));
  addBox(_room, glm::vec3(1.824f, 0.422f, 1.867f), glm::vec3(0.074f, 0.042f, 0.037f));
  addBox(_room, glm::vec3(1.941f, 0.450f, 1.881f), glm::vec3(0.074f, 0.042f, 0.037f));

  //The sticks. Fire flies through the flame above them
  addBox(_room, glm::vec3(0.0f, 0.045f, 2.15f), glm::vec3(0.13f, 0.045f, 0.08f));
}

/**********************************************************ROOMS*************************************************************************/

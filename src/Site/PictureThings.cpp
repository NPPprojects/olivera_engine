#include "PictureThings.h"

#include <algorithm>
#include <cmath>

//Width of a film for its height
const double PictureThings::FILM_SHAPE = 9.0 / 16.0;

const double PictureThings::GAP = 0.06;

int PictureThings::getRoom(int _name)
{
  if (_name == ENGINE)
  {
    return PictureOrder::CONTROL;
  }
  return ROOM;
}

glm::dvec2 PictureThings::project(glm::dvec3 _point, glm::dvec2 _head)
{
  //The floor, the distance to the wall and the size of the wall are the same as in PictureWalk
  glm::dvec2 point = glm::dvec2(_point.x, _point.y - 1.28);
  return (_head + (point - _head) * 5.0 / (5.0 - _point.z)) / 3.6;
}

std::vector<glm::dvec3> PictureThings::getGlass()
{
  std::vector<glm::dvec2> sides = { glm::dvec2(-1.0, 1.0), glm::dvec2(1.0, 1.0), glm::dvec2(1.0, -1.0), glm::dvec2(-1.0, -1.0) };
  std::vector<glm::dvec3> corners;
  for (glm::dvec2 side : sides)
  {
    double along = side.x * 0.68;
    corners.push_back(glm::dvec3(1.32 + along * std::cos(0.30), 1.47 + side.y * 0.425, 1.05 + along * std::sin(0.30)));
  }
  return corners;
}

glm::dvec3 PictureThings::getMiddle(int _name)
{
  std::vector<glm::dvec3> middles = { glm::dvec3(1.35, 1.08, 1.72), glm::dvec3(-0.62, 0.57, 1.70), glm::dvec3(-0.12, 2.36, 1.90), glm::dvec3(1.32, 1.47, 1.05) };
  return middles.at(_name);
}

glm::dvec3 PictureThings::getHalf(int _name)
{
  std::vector<glm::dvec3> halves = { glm::dvec3(0.64, 1.09, 0.46), glm::dvec3(0.70, 0.59, 0.66), glm::dvec3(0.50, 0.56, 0.12), glm::dvec3(0.67, 0.445, 0.23) };
  return halves.at(_name);
}

std::vector<glm::dvec3> PictureThings::getCornersOf(glm::dvec3 _middle, glm::dvec3 _half)
{
  std::vector<glm::dvec3> corners;
  for (int i = 0; i < 8; i++)
  {
    glm::dvec3 side = glm::dvec3((i & 1) * 2 - 1, (i & 2) - 1, (i & 4) / 2 - 1);
    corners.push_back(_middle + side * _half);
  }
  return corners;
}

std::vector<glm::dvec3> PictureThings::getCorners(int _name)
{
  return getCornersOf(getMiddle(_name), getHalf(_name));
}

std::vector<glm::dvec3> PictureThings::getShownCorners(int _name, double _aspect)
{
  if (_name == ENGINE)
  {
    return getGlass();
  }
  glm::dvec3 middle = getMiddle(_name);
  glm::dvec3 half = getHalf(_name);
  if (_name == SQUAT)
  {
    double from = 0.62;
    if (getIsUpright(_aspect) == true)
    {
      from = 1.12;
    }
    double top = middle.y + half.y;
    middle.y = (from + top) / 2.0;
    half.y = (top - from) / 2.0;
  }
  return getCornersOf(middle, half);
}

glm::dvec2 PictureThings::getHead(int _name)
{
  std::vector<glm::dvec2> heads = { glm::dvec2(0.55, -0.10), glm::dvec2(-0.30, 0.10), glm::dvec2(-0.12, 0.25), glm::dvec2(0.45, 0.19) };
  return heads.at(_name);
}

bool PictureThings::getIsUpright(double _aspect)
{
  return _aspect < 1.15;
}

PictureThings::Area PictureThings::getFilm(int _name, double _aspect)
{
  double height = 0.90;
  if (getIsUpright(_aspect) == true)
  {
    //Under the rings and the bar, and over the bench
    height = std::min(0.61, (_aspect - 2.0 * GAP) / FILM_SHAPE);
  }
  glm::dvec2 half = glm::dvec2(height * FILM_SHAPE, height);

  glm::dvec2 middle = glm::dvec2(_aspect - GAP - half.x, 0.0);
  if (getIsUpright(_aspect) == true)
  {
    middle = glm::dvec2(0.0, half.y + GAP - 1.0);
    if (_name == BENCH)
    {
      middle.y = -middle.y;
    }
  }
  else if (_name == SQUAT)
  {
    //The rack is at the right wall
    middle.x = -middle.x;
  }

  Area area;
  area.low = middle - half;
  area.high = middle + half;
  return area;
}

PictureThings::Area PictureThings::getRest(int _name, double _aspect)
{
  if (_name == ENGINE)
  {
    //As big as it fits, like the monitor on the left
    Area all;
    all.high = glm::dvec2(_aspect, 1.0) * 0.93;
    all.low = -all.high;
    return all;
  }
  Area film = getFilm(_name, _aspect);
  Area area;
  area.low = glm::dvec2(GAP - _aspect, GAP / 2.0 - 1.0);
  area.high = -area.low;
  if (getIsUpright(_aspect) == true)
  {
    if (_name == BENCH)
    {
      area.high.y = film.low.y - GAP / 2.0;
    }
    else
    {
      area.low.y = film.high.y + GAP / 2.0;
    }
  }
  else if (_name == SQUAT)
  {
    area.low.x = film.high.x + GAP;
  }
  else
  {
    area.high.x = film.low.x - GAP;
  }
  return area;
}

#include "PictureMaths.h"

#include <cmath>

glm::dvec2 PictureMaths::multiply(glm::dvec2 _a, glm::dvec2 _b)
{
  return glm::dvec2(_a.x * _b.x - _a.y * _b.y, _a.x * _b.y + _a.y * _b.x);
}

glm::dvec2 PictureMaths::divide(glm::dvec2 _a, glm::dvec2 _b)
{
  return glm::dvec2(_a.x * _b.x + _a.y * _b.y, _a.y * _b.x - _a.x * _b.y) / glm::dot(_b, _b);
}

glm::dvec2 PictureMaths::logarithm(glm::dvec2 _z)
{
  return glm::dvec2(std::log(glm::length(_z)), std::atan2(_z.y, _z.x));
}

glm::dvec2 PictureMaths::exponential(glm::dvec2 _z)
{
  return std::exp(_z.x) * glm::dvec2(std::cos(_z.y), std::sin(_z.y));
}

double PictureMaths::ease(double _start, double _end, double _value)
{
  double t = glm::clamp((_value - _start) / (_end - _start), 0.0, 1.0);
  return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}

int PictureMaths::wrap(int _value, int _count)
{
  return ((_value % _count) + _count) % _count;
}

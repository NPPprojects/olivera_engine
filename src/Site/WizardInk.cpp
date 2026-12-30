#include "WizardInk.h"
#include "WizardLayout.h"

#include <algorithm>
#include <cmath>

WizardInk::WizardInk(std::shared_ptr<WizardLayout> _layout)
{
  layout = _layout;
  setDepth(0.0f);
  shade = 1.0f;

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(glm::vec4), (void*)0);
  glBindVertexArray(0);
}

void WizardInk::clear()
{
  vertices.clear();
}

void WizardInk::setDepth(float _z)
{
  depth = _z;
  from = glm::vec2(0.0f);
  direction = glm::vec2(0.0f);
  slope = 0.0f;
}

void WizardInk::setSlope(glm::vec2 _from, glm::vec2 _direction, float _slope)
{
  from = _from;
  direction = _direction;
  slope = _slope;
}

void WizardInk::setIsPaper(bool _isPaper)
{
  shade = 1.0f;
  if (_isPaper == true)
  {
    shade = 0.0f;
  }
}

void WizardInk::addPoint(glm::vec2 _point)
{
  float z = std::min(depth + glm::dot(_point - from, direction) * slope, 0.5f);
  vertices.push_back(glm::vec4(layout->toDepth(_point, z), shade));
}

void WizardInk::drawFan(const std::vector<glm::vec2>& _points)
{
  for (int i = 2; i < (int)_points.size(); i++)
  {
    addPoint(_points.at(0));
    addPoint(_points.at(i - 1));
    addPoint(_points.at(i));
  }
}

void WizardInk::drawStrip(const std::vector<glm::vec2>& _left, const std::vector<glm::vec2>& _right)
{
  for (int i = 1; i < (int)_left.size(); i++)
  {
    addPoint(_left.at(i - 1));
    addPoint(_right.at(i - 1));
    addPoint(_left.at(i));
    addPoint(_left.at(i));
    addPoint(_right.at(i - 1));
    addPoint(_right.at(i));
  }
}

glm::vec2 WizardInk::getSide(const std::vector<glm::vec2>& _points, int _index)
{
  glm::vec2 along = _points.at(std::min(_index + 1, (int)_points.size() - 1)) - _points.at(std::max(_index - 1, 0));
  float length = std::max(glm::length(along), 0.0001f);
  return glm::vec2(-along.y, along.x) / length;
}

void WizardInk::drawLine(const std::vector<glm::vec2>& _points, float _width)
{
  if (_points.size() < 2)
  {
    return;
  }
  std::vector<glm::vec2> left;
  std::vector<glm::vec2> right;
  for (int i = 0; i < (int)_points.size(); i++)
  {
    glm::vec2 side = getSide(_points, i) * _width * 0.5f;
    left.push_back(_points.at(i) + side);
    right.push_back(_points.at(i) - side);
  }
  drawStrip(left, right);
}

void WizardInk::drawLoop(std::vector<glm::vec2> _points, float _width)
{
  _points.push_back(_points.at(0));
  _points.push_back(_points.at(1));
  drawLine(_points, _width);
}

void WizardInk::drawBrush(const std::vector<glm::vec2>& _points, float _width)
{
  if (_points.size() < 2)
  {
    return;
  }
  std::vector<glm::vec2> left;
  std::vector<glm::vec2> right;
  for (int i = 0; i < (int)_points.size(); i++)
  {
    float along = (float)i / (_points.size() - 1);
    float width = _width * std::pow(std::max(std::sin(3.1415927f * std::min(1.0f, 0.12f + along * 0.88f)), 0.0f), 0.8f) * 0.5f + 0.25f;
    glm::vec2 side = getSide(_points, i) * width;
    left.push_back(_points.at(i) + side);
    right.push_back(_points.at(i) - side);
  }
  drawStrip(left, right);
}

glm::vec2 WizardInk::turn(float _angle)
{
  return glm::vec2(std::cos(_angle), std::sin(_angle));
}

std::vector<glm::vec2> WizardInk::arc(glm::vec2 _center, float _radius, float _from, float _to)
{
  std::vector<glm::vec2> points;
  int steps = std::max(4.0f, std::ceil(std::abs(_to - _from) * std::sqrt(std::max(_radius, 1.0f)) * 1.6f));
  for (int i = 0; i <= steps; i++)
  {
    points.push_back(_center + _radius * turn(glm::mix(_from, _to, (float)i / steps)));
  }
  return points;
}

void WizardInk::drawDisc(glm::vec2 _center, float _radius)
{
  drawFan(arc(_center, _radius, 0.0f, 6.2831853f));
}

void WizardInk::drawArc(glm::vec2 _center, float _radius, float _from, float _to, float _width)
{
  drawLine(arc(_center, _radius, _from, _to), _width);
}

void WizardInk::draw()
{
  if (vertices.empty())
  {
    return;
  }
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec4), &vertices.at(0), GL_STREAM_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, vertices.size());
  glBindVertexArray(0);
}

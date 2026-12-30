#include "ChipsView.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

void ChipsView::setShape(bool _isTall, float _aspect)
{
  isTall = _isTall;
  halfSize.x = 8.4f;
  if (isTall == true)
  {
    halfSize.x = 6.2f;
  }
  halfSize.y = halfSize.x / _aspect;
}

void ChipsView::setTurn(glm::vec2 _turn)
{
  turn = _turn;
}

bool ChipsView::getIsTall()
{
  return isTall;
}

glm::vec2 ChipsView::getTable()
{
  if (isTall == true)
  {
    return glm::vec2(7.8f, 11.4f);
  }
  return glm::vec2(10.4f, 9.2f);
}

glm::vec2 ChipsView::getHalfSize()
{
  return halfSize;
}

glm::vec3 ChipsView::getEye()
{
  float rise = 0.56f + turn.y;
  if (isTall == true)
  {
    rise = 0.63f + turn.y;
  }
  return glm::vec3(std::sin(turn.x) * std::cos(rise), std::sin(rise), std::cos(turn.x) * std::cos(rise)) * 32.0f;
}

glm::mat4 ChipsView::getView()
{
  return glm::lookAt(getEye(), glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
}

glm::mat4 ChipsView::getProjection()
{
  float near = 8.0f;
  glm::vec2 corner = halfSize * near / 32.0f;
  return glm::frustum(-corner.x, corner.x, -corner.y, corner.y, near, 90.0f);
}

glm::vec3 ChipsView::project(glm::vec3 _point)
{
  glm::vec3 seen = glm::vec3(getView() * glm::vec4(_point, 1.0f));
  float size = 32.0f / -seen.z;
  return glm::vec3(seen.x * size, seen.y * size, size);
}

glm::vec3 ChipsView::getRay(glm::vec2 _place)
{
  glm::vec3 ray = glm::normalize(glm::vec3(_place * halfSize, -32.0f));
  return glm::transpose(glm::mat3(getView())) * ray;
}

float ChipsView::findMark(ChipsPhysics &_physics, int _chip, glm::vec3 &_mark)
{
  const Chip &chip = _physics.getChips()[_chip];
  glm::vec3 eye = getEye();
  glm::vec3 front = eye - chip.position;
  front -= chip.axis * glm::dot(front, chip.axis);
  if (glm::dot(front, front) < 0.0001f)
  {
    front = chip.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
  }
  front = glm::normalize(front);
  glm::vec3 right = glm::cross(chip.axis, front);

  const int steps = 60;
  const float width = 0.93f;
  int run = 0;
  int best = 0;
  int end = 0;
  for (int i = 0; i <= steps; i++)
  {
    float across = (i * 2.0f / steps - 1.0f) * width;
    glm::vec3 point = chip.position + right * across + front * std::sqrt(1.0f - across * across);
    bool isSeen = true;
    for (int j = -1; j < 2 && isSeen == true; j += 2)
    {
      isSeen = !_physics.isHidden(eye, point + chip.axis * (j * ChipsPhysics::HEIGHT * 0.22f), _chip);
    }
    run++;
    if (isSeen == false)
    {
      run = 0;
    }
    if (run > best)
    {
      best = run;
      end = i;
    }
  }

  float across = ((end - best * 0.5f) * 2.0f / steps - 1.0f) * width;
  _mark = glm::inverse(chip.rotation) * (right * across + front * std::sqrt(std::max(0.0f, 1.0f - across * across)));
  return best * 2.0f * width / steps;
}

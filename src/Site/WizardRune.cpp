#include "WizardRune.h"

#include <algorithm>
#include <cmath>
#include <limits>

const int WizardRune::PASS = 70;
const int WizardRune::COUNT;

WizardRune::WizardRune()
{
  std::vector<glm::vec2> mirrored;
  for (int i = 0; i < 49; i++)
  {
    float angle = 1.5707963f + i / 48.0f * 6.2831853f;
    path.push_back(glm::vec2(std::cos(angle), std::sin(angle)));
  }
  path.push_back(glm::vec2(0.0f, -1.9f));
  for (glm::vec2 point : path)
  {
    mirrored.push_back(glm::vec2(-point.x, point.y));
  }

  float length;
  runes.push_back(fit(path, length));
  lengths.push_back(length);
  runes.push_back(fit(mirrored, length));
  lengths.push_back(length);
}

std::vector<glm::vec2> WizardRune::getPath()
{
  return path;
}

float WizardRune::getLength(const std::vector<glm::vec2>& _points)
{
  float length = 0.0f;
  for (int i = 1; i < (int)_points.size(); i++)
  {
    length += glm::distance(_points.at(i - 1), _points.at(i));
  }
  return length;
}

std::vector<glm::vec2> WizardRune::spread(const std::vector<glm::vec2>& _points, int _count)
{
  std::vector<glm::vec2> result;
  if (_points.size() < 2)
  {
    result.assign(_count, _points.at(0));
    return result;
  }

  float step = getLength(_points) / (_count - 1);
  float passed = 0.0f;
  float piece = glm::distance(_points.at(0), _points.at(1));
  int i = 1;
  for (int k = 0; k < _count; k++)
  {
    while (i < (int)_points.size() - 1 && passed + piece < step * k)
    {
      passed += piece;
      i++;
      piece = glm::distance(_points.at(i - 1), _points.at(i));
    }
    float share = glm::clamp((step * k - passed) / std::max(piece, 0.000001f), 0.0f, 1.0f);
    result.push_back(glm::mix(_points.at(i - 1), _points.at(i), share));
  }
  return result;
}

std::vector<glm::vec2> WizardRune::fit(const std::vector<glm::vec2>& _points, float& _length)
{
  std::vector<glm::vec2> result = spread(_points, COUNT);
  glm::vec2 center = glm::vec2(0.0f);
  for (glm::vec2 point : result)
  {
    center += point / (float)COUNT;
  }

  float size = 0.0f;
  for (glm::vec2 point : result)
  {
    size += glm::dot(point - center, point - center) / COUNT;
  }
  size = std::sqrt(size);
  if (size <= 0.0f)
  {
    size = 1.0f;
  }

  for (int i = 0; i < COUNT; i++)
  {
    result.at(i) = (result.at(i) - center) / size;
  }
  _length = getLength(_points) / size;
  return result;
}

int WizardRune::compare(std::vector<glm::vec2> _drawn)
{
  if (_drawn.size() < 2)
  {
    return 0;
  }

  const float infinity = std::numeric_limits<float>::infinity();
  float length;
  std::vector<glm::vec2> drawn = fit(_drawn, length);
  float best = infinity;

  for (int k = 0; k < (int)runes.size(); k++)
  {
    //How far each point is from its partner on the rune, which may be up to 5 points early or late
    std::vector<float> row(COUNT + 1, infinity);
    row.at(0) = 0.0f;
    for (int i = 1; i <= COUNT; i++)
    {
      std::vector<float> next(COUNT + 1, infinity);
      for (int j = std::max(1, i - 5); j <= std::min(COUNT, i + 5); j++)
      {
        next.at(j) = glm::distance(drawn.at(i - 1), runes.at(k).at(j - 1)) + std::min(row.at(j - 1), std::min(row.at(j), next.at(j - 1)));
      }
      row = next;
    }

    //A scribble is much longer than the rune, a line much shorter
    float wander = std::abs(std::log(std::max(length, 0.0001f) / lengths.at(k)));
    best = std::min(best, row.at(COUNT) / COUNT * 1.2f + std::max(0.0f, wander - 0.08f) * 0.9f);
  }
  return std::round(100.0f / (1.0f + (best / 0.47f) * (best / 0.47f)));
}

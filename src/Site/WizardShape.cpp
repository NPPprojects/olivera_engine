#include "WizardShape.h"
#include "WizardLayout.h"
#include "WizardMesh.h"

#include <algorithm>
#include <cmath>

void WizardShape::setMaterial(Material _material, float _lightness)
{
  material = _material;
  lightness = _lightness;
}

void WizardShape::setIsAlong(bool _isAlong)
{
  isAlong = _isAlong;
}

void WizardShape::setPattern(const std::vector<glm::vec2>& _pattern)
{
  pattern = _pattern;
}

void WizardShape::setShade(const std::vector<float>& _shade)
{
  shade = _shade;
}

void WizardShape::addGrid(const std::vector<glm::vec3>& _points, int _columns, bool _isClosed, bool _isInside)
{
  int rows = _points.size() / _columns;
  int across = _columns;
  if (_isClosed == true)
  {
    //The first column again, so that the lines don't run back
    across++;
  }

  //How far each row and column is along the surface, on average
  std::vector<float> down(rows, 0.0f);
  std::vector<float> around(across, 0.0f);
  std::vector<glm::vec3> centers(rows, glm::vec3(0.0f));
  for (int r = 0; r < rows; r++)
  {
    for (int c = 0; c < across; c++)
    {
      glm::vec3 point = _points.at(r * _columns + c % _columns);
      if (r > 0)
      {
        down.at(r) += glm::distance(point, _points.at((r - 1) * _columns + c % _columns)) / across;
      }
      if (c > 0)
      {
        around.at(c) += glm::distance(point, _points.at(r * _columns + c - 1)) / rows;
      }
      if (c < _columns)
      {
        centers.at(r) += point / (float)_columns;
      }
    }
    if (r > 0)
    {
      down.at(r) += down.at(r - 1);
    }
  }
  for (int c = 1; c < across; c++)
  {
    around.at(c) += around.at(c - 1);
  }

  std::vector<glm::vec3> normals;
  float outward = 0.0f;
  for (int r = 0; r < rows; r++)
  {
    for (int c = 0; c < across; c++)
    {
      int before = std::max(c - 1, 0);
      int after = std::min(c + 1, _columns - 1);
      if (_isClosed == true)
      {
        before = (c + _columns - 1) % _columns;
        after = (c + 1) % _columns;
      }
      glm::vec3 alongRow = _points.at(r * _columns + after) - _points.at(r * _columns + before);
      glm::vec3 alongColumn = _points.at(std::min(r + 1, rows - 1) * _columns + c % _columns) - _points.at(std::max(r - 1, 0) * _columns + c % _columns);
      glm::vec3 normal = glm::cross(alongRow, alongColumn);
      if (glm::length(normal) > 0.0000001f)
      {
        normal = glm::normalize(normal);
      }
      normals.push_back(normal);
      if (_isClosed == true)
      {
        outward += glm::dot(normal, _points.at(r * _columns + c % _columns) - centers.at(r));
      }
      else
      {
        outward += normal.y;
      }
    }
  }

  bool isTurned = outward < 0.0f;
  if (_isInside == true)
  {
    isTurned = !isTurned;
  }

  unsigned int first = vertices.size();
  for (int r = 0; r < rows; r++)
  {
    for (int c = 0; c < across; c++)
    {
      int index = r * _columns + c % _columns;
      olivera::Vertex vertex;
      vertex.Position = _points.at(index);
      vertex.Normal = normals.at(r * across + c);
      if (isTurned == true)
      {
        vertex.Normal = -vertex.Normal;
      }
      vertex.TexCoords = glm::vec2(down.at(r), around.at(c));
      if (isAlong == true)
      {
        vertex.TexCoords = glm::vec2(around.at(c), down.at(r));
      }
      vertex.Tangent = glm::vec3((float)material, lightness, 0.0f);
      if (!shade.empty())
      {
        vertex.Tangent.z = shade.at(index);
      }
      vertex.Bitangent = glm::vec3(9.0f, 0.0f, 0.0f);
      if (!pattern.empty())
      {
        vertex.Bitangent = glm::vec3(pattern.at(index), 0.0f);
      }
      vertices.push_back(vertex);
    }
  }

  for (int r = 0; r < rows - 1; r++)
  {
    for (int c = 0; c < across - 1; c++)
    {
      unsigned int a = first + r * across + c;
      unsigned int b = a + 1;
      unsigned int d = a + across;
      unsigned int e = d + 1;
      if (isTurned == true)
      {
        std::swap(b, d);
      }
      indices.insert(indices.end(), { a, b, d, b, e, d });
    }
  }
  pattern.clear();
  shade.clear();
}

void WizardShape::addTube(const std::vector<glm::vec3>& _line, const std::vector<float>& _radius, int _columns)
{
  std::vector<glm::vec3> points;
  int last = _line.size() - 1;
  glm::vec3 side = glm::vec3(0.0f, 0.0f, -1.0f);
  glm::vec3 direction = glm::normalize(_line.at(1) - _line.at(0));
  if (std::abs(glm::dot(side, direction)) > 0.8f)
  {
    side = glm::vec3(0.0f, -1.0f, 0.0f);
  }

  for (int i = 0; i <= last; i++)
  {
    direction = glm::normalize(_line.at(std::min(i + 1, last)) - _line.at(std::max(i - 1, 0)));
    side = glm::normalize(side - direction * glm::dot(side, direction));
    glm::vec3 up = glm::cross(direction, side);

    //Round ends
    int caps = 1;
    if (i == 0 || i == last)
    {
      caps = 5;
    }
    for (int k = 0; k < caps; k++)
    {
      float angle = 0.0f;
      if (i == 0)
      {
        angle = -1.5707963f + k * 0.3926991f;
      }
      if (i == last)
      {
        angle = k * 0.3926991f;
      }
      glm::vec3 center = _line.at(i) + direction * std::sin(angle) * _radius.at(i) * 0.8f;
      float radius = std::max(std::cos(angle), 0.01f) * _radius.at(i);
      for (int c = 0; c < _columns; c++)
      {
        float turn = c * 6.2831853f / _columns;
        points.push_back(center + (side * std::cos(turn) + up * std::sin(turn)) * radius);
      }
    }
  }
  addGrid(points, _columns, true, false);
}

void WizardShape::addTriangle(glm::vec3 _a, glm::vec3 _b, glm::vec3 _c)
{
  olivera::Vertex vertex;
  vertex.Normal = glm::normalize(glm::cross(_b - _a, _c - _a));
  vertex.TexCoords = glm::vec2(0.0f);
  vertex.Tangent = glm::vec3((float)material, lightness, 0.0f);
  vertex.Bitangent = glm::vec3(9.0f, 0.0f, 0.0f);
  for (glm::vec3 corner : { _a, _b, _c })
  {
    indices.push_back(vertices.size());
    vertex.Position = corner;
    vertices.push_back(vertex);
  }
}

void WizardShape::addBox(glm::vec3 _low, glm::vec3 _high)
{
  glm::vec3 center = (_low + _high) * 0.5f;
  glm::vec3 half = (_high - _low) * 0.5f;
  for (int axis = 0; axis < 3; axis++)
  {
    for (int direction = -1; direction < 2; direction += 2)
    {
      glm::vec3 normal = glm::vec3(0.0f);
      glm::vec3 right = glm::vec3(0.0f);
      normal[axis] = direction;
      right[(axis + 1) % 3] = 1.0f;
      glm::vec3 up = glm::cross(normal, right);

      unsigned int first = vertices.size();
      for (int i = 0; i < 4; i++)
      {
        glm::vec2 corner = glm::vec2((float)(i % 2) * 2.0f - 1.0f, (float)(i / 2) * 2.0f - 1.0f);
        glm::vec3 place = (normal + right * corner.x + up * corner.y) * half;
        olivera::Vertex vertex;
        vertex.Position = center + place;
        vertex.Normal = normal;
        vertex.TexCoords = glm::vec2(place.x + place.y * 0.6f + place.z, place.y - place.x * 0.6f + place.z);
        vertex.Tangent = glm::vec3((float)material, lightness, 0.0f);
        vertex.Bitangent = glm::vec3(0.0f);

        //The front, measured from its top left corner
        if (axis == 2 && direction == 1)
        {
          vertex.Bitangent = glm::vec3(place.x + half.x, half.y - place.y, 0.0f);
        }
        vertices.push_back(vertex);
      }
      indices.insert(indices.end(), { first, first + 1, first + 2, first + 1, first + 3, first + 2 });
    }
  }
}

void WizardShape::addBall(glm::vec3 _center, glm::vec3 _radius, float _rough, float _seed)
{
  const int rows = 9;
  const int columns = 14;
  std::vector<glm::vec3> points;
  for (int r = 0; r < rows; r++)
  {
    float down = r * 3.1415927f / (rows - 1);
    for (int c = 0; c < columns; c++)
    {
      float turn = c * 6.2831853f / columns;
      float bump = 1.0f + _rough * (WizardLayout::hash(c + _seed, r * (std::sin(down) > 0.1f)) - 0.5f);
      points.push_back(_center + _radius * bump * glm::vec3(std::sin(down) * std::cos(turn), std::cos(down), std::sin(down) * std::sin(turn)));
    }
  }
  addGrid(points, columns, true, false);
}

std::vector<glm::vec3> WizardShape::curve(const std::vector<glm::vec3>& _points, int _steps)
{
  std::vector<glm::vec3> result;
  int last = _points.size() - 1;
  for (int i = 0; i < last; i++)
  {
    glm::vec3 a = _points.at(std::max(i - 1, 0));
    glm::vec3 b = _points.at(i);
    glm::vec3 c = _points.at(i + 1);
    glm::vec3 d = _points.at(std::min(i + 2, last));
    for (int k = 0; k < _steps; k++)
    {
      float t = (float)k / _steps;
      result.push_back(0.5f * (2.0f * b + (c - a) * t + (2.0f * a - 5.0f * b + 4.0f * c - d) * t * t + (3.0f * b - a - 3.0f * c + d) * t * t * t));
    }
  }
  result.push_back(_points.at(last));
  return result;
}

std::shared_ptr<WizardMesh> WizardShape::build()
{
  return std::make_shared<WizardMesh>(vertices, indices);
}

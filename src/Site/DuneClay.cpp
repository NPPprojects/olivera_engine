#include "DuneClay.h"
#include "DuneGeometry.h"

#include <algorithm>
#include <cmath>

glm::vec3 DuneClay::getSlope(DuneForm &_form, glm::vec3 _point, float _reach)
{
  glm::vec3 x = glm::vec3(_reach, 0.0f, 0.0f);
  glm::vec3 y = glm::vec3(0.0f, _reach, 0.0f);
  glm::vec3 z = glm::vec3(0.0f, 0.0f, _reach);
  glm::vec3 slope = glm::vec3(_form.getDistance(_point + x) - _form.getDistance(_point - x), _form.getDistance(_point + y) - _form.getDistance(_point - y), _form.getDistance(_point + z) - _form.getDistance(_point - z));
  return slope / std::max(glm::length(slope), 0.000001f);
}

void DuneClay::addSkin(DuneGeometry &_geometry, DuneForm &_form, glm::vec3 _low, glm::vec3 _high, float _cell, bool _isMirrored)
{
  const int BLOCK = 6;
  glm::ivec3 size = glm::ivec3(glm::ceil((_high - _low) / _cell / (float)BLOCK)) * BLOCK + 1;
  if (_isMirrored == true)
  {
    _low.x = (size.x - 1) * _cell * -0.5f;
  }
  std::vector<float> distances((size_t)size.x * size.y * size.z, _cell * 4.0f);

  //Most of the box is far from the surface, so ask once for each block first
  float reach = _cell * BLOCK * 1.3f;
  int half = size.x;
  if (_isMirrored == true)
  {
    half = size.x / 2 + 1;
  }
  for (int bz = 0; bz < size.z; bz += BLOCK)
  {
    for (int by = 0; by < size.y; by += BLOCK)
    {
      for (int bx = 0; bx < half; bx += BLOCK)
      {
        float middle = _form.getDistance(_low + (glm::vec3(bx, by, bz) + BLOCK * 0.5f) * _cell);
        for (int z = bz; z < std::min(bz + BLOCK, size.z); z++)
        {
          for (int y = by; y < std::min(by + BLOCK, size.y); y++)
          {
            for (int x = bx; x < std::min(bx + BLOCK, size.x); x++)
            {
              float distance = middle;
              if (std::abs(middle) < reach)
              {
                distance = _form.getDistance(_low + glm::vec3(x, y, z) * _cell);
              }
              distances.at(x + (size_t)size.x * (y + (size_t)size.y * z)) = distance;
            }
          }
        }
      }
    }
  }

  for (size_t i = 0; i < distances.size() && _isMirrored == true; i++)
  {
    int x = i % size.x;
    if (x >= half)
    {
      distances[i] = distances[i - x + size.x - 1 - x];
    }
  }

  //One point in every cell that the surface goes through, moved onto the surface itself
  std::vector<int> points(distances.size(), -1);
  size_t alongY = size.x;
  size_t alongZ = (size_t)size.x * size.y;
  for (int z = 0; z + 1 < size.z; z++)
  {
    for (int y = 0; y + 1 < size.y; y++)
    {
      for (int x = 0; x + 1 < size.x; x++)
      {
        size_t at = x + alongY * y + alongZ * z;
        float corner[8];
        int inside = 0;
        for (int i = 0; i < 8; i++)
        {
          corner[i] = distances[at + (i & 1) + alongY * ((i >> 1) & 1) + alongZ * ((i >> 2) & 1)];
          if (corner[i] < 0.0f)
          {
            inside++;
          }
        }
        if (inside == 0 || inside == 8)
        {
          continue;
        }

        glm::vec3 sum = glm::vec3(0.0f);
        int crossings = 0;
        for (int i = 0; i < 8; i++)
        {
          for (int axis = 0; axis < 3; axis++)
          {
            int other = i | (1 << axis);
            if (other == i || (corner[i] < 0.0f) == (corner[other] < 0.0f))
            {
              continue;
            }
            glm::vec3 place = glm::vec3(i & 1, (i >> 1) & 1, (i >> 2) & 1);
            place[axis] += corner[i] / (corner[i] - corner[other]);
            sum += place;
            crossings++;
          }
        }
        glm::vec3 point = _low + (glm::vec3(x, y, z) + sum / (float)crossings) * _cell;
        for (int i = 0; i < 2; i++)
        {
          float distance = glm::clamp(_form.getDistance(point), -_cell * 0.5f, _cell * 0.5f);
          point -= getSlope(_form, point, _cell * 0.3f) * distance;
        }
        points[at] = _geometry.addVertex(point, getSlope(_form, point, _cell * 0.35f), glm::vec2(0.0f), _form.getMaterial(point));
      }
    }
  }

  //Four cells meet at every edge that crosses the surface
  for (int z = 1; z + 1 < size.z; z++)
  {
    for (int y = 1; y + 1 < size.y; y++)
    {
      for (int x = 1; x + 1 < size.x; x++)
      {
        size_t at = x + alongY * y + alongZ * z;
        size_t steps[3] = { 1, alongY, alongZ };
        for (int axis = 0; axis < 3; axis++)
        {
          bool isInside = distances[at] < 0.0f;
          if (isInside == (distances[at + steps[axis]] < 0.0f))
          {
            continue;
          }
          size_t u = steps[(axis + 1) % 3];
          size_t v = steps[(axis + 2) % 3];
          int quad[4] = { points[at - u - v], points[at - v], points[at], points[at - u] };
          if (quad[0] < 0 || quad[1] < 0 || quad[2] < 0 || quad[3] < 0)
          {
            continue;
          }
          if (isInside == true)
          {
            _geometry.addTriangle(quad[0], quad[1], quad[2]);
            _geometry.addTriangle(quad[0], quad[2], quad[3]);
          }
          else
          {
            _geometry.addTriangle(quad[0], quad[2], quad[1]);
            _geometry.addTriangle(quad[0], quad[3], quad[2]);
          }
        }
      }
    }
  }
}

#include "ModelShape.h"
#include "ModelFile.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <unordered_map>

//Faces that lean further apart than 35 degrees meet in a sharp edge
const double CREASE = 0.819152;

ModelShape::ModelShape(std::string _path)
{
  triangleCount = 0;
  edgeCount = 0;
  radius = 0.0f;
  biggest = 1.0;
  isInsideOut = false;
  lowest = glm::dvec3(0.0);
  highest = glm::dvec3(0.0);

  ModelFile file(_path);
  positions = file.getPositions();
  corners = file.getCorners();
  starts = file.getStarts();
  unit = file.getUnit();

  if (!measure())
  {
    return;
  }
  weld();
  findFaces();
  if (triangles.empty())
  {
    return;
  }
  findEdges();
  findBodies();
  findNormals();
  buildSurface();
  buildEdges();

  //The graphics chip has its own copy of everything now
  positions = std::vector<double>();
  corners = std::vector<int>();
  points = std::vector<glm::dvec3>();
  groups = std::vector<int>();
  faceNormals = std::vector<glm::dvec3>();
  areas = std::vector<double>();
  angles = std::vector<double>();
  triangles = std::vector<int>();
  edgeFaces = std::vector<EdgeFaces>();
  vertices = std::vector<olivera::Vertex>();
  vertexOfCorner = std::vector<int>();
}

bool ModelShape::measure()
{
  if (corners.empty())
  {
    return false;
  }
  lowest = glm::dvec3(std::numeric_limits<double>::max());
  highest = -lowest;
  for (int corner : corners)
  {
    glm::dvec3 position = glm::dvec3(positions[corner * 3], positions[corner * 3 + 1], positions[corner * 3 + 2]);
    lowest = glm::min(lowest, position);
    highest = glm::max(highest, position);
  }
  glm::dvec3 size = highest - lowest;
  biggest = std::max(size.x, std::max(size.y, size.z));
  return biggest > 0.0 && std::isfinite(biggest);
}

void ModelShape::weld()
{
  //Points in the same place become one, whatever the file says
  std::vector<int> pointOf(positions.size() / 3, -1);
  std::unordered_map<unsigned long long, int> seen;
  seen.reserve(pointOf.size());
  glm::dvec3 middle = (lowest + highest) / 2.0;

  for (size_t i = 0; i < corners.size(); i++)
  {
    int corner = corners[i];
    if (pointOf[corner] < 0)
    {
      glm::dvec3 position = glm::dvec3(positions[corner * 3], positions[corner * 3 + 1], positions[corner * 3 + 2]);
      glm::dvec3 cell = (position - lowest) / biggest * 262144.0 + 0.5;
      unsigned long long key = ((unsigned long long)cell.x << 40) | ((unsigned long long)cell.y << 20) | (unsigned long long)cell.z;
      std::unordered_map<unsigned long long, int>::iterator found = seen.find(key);
      if (found == seen.end())
      {
        pointOf[corner] = points.size();
        seen[key] = points.size();
        points.push_back((position - middle) / biggest * 2.0);
        radius = std::max(radius, (float)glm::length(glm::dvec2(points.back())));
      }
      else
      {
        pointOf[corner] = found->second;
      }
    }
    corners[i] = pointOf[corner];
  }

  groups.resize(points.size());
  for (size_t i = 0; i < groups.size(); i++)
  {
    groups[i] = i;
  }
}

int ModelShape::findGroup(int _point)
{
  while (groups[_point] != _point)
  {
    groups[_point] = groups[groups[_point]];
    _point = groups[_point];
  }
  return _point;
}

void ModelShape::findFaces()
{
  faceNormals.assign(starts.size() - 1, glm::dvec3(0.0));
  areas.assign(starts.size() - 1, 0.0);
  angles.assign(corners.size(), 0.0);
  std::vector<glm::dvec2> flat;
  std::vector<int> cut;

  for (size_t face = 0; face + 1 < starts.size(); face++)
  {
    int first = starts[face];
    int count = starts[face + 1] - first;
    glm::dvec3 origin = points[corners[first]];
    glm::dvec3 normal = glm::dvec3(0.0);
    for (int i = 0; i < count; i++)
    {
      groups[findGroup(corners[first + i])] = findGroup(corners[first]);
      normal += glm::cross(points[corners[first + i]] - origin, points[corners[first + (i + 1) % count]] - origin);
    }
    double length = glm::length(normal);
    if (length < 1e-14)
    {
      continue;
    }
    normal /= length;
    areas[face] = length / 2.0;
    faceNormals[face] = normal;

    if (count == 3)
    {
      triangles.push_back(first);
      triangles.push_back(first + 1);
      triangles.push_back(first + 2);
    }
    else
    {
      //Flatten it along the longest side of the normal
      flat.clear();
      cut.clear();
      glm::dvec3 steep = glm::abs(normal);
      for (int i = 0; i < count; i++)
      {
        glm::dvec3 point = points[corners[first + i]];
        if (steep.z >= steep.x && steep.z >= steep.y)
        {
          flat.push_back(glm::dvec2(point.x * glm::sign(normal.z), point.y));
        }
        else if (steep.x >= steep.y)
        {
          flat.push_back(glm::dvec2(point.y * glm::sign(normal.x), point.z));
        }
        else
        {
          flat.push_back(glm::dvec2(point.z * glm::sign(normal.y), point.x));
        }
      }
      triangulate(flat, cut);
      for (int corner : cut)
      {
        triangles.push_back(first + corner);
      }
    }

    for (int i = 0; i < count; i++)
    {
      glm::dvec3 point = points[corners[first + i]];
      glm::dvec3 before = points[corners[first + (i + count - 1) % count]] - point;
      glm::dvec3 after = points[corners[first + (i + 1) % count]] - point;
      double lengths = glm::length(before) * glm::length(after);
      if (lengths > 0.0)
      {
        angles[first + i] = std::acos(glm::clamp(glm::dot(before, after) / lengths, -1.0, 1.0));
      }
    }
  }
  triangleCount = triangles.size() / 3;
}

double ModelShape::turnOf(const glm::dvec2 &_a, const glm::dvec2 &_b, const glm::dvec2 &_c)
{
  return (_b.x - _a.x) * (_c.y - _a.y) - (_b.y - _a.y) * (_c.x - _a.x);
}

void ModelShape::triangulate(const std::vector<glm::dvec2> &_points, std::vector<int> &_triangles)
{
  int count = _points.size();
  std::vector<int> left(count);
  bool isDented = false;
  for (int i = 0; i < count; i++)
  {
    left[i] = i;
    if (turnOf(_points[i], _points[(i + 1) % count], _points[(i + 2) % count]) < 0.0)
    {
      isDented = true;
    }
  }

  //Cut off one ear after the other, a corner without any other point in it
  if (isDented == true && count < 3000)
  {
    int at = 0;
    int tries = 0;
    while (left.size() > 3 && tries < (int)left.size())
    {
      int size = left.size();
      at = at % size;
      int before = left[(at + size - 1) % size];
      int corner = left[at];
      int after = left[(at + 1) % size];
      const glm::dvec2 &a = _points[before];
      const glm::dvec2 &b = _points[corner];
      const glm::dvec2 &c = _points[after];
      bool isEar = turnOf(a, b, c) > 0.0;
      for (int i = 0; i < size && isEar == true; i++)
      {
        const glm::dvec2 &other = _points[left[i]];
        if (other != a && other != b && other != c && turnOf(a, b, other) >= 0.0 && turnOf(b, c, other) >= 0.0 && turnOf(c, a, other) >= 0.0)
        {
          isEar = false;
        }
      }
      if (isEar == true)
      {
        _triangles.push_back(before);
        _triangles.push_back(corner);
        _triangles.push_back(after);
        left.erase(left.begin() + at);
        tries = 0;
      }
      else
      {
        at++;
        tries++;
      }
    }
  }
  for (size_t i = 1; i + 1 < left.size(); i++)
  {
    _triangles.push_back(left[0]);
    _triangles.push_back(left[i]);
    _triangles.push_back(left[i + 1]);
  }
}

void ModelShape::findEdges()
{
  std::unordered_map<unsigned long long, int> seen;
  seen.reserve(corners.size());
  edgeFaces.reserve(corners.size() / 2);

  for (size_t face = 0; face + 1 < starts.size(); face++)
  {
    int first = starts[face];
    int count = starts[face + 1] - first;
    for (int i = 0; i < count; i++)
    {
      int from = corners[first + i];
      int to = corners[first + (i + 1) % count];
      if (from == to)
      {
        continue;
      }
      unsigned long long key = ((unsigned long long)std::min(from, to) << 32) | (unsigned long long)std::max(from, to);
      std::pair<std::unordered_map<unsigned long long, int>::iterator, bool> found = seen.insert(std::make_pair(key, (int)edgeFaces.size()));
      if (found.second == true)
      {
        EdgeFaces edge;
        edge.start = std::min(from, to);
        edge.end = std::max(from, to);
        edge.face = face;
        edge.otherFace = -1;
        edge.count = 0;
        edge.turn = 0;
        edgeFaces.push_back(edge);
      }

      EdgeFaces &edge = edgeFaces[found.first->second];
      edge.count++;
      if (edge.count > 1 && edge.otherFace < 0)
      {
        edge.otherFace = face;
      }
      if (from < to)
      {
        edge.turn++;
      }
      else
      {
        edge.turn--;
      }
    }
  }
}

void ModelShape::findBodies()
{
  isOpen.assign(points.size(), false);
  for (const EdgeFaces &edge : edgeFaces)
  {
    if (edge.count % 2 == 1 || edge.turn != 0)
    {
      isOpen[findGroup(edge.start)] = true;
    }
  }

  std::vector<double> volumes(points.size(), 0.0);
  for (size_t i = 0; i < triangles.size(); i += 3)
  {
    volumes[findGroup(corners[triangles[i]])] += glm::dot(points[corners[triangles[i]]], glm::cross(points[corners[triangles[i + 1]]], points[corners[triangles[i + 2]]]));
  }

  //A body without gaps only shows its outside. If all of them are inside out, the file was mirrored
  int outside = 0;
  int inside = 0;
  glm::dvec3 size = (highest - lowest) / biggest;
  double space = 48.0 * size.x * size.y * size.z;
  for (size_t i = 0; i < points.size(); i++)
  {
    if (groups[i] != (int)i)
    {
      continue;
    }
    if (isOpen[i] != true && volumes[i] > 1e-12)
    {
      outside++;
    }
    if (isOpen[i] != true && volumes[i] < -1e-12)
    {
      inside++;
    }

    //A room faces inwards and fills most of the space: look into it instead of at its walls
    if (isOpen[i] == true && space > 0.0 && volumes[i] < -space / 2.0)
    {
      isOpen[i] = false;
    }
  }

  isInsideOut = inside > 0 && outside == 0;
  if (isInsideOut == true)
  {
    for (glm::dvec3 &normal : faceNormals)
    {
      normal = -normal;
    }
  }
}

void ModelShape::findNormals()
{
  //Which corners meet in every point
  std::vector<int> firsts(points.size() + 1, 0);
  std::vector<int> meeting(corners.size());
  std::vector<int> faceOf(corners.size());
  for (int corner : corners)
  {
    firsts[corner + 1]++;
  }
  for (size_t i = 0; i < points.size(); i++)
  {
    firsts[i + 1] += firsts[i];
  }
  std::vector<int> filled = firsts;
  for (size_t face = 0; face + 1 < starts.size(); face++)
  {
    for (int i = starts[face]; i < starts[face + 1]; i++)
    {
      faceOf[i] = face;
      meeting[filled[corners[i]]] = i;
      filled[corners[i]]++;
    }
  }

  //The average of the faces around a corner that don't lean away too far. Corners that look the same share a vertex
  vertexOfCorner.assign(corners.size(), 0);
  vertices.reserve(points.size() * 2);
  for (size_t point = 0; point < points.size(); point++)
  {
    size_t firstVertex = vertices.size();
    bool isCrowded = firsts[point + 1] - firsts[point] >= 1500;
    for (int i = firsts[point]; i < firsts[point + 1]; i++)
    {
      glm::dvec3 faceNormal = faceNormals[faceOf[meeting[i]]];
      glm::dvec3 sum = glm::dvec3(0.0);
      for (int j = firsts[point]; j < firsts[point + 1] && isCrowded != true; j++)
      {
        int other = faceOf[meeting[j]];
        if (glm::dot(faceNormals[other], faceNormal) > CREASE)
        {
          sum += faceNormals[other] * areas[other] * angles[meeting[j]];
        }
      }
      if (glm::length(sum) > 0.0)
      {
        faceNormal = glm::normalize(sum);
      }

      glm::vec3 normal = glm::vec3(faceNormal);
      size_t vertex = firstVertex;
      while (vertex < vertices.size() && glm::dot(vertices[vertex].Normal, normal) < 0.999999f)
      {
        vertex++;
      }
      if (vertex == vertices.size())
      {
        olivera::Vertex added;
        added.Position = glm::vec3(points[point]);
        added.Normal = normal;
        added.TexCoords = glm::vec2(0.0f);
        added.Tangent = glm::vec3(0.0f);
        added.Bitangent = glm::vec3(0.0f);
        vertices.push_back(added);
      }
      vertexOfCorner[meeting[i]] = vertex;
    }
  }
}

void ModelShape::buildSurface()
{
  std::vector<unsigned int> closed;
  std::vector<unsigned int> open;
  for (size_t i = 0; i < triangles.size(); i += 3)
  {
    unsigned int first = vertexOfCorner[triangles[i]];
    unsigned int second = vertexOfCorner[triangles[i + 1]];
    unsigned int third = vertexOfCorner[triangles[i + 2]];
    if (isInsideOut == true)
    {
      std::swap(first, third);
    }
    std::vector<unsigned int>* indices = &closed;
    if (isOpen[findGroup(corners[triangles[i]])] == true)
    {
      indices = &open;
    }
    indices->push_back(first);
    indices->push_back(second);
    indices->push_back(third);
  }

  if (!closed.empty())
  {
    closedMesh = std::make_shared<olivera::Mesh>(vertices, closed, std::vector<olivera::Textures>());
  }
  if (!open.empty())
  {
    openMesh = std::make_shared<olivera::Mesh>(vertices, open, std::vector<olivera::Textures>());
  }
}

void ModelShape::buildEdges()
{
  std::vector<Edge> edges;
  edges.reserve(edgeFaces.size());
  for (const EdgeFaces &between : edgeFaces)
  {
    int face = between.face;
    int otherFace = between.otherFace;
    if (otherFace < 0)
    {
      otherFace = face;
    }

    //A face without an area has no side to look at
    if (areas[face] == 0.0)
    {
      face = otherFace;
    }
    if (areas[otherFace] == 0.0)
    {
      otherFace = face;
    }

    glm::dvec3 normal = faceNormals[face];
    glm::dvec3 otherNormal = faceNormals[otherFace];
    if (between.count == 2 && between.turn != 0)
    {
      otherNormal = -otherNormal;
    }

    //1 is a sharp edge, 2 the rim of a sheet, and 4 is seen from both sides
    int kind = 0;
    if (between.count == 1)
    {
      kind = 3;
    }
    else if (between.count > 2 || (face != otherFace && glm::dot(normal, otherNormal) < CREASE))
    {
      kind = 1;
    }
    if (isOpen[findGroup(between.start)] == true)
    {
      kind += 4;
    }

    Edge edge;
    edge.start = glm::vec3(points[between.start]);
    edge.end = glm::vec3(points[between.end]);
    edge.normal = glm::vec4(glm::vec3(normal), (float)kind);
    edge.otherNormal = glm::vec3(otherNormal);
    edges.push_back(edge);
  }
  edgeCount = edges.size();

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, edges.size() * sizeof(Edge), edges.data(), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Edge), (void*)offsetof(Edge, start));
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Edge), (void*)offsetof(Edge, end));
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(Edge), (void*)offsetof(Edge, normal));
  glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Edge), (void*)offsetof(Edge, otherNormal));

  //Every edge is drawn as four corners of a thin strip, that share what is known about it
  for (int i = 0; i < 4; i++)
  {
    glEnableVertexAttribArray(i);
    glVertexAttribDivisor(i, 1);
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void ModelShape::drawSurface()
{
  if (closedMesh != nullptr)
  {
    glEnable(GL_CULL_FACE);
    closedMesh->draw();
  }
  if (openMesh != nullptr)
  {
    glDisable(GL_CULL_FACE);
    openMesh->draw();
    glEnable(GL_CULL_FACE);
  }
}

void ModelShape::drawEdges()
{
  if (edgeCount == 0)
  {
    return;
  }
  glDisable(GL_CULL_FACE);
  glBindVertexArray(VAO);
  glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, edgeCount);
  glBindVertexArray(0);
  glEnable(GL_CULL_FACE);
}

int ModelShape::getTriangles()
{
  return triangleCount;
}

glm::vec3 ModelShape::getSize()
{
  return glm::vec3(highest - lowest);
}

std::string ModelShape::getUnit()
{
  return unit;
}

float ModelShape::getRadius()
{
  return radius;
}

float ModelShape::getHalfHeight()
{
  return (highest.z - lowest.z) / biggest;
}

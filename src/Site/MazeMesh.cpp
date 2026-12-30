#include "MazeMesh.h"

MazeMesh::MazeMesh(std::vector<int> _vertexAttributes, std::vector<int> _copyAttributes)
{
  vertexCount = 0;
  copyCount = 0;
  copyStride = 0;

  glGenVertexArrays(1, &VAO);
  glBindVertexArray(VAO);

  glGenBuffers(1, &vertexVBO);
  glBindBuffer(GL_ARRAY_BUFFER, vertexVBO);
  vertexStride = setAttributes(_vertexAttributes, 0, 0);

  if (!_copyAttributes.empty())
  {
    glGenBuffers(1, &copyVBO);
    glBindBuffer(GL_ARRAY_BUFFER, copyVBO);
    copyStride = setAttributes(_copyAttributes, _vertexAttributes.size(), 1);
  }
  glBindVertexArray(0);
}

int MazeMesh::setAttributes(std::vector<int> _attributes, int _first, int _divisor)
{
  int stride = 0;
  for (int count : _attributes)
  {
    stride += count;
  }

  int skipped = 0;
  for (int i = 0; i < _attributes.size(); i++)
  {
    glVertexAttribPointer(_first + i, _attributes.at(i), GL_FLOAT, GL_FALSE, stride * sizeof(float), (void*)(skipped * sizeof(float)));
    glEnableVertexAttribArray(_first + i);
    glVertexAttribDivisor(_first + i, _divisor);
    skipped += _attributes.at(i);
  }
  return stride;
}

void MazeMesh::setVertices(const std::vector<float> &_vertices)
{
  vertexCount = _vertices.size() / vertexStride;
  glBindBuffer(GL_ARRAY_BUFFER, vertexVBO);
  glBufferData(GL_ARRAY_BUFFER, _vertices.size() * sizeof(float), _vertices.data(), GL_DYNAMIC_DRAW);
}

void MazeMesh::setCopies(const std::vector<float> &_copies)
{
  copyCount = _copies.size() / copyStride;
  glBindBuffer(GL_ARRAY_BUFFER, copyVBO);
  glBufferData(GL_ARRAY_BUFFER, _copies.size() * sizeof(float), _copies.data(), GL_DYNAMIC_DRAW);
}

void MazeMesh::draw()
{
  if (vertexCount == 0 || (copyStride > 0 && copyCount == 0))
  {
    return;
  }

  glBindVertexArray(VAO);
  if (copyStride > 0)
  {
    glDrawArraysInstanced(GL_TRIANGLES, 0, vertexCount, copyCount);
  }
  else
  {
    glDrawArrays(GL_TRIANGLES, 0, vertexCount);
  }
  glBindVertexArray(0);
}

void MazeMesh::addFace(std::vector<float> &_vertices, glm::vec3 _corner, glm::vec3 _across, glm::vec3 _up, float _material)
{
  const glm::vec2 corners[6] = { glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 0.0f), glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f) };
  glm::vec3 normal = glm::normalize(glm::cross(_across, _up));

  for (glm::vec2 corner : corners)
  {
    glm::vec3 position = _corner + _across * corner.x + _up * corner.y;
    std::vector<float> vertex = { position.x, position.y, position.z, normal.x, normal.y, normal.z, corner.x, corner.y, glm::length(_across), glm::length(_up), _material };
    _vertices.insert(_vertices.end(), vertex.begin(), vertex.end());
  }
}

void MazeMesh::addBox(std::vector<float> &_vertices, glm::vec3 _minimum, glm::vec3 _maximum, float _topMaterial, float _sideMaterial)
{
  glm::vec3 size = _maximum - _minimum;
  glm::vec3 x = glm::vec3(size.x, 0.0f, 0.0f);
  glm::vec3 y = glm::vec3(0.0f, size.y, 0.0f);
  glm::vec3 z = glm::vec3(0.0f, 0.0f, size.z);

  addFace(_vertices, _minimum + y + z, x, -z, _topMaterial);
  addFace(_vertices, _minimum + z, x, y, _sideMaterial);
  addFace(_vertices, _minimum + x, -x, y, _sideMaterial);
  addFace(_vertices, _minimum, z, y, _sideMaterial);
  addFace(_vertices, _minimum + x + z, -z, y, _sideMaterial);
}

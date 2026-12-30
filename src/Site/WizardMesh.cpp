#include "WizardMesh.h"

#include <cstddef>

WizardMesh::WizardMesh(const std::vector<olivera::Vertex>& _vertices, const std::vector<unsigned int>& _indices)
{
  count = _indices.size();
  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glGenBuffers(1, &EBO);

  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, _vertices.size() * sizeof(olivera::Vertex), &_vertices.at(0), GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, _indices.size() * sizeof(unsigned int), &_indices.at(0), GL_STATIC_DRAW);

  //The same order as the engine's Mesh
  const int sizes[5] = { 3, 3, 2, 3, 3 };
  const size_t offsets[5] = { offsetof(olivera::Vertex, Position), offsetof(olivera::Vertex, Normal), offsetof(olivera::Vertex, TexCoords), offsetof(olivera::Vertex, Tangent), offsetof(olivera::Vertex, Bitangent) };
  for (int i = 0; i < 5; i++)
  {
    glEnableVertexAttribArray(i);
    glVertexAttribPointer(i, sizes[i], GL_FLOAT, GL_FALSE, sizeof(olivera::Vertex), (void*)offsets[i]);
  }
  glBindVertexArray(0);
}

WizardMesh::~WizardMesh()
{
  glDeleteVertexArrays(1, &VAO);
  glDeleteBuffers(1, &VBO);
  glDeleteBuffers(1, &EBO);
}

void WizardMesh::draw()
{
  glBindVertexArray(VAO);
  glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, 0);
  glBindVertexArray(0);
}

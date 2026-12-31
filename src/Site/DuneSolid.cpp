#include "DuneSolid.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>

DuneSolid::DuneSolid(DuneGeometry _geometry)
{
  //Lenses go last, because one has to see through them
  std::vector<unsigned int> sorted;
  std::vector<unsigned int> lenses;
  glm::vec3 low = glm::vec3(1e9f);
  glm::vec3 high = glm::vec3(-1e9f);
  for (size_t i = 0; i + 2 < _geometry.indices.size(); i += 3)
  {
    if (_geometry.vertices[_geometry.indices[i]].material == LENS || _geometry.vertices[_geometry.indices[i]].material == PAD)
    {
      lenses.insert(lenses.end(), _geometry.indices.begin() + i, _geometry.indices.begin() + i + 3);
    }
    else
    {
      sorted.insert(sorted.end(), _geometry.indices.begin() + i, _geometry.indices.begin() + i + 3);
    }
  }
  for (const DuneGeometry::Vertex &vertex : _geometry.vertices)
  {
    low = glm::min(low, vertex.position);
    high = glm::max(high, vertex.position);
  }
  solidCount = sorted.size();
  lensCount = lenses.size();
  sorted.insert(sorted.end(), lenses.begin(), lenses.end());
  vertexCount = _geometry.vertices.size();
  middle = (low + high) * 0.5f;
  reach = glm::length(high - low) * 0.5f;
  current = 0;
  baked = 0;

  std::vector<float> open(vertexCount, 0.0f);
  glGenVertexArrays(2, VAO);
  glGenBuffers(1, &VBO);
  glGenBuffers(1, &EBO);
  glGenBuffers(2, occlusionVBO);
  for (int i = 0; i < 2; i++)
  {
    glBindVertexArray(VAO[i]);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    if (i == 0)
    {
      glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(DuneGeometry::Vertex), &_geometry.vertices.at(0), GL_STATIC_DRAW);
    }
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(DuneGeometry::Vertex), (void*)offsetof(DuneGeometry::Vertex, position));
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(DuneGeometry::Vertex), (void*)offsetof(DuneGeometry::Vertex, normal));
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(DuneGeometry::Vertex), (void*)offsetof(DuneGeometry::Vertex, texCoords));
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(DuneGeometry::Vertex), (void*)offsetof(DuneGeometry::Vertex, material));
    glVertexAttribPointer(5, 1, GL_FLOAT, GL_FALSE, sizeof(DuneGeometry::Vertex), (void*)offsetof(DuneGeometry::Vertex, shade));
    glBindBuffer(GL_ARRAY_BUFFER, occlusionVBO[i]);
    glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(float), &open.at(0), GL_DYNAMIC_COPY);
    glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, sizeof(float), (void*)0);
    for (int j = 0; j < 6; j++)
    {
      glEnableVertexAttribArray(j);
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    if (i == 0)
    {
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, sorted.size() * sizeof(unsigned int), &sorted.at(0), GL_STATIC_DRAW);
    }
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DuneSolid::draw()
{
  glBindVertexArray(VAO[current]);
  glDrawElements(GL_TRIANGLES, solidCount, GL_UNSIGNED_INT, 0);
  glBindVertexArray(0);
}

void DuneSolid::drawLenses()
{
  if (lensCount == 0)
  {
    return;
  }
  glBindVertexArray(VAO[current]);
  glDrawElements(GL_TRIANGLES, lensCount, GL_UNSIGNED_INT, (void*)(solidCount * sizeof(unsigned int)));
  glBindVertexArray(0);
}

bool DuneSolid::bakeOcclusion(std::shared_ptr<olivera::ShaderProgram> _depthShader, std::shared_ptr<olivera::ShaderProgram> _bakeShader, int _count)
{
  const int RESOLUTION = 1024;
  const int DIRECTIONS = 72;

  GLuint FBO;
  GLuint depthTexture;
  glGenTextures(1, &depthTexture);
  glBindTexture(GL_TEXTURE_2D, depthTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, RESOLUTION, RESOLUTION, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &FBO);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
  GLenum drawBuffer = GL_NONE;
  glDrawBuffers(1, &drawBuffer);
  glReadBuffer(GL_NONE);
  glViewport(0, 0, RESOLUTION, RESOLUTION);
  glEnable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);

  //Look at the model from all around, and count for every corner how often it can be seen
  int last = std::min(baked + _count, DIRECTIONS);
  for (int i = baked; i < last; i++)
  {
    float height = 1.0f - (i + 0.5f) * 2.0f / DIRECTIONS;
    float around = i * 2.3999632f;
    float side = std::sqrt(1.0f - height * height);
    glm::vec3 direction = glm::vec3(std::cos(around) * side, height, std::sin(around) * side);
    glm::vec3 above = glm::vec3(0.0f, 1.0f, 0.0f);
    if (std::abs(height) > 0.95f)
    {
      above = glm::vec3(1.0f, 0.0f, 0.0f);
    }
    glm::mat4 look = glm::ortho(-reach, reach, -reach, reach, 0.0f, reach * 2.0f) * glm::lookAt(middle + direction * reach, middle, above);

    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    glClear(GL_DEPTH_BUFFER_BIT);
    _depthShader->useShader();
    _depthShader->setMat4("model", glm::mat4(1.0f));
    _depthShader->setMat4("lightView", look);
    _depthShader->setBool("isRound", false);
    draw();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    _bakeShader->useShader();
    _bakeShader->setMat4("lightView", look);
    _bakeShader->setVec3("direction", direction);
    _bakeShader->setFloat("share", 4.0f / DIRECTIONS);
    _bakeShader->setFloat("bias", 0.0045f);
    _bakeShader->setInt("depthMap", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, depthTexture);
    glEnable(GL_RASTERIZER_DISCARD);
    glBindVertexArray(VAO[current]);
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, occlusionVBO[1 - current]);
    glBeginTransformFeedback(GL_POINTS);
    glDrawArrays(GL_POINTS, 0, vertexCount);
    glEndTransformFeedback();
    glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
    glBindVertexArray(0);
    glDisable(GL_RASTERIZER_DISCARD);
    current = 1 - current;
  }

  glUseProgram(0);
  glEnable(GL_CULL_FACE);
  glDeleteFramebuffers(1, &FBO);
  glDeleteTextures(1, &depthTexture);
  baked = last;
  return baked == DIRECTIONS;
}

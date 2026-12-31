#include "DuneThreads.h"
#include "DuneCamera.h"

#include <algorithm>
#include <cmath>

void DuneThreads::onInitialise(std::shared_ptr<DuneCamera> _camera)
{
  camera = _camera;
  shader = getCore()->getResources()->load<olivera::ShaderProgram>("duneThreadShader");
  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
  glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(5 * sizeof(float)));
  glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(8 * sizeof(float)));
  for (int i = 0; i < 4; i++)
  {
    glEnableVertexAttribArray(i);
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DuneThreads::addCorner(glm::vec3 _position, glm::vec2 _place, glm::vec3 _color, float _kind)
{
  corners.insert(corners.end(), { _position.x, _position.y, _position.z, _place.x, _place.y, _color.x, _color.y, _color.z, _kind });
}

void DuneThreads::addLine(const std::vector<glm::vec3> &_points, const std::vector<float> &_widths, const std::vector<glm::vec3> &_colors)
{
  glm::vec3 eye = camera.lock()->getPosition();
  std::vector<glm::vec3> sides;
  for (int i = 0; i < _points.size(); i++)
  {
    glm::vec3 along = _points.at(std::min(i + 1, (int)_points.size() - 1)) - _points.at(std::max(i - 1, 0));
    glm::vec3 side = glm::cross(along, _points.at(i) - eye);
    float length = glm::length(side);
    if (length < 0.0000001f)
    {
      side = glm::vec3(0.0f, 1.0f, 0.0f);
      length = 1.0f;
    }
    sides.push_back(side / length * _widths.at(i));
  }
  for (int i = 0; i + 1 < _points.size(); i++)
  {
    addCorner(_points.at(i) - sides.at(i), glm::vec2(-1.0f, 0.0f), _colors.at(i), -1.0f);
    addCorner(_points.at(i) + sides.at(i), glm::vec2(1.0f, 0.0f), _colors.at(i), -1.0f);
    addCorner(_points.at(i + 1) + sides.at(i + 1), glm::vec2(1.0f, 0.0f), _colors.at(i + 1), -1.0f);
    addCorner(_points.at(i) - sides.at(i), glm::vec2(-1.0f, 0.0f), _colors.at(i), -1.0f);
    addCorner(_points.at(i + 1) + sides.at(i + 1), glm::vec2(1.0f, 0.0f), _colors.at(i + 1), -1.0f);
    addCorner(_points.at(i + 1) - sides.at(i + 1), glm::vec2(-1.0f, 0.0f), _colors.at(i + 1), -1.0f);
  }
}

void DuneThreads::addSign(glm::vec3 _position, float _size, float _angle, glm::vec3 _color, int _sign)
{
  glm::mat4 view = camera.lock()->getCurrentContext()->getView();
  glm::vec3 right = glm::vec3(view[0][0], view[1][0], view[2][0]);
  glm::vec3 up = glm::vec3(view[0][1], view[1][1], view[2][1]);
  glm::vec3 x = (right * std::cos(_angle) + up * std::sin(_angle)) * _size;
  glm::vec3 y = (up * std::cos(_angle) - right * std::sin(_angle)) * _size;
  const float PLACES[12] = { -1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1 };
  for (int i = 0; i < 6; i++)
  {
    glm::vec2 place = glm::vec2(PLACES[i * 2], PLACES[i * 2 + 1]);
    addCorner(_position + x * place.x + y * place.y, place, _color, _sign);
  }
}

void DuneThreads::onDisplay()
{
  if (corners.empty())
  {
    return;
  }
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  shader.lock()->useShader();
  shader.lock()->setMat4("viewProjection", cameraContext->getProjection() * cameraContext->getView());

  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, corners.size() * sizeof(float), &corners.at(0), GL_STREAM_DRAW);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glDrawArrays(GL_TRIANGLES, 0, corners.size() / 9);
  glEnable(GL_CULL_FACE);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glUseProgram(0);
  corners.clear();
}

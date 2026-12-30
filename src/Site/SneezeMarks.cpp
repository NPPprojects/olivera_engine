#include "SneezeMarks.h"
#include "SneezeCamera.h"
#include "SneezeSound.h"

#include <algorithm>
#include <cmath>

void SneezeMarks::onInitialise(std::string _shader, std::shared_ptr<SneezeSound> _sound, std::shared_ptr<SneezeCamera> _camera)
{
  sound = _sound;
  camera = _camera;
  shader = getCore()->getResources()->load<olivera::ShaderProgram>(_shader);

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glBindVertexArray(0);
}

//A shape without dents, in ink for a tone of 1 and in paper for 0
void SneezeMarks::addShape(std::vector<glm::vec2> _corners, float _tone)
{
  for (int i = 1; i + 1 < _corners.size(); i++)
  {
    glm::vec2 triangle[3] = { _corners.at(0), _corners.at(i), _corners.at(i + 1) };
    for (glm::vec2 corner : triangle)
    {
      vertices.push_back(corner.x);
      vertices.push_back(corner.y);
      vertices.push_back(_tone);
    }
  }
}

void SneezeMarks::addLine(glm::vec2 _from, glm::vec2 _to, float _width, float _tone)
{
  //Whole pixels, so that a thin line is as dark as a wide one
  float pixelRatio = camera.lock()->getPixelRatio();
  float width = std::max(std::round(_width * pixelRatio), 1.0f);
  float offset = std::fmod(width, 2.0f) * 0.5f;
  if (std::abs(_from.x - _to.x) < 0.01f)
  {
    _from.x = (std::floor(_from.x * pixelRatio) + offset) / pixelRatio;
    _to.x = _from.x;
  }
  if (std::abs(_from.y - _to.y) < 0.01f)
  {
    _from.y = (std::floor(_from.y * pixelRatio) + offset) / pixelRatio;
    _to.y = _from.y;
  }

  glm::vec2 along = glm::normalize(_to - _from) * width * 0.5f / pixelRatio;
  glm::vec2 across = glm::vec2(-along.y, along.x);
  addShape({ _from + across, _to + across, _to - across, _from - across }, _tone);
}

//Stands around a moment, from the front to above the highest peak in the back
void SneezeMarks::addFrame(int _row, float _start, float _end, float _width, float _tone)
{
  float depth = camera.lock()->getDepth();
  float peak = camera.lock()->getPeak() * 1.12f;
  glm::vec2 below = glm::vec2(0.0f, -5.0f);
  glm::vec2 side = glm::vec2(3.0f, 0.0f);
  glm::vec2 corners[4] = {
    camera.lock()->project(_row, _start, 0.0f, 0.0f) + below - side,
    camera.lock()->project(_row, _start, peak, depth) - side,
    camera.lock()->project(_row, _end, peak, depth) + side,
    camera.lock()->project(_row, _end, 0.0f, 0.0f) + below + side
  };

  glm::vec2 corner = glm::vec2(_width * 0.5f, 0.0f);
  addLine(corners[0], corners[1], _width, _tone);
  addLine(corners[1] - corner, corners[2] + corner, _width, _tone);
  addLine(corners[2], corners[3], _width, _tone);
  addLine(corners[3] + corner, corners[0] - corner, _width, _tone);
}

//A circle for you and a diamond for the detector, empty when it was wrong
void SneezeMarks::addDot(glm::vec2 _center, int _lane, bool _isRight)
{
  float size = 6.0f;
  if (camera.lock()->getIsSmall() == true)
  {
    size = 5.0f;
  }
  int cornerCount = 40;
  if (_lane == SneezeSound::DETECTOR)
  {
    cornerCount = 4;
    size += 1.0f;
  }

  std::vector<glm::vec2> outside;
  std::vector<glm::vec2> inside;
  for (int i = 0; i < cornerCount; i++)
  {
    float angle = 6.2831853f * i / cornerCount;
    glm::vec2 direction = glm::vec2(std::cos(angle), std::sin(angle));
    outside.push_back(_center + direction * (size + 0.75f));
    inside.push_back(_center + direction * (size - 0.75f));
  }
  addShape(outside, 1.0f);
  if (!_isRight)
  {
    addShape(inside, 0.0f);
  }
}

void SneezeMarks::addRow(int _row)
{
  float start = _row * camera.lock()->getRowLength();
  float end = start + camera.lock()->getRowLength();
  float depth = camera.lock()->getDepth();
  int state = sound.lock()->getState();

  //The edge on the left
  glm::vec2 front = camera.lock()->project(_row, start, 0.0f, 0.0f);
  glm::vec2 back = camera.lock()->project(_row, start, 0.0f, depth);
  addLine(front + glm::vec2(-1.0f, -5.0f), back + glm::vec2(-1.0f, 5.0f), 1.5f, 1.0f);

  //Where the sound is now
  float time = sound.lock()->getTime();
  if (state == SneezeSound::PLAYING && time >= start && time <= end)
  {
    glm::vec2 bottom = camera.lock()->project(_row, time, 0.0f, 0.0f) + glm::vec2(0.0f, -7.0f);
    glm::vec2 top = camera.lock()->project(_row, time, camera.lock()->getPeak() * 0.9f, depth);
    addLine(bottom + glm::vec2(2.5f, 0.0f), top + glm::vec2(2.5f, 0.0f), 4.0f, 0.0f);
    addLine(bottom, top, 2.0f, 1.0f);
  }

  if (state == SneezeSound::WAITING)
  {
    return;
  }

  //The ground in front, as far as the sound has come
  addLine(front, camera.lock()->project(_row, glm::clamp(time, start, end), 0.0f, 0.0f) + glm::vec2(0.01f, 0.0f), 1.0f, 1.0f);

  glm::vec2 right = camera.lock()->project(_row, end, 0.0f, 0.0f);
  for (int i = 0; i < 3; i++)
  {
    if (state == SneezeSound::DONE || (state == SneezeSound::PLAYING && i == SneezeSound::YOU) || (state == SneezeSound::EXAMPLE && i == SneezeSound::SNEEZE))
    {
      glm::vec2 lane = glm::vec2(0.0f, -camera.lock()->getLane(i));
      addLine(front + lane, right + lane, 1.0f, 1.0f);
    }
  }

  for (SneezeSound::Mark mark : sound.lock()->getMarks())
  {
    if (mark.start < start || mark.start >= end)
    {
      continue;
    }

    glm::vec2 lane = glm::vec2(0.0f, -camera.lock()->getLane(mark.lane));
    if (mark.lane == SneezeSound::SNEEZE)
    {
      float last = std::min(mark.start + mark.length, end);
      addFrame(_row, mark.start, last, 5.0f, 0.0f);
      addFrame(_row, mark.start, last, 1.5f, 1.0f);
      glm::vec2 from = camera.lock()->project(_row, mark.start, 0.0f, 0.0f) + lane - glm::vec2(3.75f, 0.0f);
      glm::vec2 to = camera.lock()->project(_row, last, 0.0f, 0.0f) + lane + glm::vec2(3.75f, 0.0f);
      addLine(from, to, 11.0f, 1.0f);
    }
    else
    {
      addDot(camera.lock()->project(_row, mark.start + mark.length * 0.5f, 0.0f, 0.0f) + lane, mark.lane, mark.isRight);
    }
  }
}

void SneezeMarks::onDisplay()
{
  vertices.clear();
  for (int i = 0; i < camera.lock()->getRowCount(); i++)
  {
    addRow(i);
  }

  //These are on top of everything, in the order they were added
  glDisable(GL_CULL_FACE);
  glDisable(GL_DEPTH_TEST);

  shader.lock()->useShader();
  shader.lock()->setMat4("projection", camera.lock()->getProjection());
  shader.lock()->setVec3("paper", sound.lock()->getPaper());
  shader.lock()->setVec3("ink", sound.lock()->getInk());
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_DYNAMIC_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, vertices.size() / 3);
  glBindVertexArray(0);
  glUseProgram(0);

  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
}

#include "SkyLand.h"
#include "SkyNoise.h"
#include "SkyView.h"

#include <GL/glew.h>

#include <algorithm>
#include <cmath>

void SkyLand::onInitialise(std::shared_ptr<SkyView> _view, std::string _landShader, std::string _lineShader)
{
  core = getCore();
  view = _view;
  landShader = core.lock()->getResources()->load<olivera::ShaderProgram>(_landShader);
  lineShader = core.lock()->getResources()->load<olivera::ShaderProgram>(_lineShader);
  seed = 5;

  core.lock()->prepare([this]()
  {
    createHills();
    createTrees();
    createVillage();
    createFence();
    createBuffers();
    return true;
  });
}

float SkyLand::getFarRidge(float _azimuth)
{
  return glm::radians(4.6f + 1.9f * std::sin(3.0f * _azimuth + 0.6f) + 1.5f * std::sin(7.0f * _azimuth + 2.0f) + 0.75f * std::sin(17.0f * _azimuth + 1.0f) + 0.4f * std::abs(std::sin(31.0f * _azimuth)) + 0.3f * std::sin(53.0f * _azimuth + 2.0f));
}

float SkyLand::getNearRidge(float _azimuth)
{
  return glm::radians(0.4f + 1.1f * std::sin(2.0f * _azimuth + 4.0f) + 0.7f * std::sin(5.0f * _azimuth + 1.0f) + 0.16f * std::sin(23.0f * _azimuth));
}

glm::vec3 SkyLand::getGround(float _azimuth, float _distance)
{
  //Flat under your feet, and it reaches the ridge at the right height
  float rise = NEAR_RIDGE * std::tan(getNearRidge(_azimuth)) + EYE;
  float height = -EYE + rise * std::pow(_distance / NEAR_RIDGE, 1.5f);
  return glm::vec3(std::sin(_azimuth) * _distance, height, -std::cos(_azimuth) * _distance);
}

void SkyLand::addTriangle(glm::vec3 _first, glm::vec3 _second, glm::vec3 _third, int _surface, float _value)
{
  const glm::vec3 CORNERS[3] = { _first, _second, _third };
  for (int i = 0; i < 3; i++)
  {
    landData.push_back(CORNERS[i].x);
    landData.push_back(CORNERS[i].y);
    landData.push_back(CORNERS[i].z);
    landData.push_back(_surface);
    landData.push_back(_value);
  }
}

void SkyLand::addQuad(glm::vec3 _first, glm::vec3 _second, glm::vec3 _third, glm::vec3 _fourth, int _surface, float _value)
{
  addTriangle(_first, _second, _third, _surface, _value);
  addTriangle(_first, _third, _fourth, _surface, _value);
}

void SkyLand::addLine(glm::vec3 _from, glm::vec3 _to, float _width, float _side)
{
  //A flat strip that the shader turns towards the screen
  const float CORNERS[12] = { 0, -1, 1, -1, 1, 1, 0, -1, 1, 1, 0, 1 };
  for (int i = 0; i < 6; i++)
  {
    lineData.push_back(_from.x);
    lineData.push_back(_from.y);
    lineData.push_back(_from.z);
    lineData.push_back(_to.x);
    lineData.push_back(_to.y);
    lineData.push_back(_to.z);
    lineData.push_back(CORNERS[i * 2]);
    lineData.push_back(CORNERS[i * 2 + 1]);
    lineData.push_back(_width);
    lineData.push_back(_side);
  }
}

void SkyLand::createHills()
{
  for (int i = 0; i < 720; i++)
  {
    float left = glm::radians(i * 0.5f);
    float right = glm::radians(i * 0.5f + 0.5f);

    //The far hills, a wall as seen from here
    glm::vec3 topLeft = SkyView::toWorld(SkyView::getDirection(left, getFarRidge(left))) * FAR_RIDGE;
    glm::vec3 topRight = SkyView::toWorld(SkyView::getDirection(right, getFarRidge(right))) * FAR_RIDGE;
    glm::vec3 footLeft = SkyView::toWorld(SkyView::getDirection(left, glm::radians(-4.0f))) * FAR_RIDGE;
    glm::vec3 footRight = SkyView::toWorld(SkyView::getDirection(right, glm::radians(-4.0f))) * FAR_RIDGE;
    addQuad(footLeft, footRight, topRight, topLeft, HILL, 0.0f);
    addLine(topLeft, topRight, 1.5f, 0.0f);

    //The ground from your feet to the near ridge
    const float DISTANCES[9] = { 1.0f, 2.0f, 4.0f, 7.0f, 12.0f, 20.0f, 32.0f, 45.0f, 60.0f };
    for (int j = 0; j < 8; j++)
    {
      addQuad(getGround(left, DISTANCES[j]), getGround(right, DISTANCES[j]), getGround(right, DISTANCES[j + 1]), getGround(left, DISTANCES[j + 1]), FIELD, 0.0f);
    }
    //In front of the ground, which is seen from so low that it would cover half the line
    addLine(getGround(left, NEAR_RIDGE) * 0.79f, getGround(right, NEAR_RIDGE) * 0.79f, 1.5f, 0.0f);
  }
  addQuad(glm::vec3(-1.0f, -EYE, -1.0f), glm::vec3(1.0f, -EYE, -1.0f), glm::vec3(1.0f, -EYE, 1.0f), glm::vec3(-1.0f, -EYE, 1.0f), PLAIN, 0.0f);
}

void SkyLand::createTree(float _azimuth, float _foot, float _height, float _distance, int _tiers)
{
  //A fir is so round that it can be flat, as nobody walks around it
  glm::vec3 foot = SkyView::toWorld(SkyView::getDirection(_azimuth, _foot)) * _distance;
  glm::vec3 across = glm::vec3(std::cos(_azimuth), 0.0f, std::sin(_azimuth)) * _distance * _height;
  glm::vec3 up = glm::vec3(0.0f, _distance * _height, 0.0f);

  std::vector<glm::vec2> side;
  side.push_back(glm::vec2(0.0f, 1.06f));
  for (int i = 0; i < _tiers; i++)
  {
    float y = 1.0f - (float)i / _tiers;
    float width = 0.23f * (0.25f + (float)i / _tiers);
    side.push_back(glm::vec2(width * 0.42f, y - 0.1f / _tiers));
    side.push_back(glm::vec2(width, y - (1.0f + 0.15f * SkyNoise::takeRandom(seed)) / _tiers));
  }
  side.push_back(glm::vec2(0.02f, 0.02f));
  side.push_back(glm::vec2(0.02f, -0.1f));

  float width = 1.2f;
  for (int i = 0; i < side.size() - 1; i++)
  {
    glm::vec3 topRight = foot + across * side.at(i).x + up * side.at(i).y;
    glm::vec3 topLeft = foot - across * side.at(i).x + up * side.at(i).y;
    glm::vec3 lowRight = foot + across * side.at(i + 1).x + up * side.at(i + 1).y;
    glm::vec3 lowLeft = foot - across * side.at(i + 1).x + up * side.at(i + 1).y;
    addQuad(topLeft, lowLeft, lowRight, topRight, PLAIN, 0.0f);
    addLine(topRight, lowRight, width, 0.0f);
    addLine(topLeft, lowLeft, width, 0.0f);
  }
  addLine(foot - across * 0.02f - up * 0.1f, foot + across * 0.02f - up * 0.1f, width, 0.0f);

  //Needles on the side where the light comes from, more of them on a tree that is close
  int needles = 1 + (_tiers - 5) / 2;
  for (int i = 1; i < _tiers; i++)
  {
    float y = 1.0f - (float)i / _tiers;
    float reach = 0.23f * (0.25f + (float)i / _tiers);
    for (int j = 0; j < needles; j++)
    {
      float start = 0.15f;
      float end = 0.72f;
      float drop = 0.0f;
      if (needles > 1)
      {
        start = 0.25f + 0.55f * j / needles;
        end = start + 0.16f + 0.1f * SkyNoise::takeRandom(seed);
        drop = -0.35f * j / needles / _tiers;
      }
      for (int k = -1; k < 2; k += 2)
      {
        glm::vec3 from = foot + across * (reach * start * k) + up * (y + 0.1f / _tiers + drop);
        glm::vec3 to = foot + across * (reach * end * k) + up * (y - 0.7f / _tiers + drop * 0.4f);
        addLine(from, to, 1.0f, k);
      }
    }
  }
}

void SkyLand::createTrees()
{
  //Firs along the near ridge, in groups
  for (int i = 0; i < 26; i++)
  {
    float middle = SkyNoise::takeRandom(seed) * 360.0f;
    int count = 2 + SkyNoise::takeRandom(seed) * 7.0f;
    for (int j = 0; j < count; j++)
    {
      float azimuth = glm::radians(middle + (SkyNoise::takeRandom(seed) - 0.5f) * count * 1.3f);
      float height = glm::radians(1.5f + SkyNoise::takeRandom(seed) * 2.3f);
      createTree(azimuth, getNearRidge(azimuth) - glm::radians(0.3f), height, 40.0f + 5.0f * SkyNoise::takeRandom(seed), 5);
    }
  }

  //And some that stand close by. Azimuth, metres away and how high they reach, in degrees
  const float CLOSE[7][3] = { { 321.0f, 17.0f, 19.0f }, { 327.0f, 21.0f, 13.5f }, { 309.0f, 26.0f, 9.5f }, { 128.0f, 19.0f, 15.0f }, { 121.0f, 23.0f, 11.0f }, { 47.0f, 16.0f, 21.0f }, { 55.0f, 22.0f, 12.0f } };
  for (int i = 0; i < 7; i++)
  {
    float azimuth = glm::radians(CLOSE[i][0]);
    float foot = std::atan(getGround(azimuth, CLOSE[i][1]).y / CLOSE[i][1]);
    float height = glm::radians(CLOSE[i][2]);
    createTree(azimuth, foot + height * 0.08f, height, CLOSE[i][1], 13);
  }
}

void SkyLand::createHouse(glm::vec3 _position, float _turn, glm::vec3 _size, float _roof)
{
  glm::vec3 along = glm::vec3(std::cos(_turn), 0.0f, std::sin(_turn)) * _size.x * 0.5f;
  glm::vec3 across = glm::vec3(-std::sin(_turn), 0.0f, std::cos(_turn)) * _size.z * 0.5f;
  glm::vec3 up = glm::vec3(0.0f, _size.y, 0.0f);
  glm::vec3 ridge = _position + up + glm::vec3(0.0f, _roof, 0.0f);

  for (int i = -1; i < 2; i += 2)
  {
    //A long wall and its half of the roof
    glm::vec3 wall = _position + across * (float)i;
    addQuad(wall - along, wall + along, wall + along + up, wall - along + up, PLAIN, 0.0f);
    addQuad(wall - along + up, wall + along + up, ridge + along, ridge - along, PLAIN, 0.0f);
    addLine(wall - along, wall + along, 1.1f, 0.0f);
    addLine(wall - along + up, wall + along + up, 1.1f, 0.0f);
    for (int j = 1; j < 6; j++)
    {
      addLine(wall + up + along * (j / 3.0f - 1.0f), ridge + along * (j / 3.0f - 1.0f), 0.8f, 0.0f);
    }

    //A gable
    glm::vec3 gable = _position + along * (float)i;
    addQuad(gable - across, gable + across, gable + across + up, gable - across + up, PLAIN, 0.0f);
    addTriangle(gable - across + up, gable + across + up, ridge + along * (float)i, PLAIN, 0.0f);
    addLine(gable - across, gable + across, 1.1f, 0.0f);
    addLine(gable - across + up, ridge + along * (float)i, 1.1f, 0.0f);
    addLine(gable + across + up, ridge + along * (float)i, 1.1f, 0.0f);
    addLine(gable - across, gable - across + up, 1.1f, 0.0f);
    addLine(gable + across, gable + across + up, 1.1f, 0.0f);

    //Windows, each with the amount of light in the air from which somebody is awake behind it
    int count = std::max(1.0f, _size.x / 3.0f);
    for (int j = 0; j < count; j++)
    {
      glm::vec3 middle = wall + across * (0.02f * i) + along * ((j + 0.5f) / count * 2.0f - 1.0f) + up * 0.55f;
      glm::vec3 half = glm::normalize(along) * 0.6f;
      glm::vec3 tall = glm::vec3(0.0f, 0.75f, 0.0f);
      addQuad(middle - half - tall, middle + half - tall, middle + half + tall, middle - half + tall, WINDOW, 1.2f + 7.0f * SkyNoise::takeRandom(seed));
    }
    glm::vec3 middle = gable + along * (0.02f * i) + up * 0.6f;
    glm::vec3 half = glm::normalize(across) * 0.6f;
    glm::vec3 tall = glm::vec3(0.0f, 0.75f, 0.0f);
    addQuad(middle - half - tall, middle + half - tall, middle + half + tall, middle - half + tall, WINDOW, 1.2f + 7.0f * SkyNoise::takeRandom(seed));
  }
  addLine(ridge - along, ridge + along, 1.1f, 0.0f);
}

void SkyLand::createVillage()
{
  //Between the near ridge and the hills, the light above it is in sky.dome.frag
  for (int i = 0; i < 15; i++)
  {
    float azimuth = glm::radians(259.0f + i * 1.75f + SkyNoise::takeRandom(seed) * 0.9f);
    float distance = 260.0f + SkyNoise::takeRandom(seed) * 90.0f;
    glm::vec3 position = SkyView::toWorld(SkyView::getDirection(azimuth, getNearRidge(azimuth) + glm::radians(0.05f + 0.55f * SkyNoise::takeRandom(seed)))) * distance;
    createHouse(position, azimuth + (SkyNoise::takeRandom(seed) - 0.5f) * 2.4f, glm::vec3(8.0f + 5.0f * SkyNoise::takeRandom(seed), 4.5f + 2.0f * SkyNoise::takeRandom(seed), 7.0f), 3.5f + SkyNoise::takeRandom(seed));
  }

  //The church
  float azimuth = glm::radians(270.6f);
  glm::vec3 position = SkyView::toWorld(SkyView::getDirection(azimuth, getNearRidge(azimuth) + glm::radians(0.5f))) * 250.0f;
  createHouse(position, azimuth + 0.35f, glm::vec3(15.0f, 6.5f, 8.0f), 5.0f);
  glm::vec3 tower = position - glm::vec3(std::cos(azimuth + 0.35f), 0.0f, std::sin(azimuth + 0.35f)) * 9.0f;
  createHouse(tower, azimuth + 0.35f, glm::vec3(4.6f, 13.0f, 4.6f), 0.5f);
  glm::vec3 top = tower + glm::vec3(0.0f, 25.0f, 0.0f);
  for (int i = 0; i < 4; i++)
  {
    float turn = azimuth + 0.35f + glm::radians(45.0f + 90.0f * i);
    glm::vec3 from = tower + glm::vec3(std::cos(turn) * 3.6f, 13.0f, std::sin(turn) * 3.6f);
    glm::vec3 to = tower + glm::vec3(std::cos(turn + 1.5708f) * 3.6f, 13.0f, std::sin(turn + 1.5708f) * 3.6f);
    addTriangle(from, to, top, PLAIN, 0.0f);
    addLine(from, top, 1.1f, 0.0f);
    addLine(from, to, 1.1f, 0.0f);
  }
  addLine(top, top + glm::vec3(0.0f, 3.0f, 0.0f), 1.1f, 0.0f);
}

void SkyLand::createBeam(glm::vec3 _from, glm::vec3 _to, glm::vec3 _side, glm::vec3 _up, bool _hasEnds)
{
  const glm::vec3 CORNERS[4] = { -_side - _up, _side - _up, _side + _up, -_side + _up };
  for (int i = 0; i < 4; i++)
  {
    glm::vec3 first = CORNERS[i];
    glm::vec3 second = CORNERS[(i + 1) % 4];
    addQuad(_from + first, _to + first, _to + second, _from + second, PLAIN, 0.0f);
    addLine(_from + first, _to + first, 1.2f, 0.0f);
    if (_hasEnds == true)
    {
      addLine(_from + first, _from + second, 1.2f, 0.0f);
      addLine(_to + first, _to + second, 1.2f, 0.0f);
    }
  }
  addQuad(_from + CORNERS[0], _from + CORNERS[1], _from + CORNERS[2], _from + CORNERS[3], PLAIN, 0.0f);
  addQuad(_to + CORNERS[0], _to + CORNERS[1], _to + CORNERS[2], _to + CORNERS[3], PLAIN, 0.0f);
}

void SkyLand::createFence()
{
  //A straight fence that passes 9 metres away
  float azimuth = glm::radians(338.0f);
  glm::vec3 closest = glm::vec3(std::sin(azimuth), 0.0f, -std::cos(azimuth)) * 9.0f;
  glm::vec3 along = glm::vec3(std::cos(azimuth), 0.0f, std::sin(azimuth));
  glm::vec3 across = glm::vec3(std::sin(azimuth), 0.0f, -std::cos(azimuth));
  glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f);

  std::vector<glm::vec3> feet;
  for (int i = -9; i < 9; i++)
  {
    glm::vec3 position = closest + along * (i * 2.4f + 0.3f * SkyNoise::takeRandom(seed));
    feet.push_back(getGround(std::atan2(position.x, -position.z), glm::length(position)));
  }
  for (int i = 0; i < feet.size(); i++)
  {
    glm::vec3 lean = along * (0.1f * (SkyNoise::takeRandom(seed) - 0.5f));
    createBeam(feet.at(i) - up * 0.1f, feet.at(i) + up * (1.1f + 0.1f * SkyNoise::takeRandom(seed)) + lean, along * 0.065f, across * 0.065f, true);
    if (i + 1 < feet.size())
    {
      for (int j = 0; j < 2; j++)
      {
        //Nailed to the side of the posts that you see
        glm::vec3 height = up * (0.45f + 0.42f * j) - across * 0.09f;
        createBeam(feet.at(i) + height, feet.at(i + 1) + height, across * 0.02f, up * 0.055f, i == 0 || i + 2 == feet.size());
      }
    }
  }
}

void SkyLand::createBuffers()
{
  landCount = landData.size() / 5;
  glGenVertexArrays(1, &landVAO);
  glGenBuffers(1, &landVBO);
  glBindVertexArray(landVAO);
  glBindBuffer(GL_ARRAY_BUFFER, landVBO);
  glBufferData(GL_ARRAY_BUFFER, landData.size() * sizeof(float), &landData.at(0), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);

  lineCount = lineData.size() / 10;
  glGenVertexArrays(1, &lineVAO);
  glGenBuffers(1, &lineVBO);
  glBindVertexArray(lineVAO);
  glBindBuffer(GL_ARRAY_BUFFER, lineVBO);
  glBufferData(GL_ARRAY_BUFFER, lineData.size() * sizeof(float), &lineData.at(0), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)(6 * sizeof(float)));
  glEnableVertexAttribArray(2);
  glBindVertexArray(0);

  //The graphics chip has its own copy
  landData = std::vector<float>();
  lineData = std::vector<float>();
}

void SkyLand::setUniforms(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  std::shared_ptr<SkyView> sky = view.lock();
  _shader->useShader();
  _shader->setMat4("projection", sky->getCurrentContext()->getProjection());
  _shader->setMat4("view", sky->getCurrentContext()->getView());
  _shader->setVec2("size", sky->getSize());
  _shader->setFloat("focalLength", sky->getFocalLength());
  _shader->setFloat("pixelRatio", core.lock()->getPixelRatio());
  _shader->setFloat("coreAzimuth", sky->getCoreAzimuth());
  _shader->setFloat("light", sky->getLight());
  _shader->setVec3("paper", sky->getPaper());
  _shader->setVec3("ink", sky->getInk());
}

void SkyLand::onDisplay()
{
  glDisable(GL_CULL_FACE);
  setUniforms(landShader.lock());
  glBindVertexArray(landVAO);
  glDrawArrays(GL_TRIANGLES, 0, landCount);

  //Lines have soft edges, so they come last and leave no depth behind
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
  glDepthMask(GL_FALSE);
  setUniforms(lineShader.lock());
  glBindVertexArray(lineVAO);
  glDrawArrays(GL_TRIANGLES, 0, lineCount);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glBindVertexArray(0);
  glUseProgram(0);
}

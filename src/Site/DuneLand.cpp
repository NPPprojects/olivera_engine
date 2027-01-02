#include "DuneLand.h"
#include "DuneCamera.h"
#include "DuneExposure.h"
#include "DuneHold.h"
#include "DuneLights.h"

#include <algorithm>
#include <cmath>

const float DuneLand::MAPSIZE = 12.0f;
const glm::vec3 DuneLand::PAGECOLOR = glm::vec3(8.0f, 10.0f, 16.0f) / 255.0f;

void DuneLand::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure)
{
  core = getCore();
  camera = _camera;
  lights = _lights;
  exposure = _exposure;
  row = 0;
  skyShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneSkyShader");
  landShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneLandShader");
  square = core.lock()->getResources()->load<olivera::VertexArray>("square");

  //Many heights to work out, so a few rows in every frame
  core.lock()->prepare([this]() { return addRows(); });
  core.lock()->prepare([this]() { buildMesh(); return true; });
  core.lock()->prepare([this]() { return addHeights(); });
  core.lock()->prepare([this]() { buildHeightMap(); return true; });
}

float DuneLand::getRandom(int _x, int _z)
{
  unsigned int mixed = (unsigned int)_x * 374761393u + (unsigned int)_z * 668265263u;
  mixed = (mixed ^ (mixed >> 13)) * 1274126177u;
  return ((mixed ^ (mixed >> 16)) & 0xffff) / 65535.0f;
}

float DuneLand::getNoise(float _x, float _z)
{
  int x = std::floor(_x);
  int z = std::floor(_z);
  float alongX = _x - x;
  float alongZ = _z - z;
  alongX = alongX * alongX * alongX * (alongX * (alongX * 6.0f - 15.0f) + 10.0f);
  alongZ = alongZ * alongZ * alongZ * (alongZ * (alongZ * 6.0f - 15.0f) + 10.0f);
  float back = glm::mix(getRandom(x, z), getRandom(x + 1, z), alongX);
  float front = glm::mix(getRandom(x, z + 1), getRandom(x + 1, z + 1), alongX);
  return glm::mix(back, front, alongZ);
}

float DuneLand::getWave(float _position)
{
  float along = _position - std::floor(_position);
  float crest = 0.7f;
  if (along < crest)
  {
    float up = along / crest;
    return up * up * (2.2f - 1.2f * up);
  }
  float down = (along - crest) / (1.0f - crest);
  return (1.0f - down) * (1.0f - down) * (1.0f + 0.6f * down);
}

float DuneLand::getHeight(float _x, float _z)
{
  //Everything far away is bigger, so that the dunes stand in rows up to the sky
  float far = glm::smoothstep(-3.0f, -42.0f, _z);
  float bend = getNoise(_x * 0.055f + 7.0f, _z * 0.055f) * glm::mix(2.6f, 0.9f, far) + getNoise(_x * 0.16f, _z * 0.16f + 40.0f) * 0.42f * (1.0f - far);
  float position = _x * 0.034f + _z * 0.052f + bend;

  //Crests are sharp nearby. Further on there are too few corners in the mesh to draw them that way
  float round = glm::mix(0.012f, 0.09f, far);
  float big = getWave(position - round) * 0.25f + getWave(position) * 0.5f + getWave(position + round) * 0.25f;
  float bigSize = 0.35f + 0.65f * getNoise(_x * 0.05f + 90.0f, _z * 0.05f + 3.0f);
  float small = getWave(_x * 0.11f - _z * 0.075f + getNoise(_x * 0.1f + 20.0f, _z * 0.1f + 11.0f) * 1.5f);
  float height = big * bigSize * glm::mix(1.5f, 5.4f, far) + small * glm::mix(0.34f, 0.12f, far);

  //The flame burns in a hollow, and nothing stands between it and the camera
  float behind = std::min(_z, 0.0f);
  float away = std::sqrt(_x * _x + behind * behind);
  float open = glm::smoothstep(2.0f, 8.5f, std::sqrt(_x * _x * 0.55f + behind * behind));
  float hollow = 0.07f * (getNoise(_x * 0.5f, _z * 0.5f) - 0.5f) + 0.05f * std::min(away, 4.0f) - 0.05f * std::max(_z, 0.0f);
  return glm::mix(hollow, height, open) - 0.3f * glm::smoothstep(3.0f, 9.0f, _z);
}

float DuneLand::getMoonlight(glm::vec3 _position)
{
  float light = 1.0f;
  float distance = 0.25f;
  for (int i = 0; i < 14; i++)
  {
    glm::vec3 point = _position + DuneLights::MOON * distance;
    float above = point.y - getHeight(point.x, point.z);
    light = std::min(light, 0.5f + above / (distance * 0.09f));
    distance *= 1.42f;
  }
  return glm::clamp(light, 0.0f, 1.0f);
}

bool DuneLand::addRows()
{
  vertices.reserve((COLUMNS + 1) * (ROWS + 1) * 7);

  //As wide as the camera sees, with small squares nearby and big ones far away
  for (; row <= ROWS && core.lock()->getHasTime() == true; row++)
  {
    float along = (float)row / ROWS;
    float away = 3.0f + 18.0f * along + 78.0f * along * along * along;
    float z = 13.0f - away;
    float half = 4.0f + away * 0.95f;
    for (int column = 0; column <= COLUMNS; column++)
    {
      float x = ((float)column / COLUMNS * 2.0f - 1.0f) * half;
      float reach = 0.02f + away * 0.004f;
      float height = getHeight(x, z);
      glm::vec3 normal = glm::normalize(glm::vec3(getHeight(x - reach, z) - getHeight(x + reach, z), 2.0f * reach, getHeight(x, z - reach) - getHeight(x, z + reach)));
      vertices.push_back(x);
      vertices.push_back(height);
      vertices.push_back(z);
      vertices.push_back(normal.x);
      vertices.push_back(normal.y);
      vertices.push_back(normal.z);
      vertices.push_back(getMoonlight(glm::vec3(x, height, z)));
    }
  }
  return row > ROWS;
}

void DuneLand::buildMesh()
{
  std::vector<unsigned int> indices;
  indices.reserve(COLUMNS * ROWS * 6);

  for (int row = 0; row < ROWS; row++)
  {
    for (int column = 0; column < COLUMNS; column++)
    {
      unsigned int first = row * (COLUMNS + 1) + column;
      unsigned int above = first + COLUMNS + 1;
      indices.push_back(first);
      indices.push_back(first + 1);
      indices.push_back(above);
      indices.push_back(first + 1);
      indices.push_back(above + 1);
      indices.push_back(above);
    }
  }
  indexCount = indices.size();

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glGenBuffers(1, &EBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), &vertices.at(0), GL_STATIC_DRAW);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
  glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), &indices.at(0), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 7 * sizeof(float), (void*)(6 * sizeof(float)));
  glEnableVertexAttribArray(2);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  std::vector<float>().swap(vertices);
}

bool DuneLand::addHeights()
{
  heights.reserve(MAPWIDTH * MAPWIDTH);
  while (heights.size() < MAPWIDTH * MAPWIDTH && core.lock()->getHasTime() == true)
  {
    float z = ((float)(heights.size() / MAPWIDTH) / (MAPWIDTH - 1) * 2.0f - 1.0f) * MAPSIZE;
    for (int column = 0; column < MAPWIDTH; column++)
    {
      heights.push_back(getHeight(((float)column / (MAPWIDTH - 1) * 2.0f - 1.0f) * MAPSIZE, z));
    }
  }
  return heights.size() == MAPWIDTH * MAPWIDTH;
}

void DuneLand::buildHeightMap()
{
  glGenTextures(1, &heightMap);
  glBindTexture(GL_TEXTURE_2D, heightMap);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, MAPWIDTH, MAPWIDTH, 0, GL_RED, GL_FLOAT, &heights.at(0));
  std::vector<float>().swap(heights);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void DuneLand::setHold(std::shared_ptr<DuneHold> _hold)
{
  hold = _hold;
}

glm::vec4 DuneLand::getFoot()
{
  //From its wrist outwards, in the smith's own centimetres. On a wide screen the arm leaves to the side and never gets there
  glm::mat4 matrix = hold.lock()->getMatrix(2);
  glm::vec3 place = glm::vec3(matrix * glm::vec4(19.4f, -2.1f, -0.1f, 1.0f));
  glm::vec3 arm = glm::normalize(glm::vec3(matrix * glm::vec4(0.95f, -0.2f, 0.28f, 0.0f)));
  float there = hold.lock()->getSolid(2) * glm::smoothstep(0.4f, 0.75f, -arm.y);
  if (there <= 0.0f)
  {
    return glm::vec4(0.0f, 0.0f, 1.0f, 0.0f);
  }
  for (int i = 0; i < 5; i++)
  {
    place += arm * ((place.y - getHeight(place.x, place.z)) / -arm.y);
  }
  return glm::vec4(place.x, place.z, camera.lock()->getShapeScale() * 5.0f, there);
}

GLuint DuneLand::getHeightMap()
{
  return heightMap;
}

void DuneLand::drawSky()
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();

  skyShader.lock()->useShader();
  skyShader.lock()->setMat4("unproject", glm::inverse(cameraContext->getProjection() * glm::mat4(glm::mat3(cameraContext->getView()))));
  skyShader.lock()->setVec3("pageColor", PAGECOLOR);
  skyShader.lock()->setFloat("spread", camera.lock()->getSpread());
  skyShader.lock()->setFloat("pixelAngle", 0.62f * core.lock()->getPixelRatio() / std::max(core.lock()->getScreenHeight(), 1));
  skyShader.lock()->setFloat("time", camera.lock()->getTime());

  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(square.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, square.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glEnable(GL_DEPTH_TEST);
  glUseProgram(0);
}

void DuneLand::drawLand()
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();

  landShader.lock()->useShader();
  landShader.lock()->setMat4("projection", cameraContext->getProjection());
  landShader.lock()->setMat4("view", cameraContext->getView());
  landShader.lock()->setVec3("viewPos", camera.lock()->getPosition());
  lights.lock()->use(landShader.lock());
  landShader.lock()->setVec3("pageColor", PAGECOLOR);
  landShader.lock()->setFloat("fade", camera.lock()->getFade());
  landShader.lock()->setFloat("height", exposure.lock()->getHeight());
  landShader.lock()->setVec4("foot", getFoot());

  glDisable(GL_CULL_FACE);
  glBindVertexArray(VAO);
  glDrawElements(GL_TRIANGLES, indexCount, GL_UNSIGNED_INT, 0);
  glBindVertexArray(0);
  glEnable(GL_CULL_FACE);
  glUseProgram(0);
}

void DuneLand::onDisplay()
{
  drawSky();
  drawLand();
}

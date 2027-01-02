#include "SkyDome.h"
#include "SkyNoise.h"
#include "SkyView.h"

#include <GL/glew.h>

#include <algorithm>
#include <cmath>

void SkyDome::onInitialise(std::shared_ptr<SkyView> _view, std::string _domeShader, std::string _starShader, std::string _mesh)
{
  core = getCore();
  view = _view;
  domeShader = core.lock()->getResources()->load<olivera::ShaderProgram>(_domeShader);
  starShader = core.lock()->getResources()->load<olivera::ShaderProgram>(_starShader);
  mesh = core.lock()->getResources()->load<olivera::VertexArray>(_mesh);
  countedLight = 0.0f;
  countedTurns = 0;

  //A lot of noise to work out, so a part of it at a time
  row = 0;
  starSeed = 3;
  core.lock()->prepare([this]() { return createGalaxy(); });
  core.lock()->prepare([this]() { return createClouds(); });
  core.lock()->prepare([this]() { return createStars(); });
  core.lock()->prepareShaders();
}

int SkyDome::createTexture(int _width, int _height, std::vector<unsigned char> &_data)
{
  unsigned int textureID;
  glGenTextures(1, &textureID);
  glBindTexture(GL_TEXTURE_2D, textureID);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, _width, _height, 0, GL_RED, GL_UNSIGNED_BYTE, &_data.at(0));
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  return textureID;
}

bool SkyDome::createGalaxy()
{
  //The Milky Way all the way round, 26 degrees to each side of its middle
  int width = 1080;
  int height = 312;
  for (; row < height && core.lock()->getHasTime() == true; row++)
  {
    for (int x = 0; x < width; x++)
    {
      float glow = noise.getGlow(glm::radians((x + 0.5f) / width * 360.0f - 180.0f), glm::radians((row + 0.5f) / height * 52.0f - 26.0f));
      galaxy.push_back(glm::clamp(glow / 1.8f, 0.0f, 1.0f) * 255.0f);
    }
  }
  if (row < height)
  {
    return false;
  }
  galaxyTexture = createTexture(width, height, galaxy);
  std::vector<unsigned char>().swap(galaxy);
  return true;
}

bool SkyDome::createClouds()
{
  //Thin clouds everywhere above and just below the horizon
  int width = 512;
  int height = 128;
  while (clouds.size() < width * height && core.lock()->getHasTime() == true)
  {
    int y = clouds.size() / width;
    for (int x = 0; x < width; x++)
    {
      glm::vec3 position = SkyView::getDirection(glm::radians((x + 0.5f) / width * 360.0f), glm::radians((y + 0.5f) / height * 100.0f - 10.0f));
      clouds.push_back(noise.getCloud(position, 3.0f) * 255.0f);
    }
  }
  if (clouds.size() < width * height)
  {
    return false;
  }
  cloudTexture = createTexture(width, height, clouds);
  std::vector<unsigned char>().swap(clouds);
  return true;
}

bool SkyDome::createStars()
{
  uint32_t seed = starSeed;
  while (stars.size() < 10000)
  {
    if (!core.lock()->getHasTime())
    {
      starSeed = seed;
      return false;
    }

    float latitude = std::asin(2.0f * SkyNoise::takeRandom(seed) - 1.0f);
    float longitude = glm::radians(SkyNoise::takeRandom(seed) * 360.0f - 180.0f);
    float glow = noise.getGlow(longitude, latitude);

    //As in the real sky, there are about three times as many stars with every magnitude
    Star star;
    star.magnitude = std::max(-1.0f, 7.8f + 2.0f * std::log10(std::max(SkyNoise::takeRandom(seed), 0.000001f)));
    star.position = glm::vec3(std::cos(latitude) * std::cos(longitude), std::cos(latitude) * std::sin(longitude), std::sin(latitude));

    //More of them along the Milky Way, but the small ones there are what it's made of
    if (SkyNoise::takeRandom(seed) < 0.42f + glow && (glow < 0.4f || star.magnitude < 4.4f))
    {
      stars.push_back(star);
    }
  }

  std::vector<float> bufferData;
  const float CORNERS[12] = { -1, -1, 1, -1, 1, 1, -1, -1, 1, 1, -1, 1 };
  for (int i = 0; i < stars.size(); i++)
  {
    for (int j = 0; j < 6; j++)
    {
      bufferData.push_back(stars.at(i).position.x);
      bufferData.push_back(stars.at(i).position.y);
      bufferData.push_back(stars.at(i).position.z);
      bufferData.push_back(stars.at(i).magnitude);
      bufferData.push_back(CORNERS[j * 2]);
      bufferData.push_back(CORNERS[j * 2 + 1]);
    }
  }

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, bufferData.size() * sizeof(float), &bufferData.at(0), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(4 * sizeof(float)));
  glEnableVertexAttribArray(1);
  glBindVertexArray(0);
  return true;
}

void SkyDome::countStars()
{
  //Only once the light has settled
  float light = view.lock()->getLight();
  if (light != std::floor(light) || (light == countedLight && countedTurns == view.lock()->getTurns()))
  {
    return;
  }
  countedLight = light;
  countedTurns = view.lock()->getTurns();

  int seen = 0;
  int all = 0;
  for (int i = 0; i < stars.size(); i++)
  {
    //The same as in sky.star.vert
    float height = (glm::transpose(view.lock()->getGalaxy()) * stars.at(i).position).z;
    if (height < 0.05f)
    {
      continue;
    }
    float magnitude = stars.at(i).magnitude + 0.2f * (1.0f / (height + 0.025f) - 1.0f);
    if (magnitude < view.lock()->getLimit())
    {
      seen++;
    }
    if (magnitude < 7.8f)
    {
      all++;
    }
  }
  view.lock()->tell(4, seen, all, light);
}

void SkyDome::onTick()
{
  countStars();
}

void SkyDome::onDisplay()
{
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  drawSky();

  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
  drawStars();
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
}

void SkyDome::drawSky()
{
  std::shared_ptr<SkyView> sky = view.lock();
  domeShader.lock()->useShader();
  domeShader.lock()->setInt("galaxy", 0);
  domeShader.lock()->setInt("clouds", 1);
  domeShader.lock()->setMat3("frame", glm::transpose(sky->getFrame()));
  domeShader.lock()->setMat3("toGalaxy", sky->getGalaxy());
  domeShader.lock()->setVec2("size", sky->getSize());
  domeShader.lock()->setVec2("center", sky->getCenter());
  domeShader.lock()->setFloat("focalLength", sky->getFocalLength());
  domeShader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio());
  domeShader.lock()->setVec3("air", sky->getAir());
  domeShader.lock()->setFloat("milk", sky->getMilk());
  domeShader.lock()->setFloat("light", sky->getLight());
  domeShader.lock()->setVec3("paper", sky->getPaper());
  domeShader.lock()->setVec3("ink", sky->getInk());

  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, cloudTexture);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, galaxyTexture);
  glBindVertexArray(mesh.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, mesh.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glUseProgram(0);
}

void SkyDome::drawStars()
{
  std::shared_ptr<SkyView> sky = view.lock();
  starShader.lock()->useShader();
  starShader.lock()->setMat3("fromGalaxy", glm::transpose(sky->getGalaxy()));
  starShader.lock()->setMat3("toFrame", sky->getFrame());
  starShader.lock()->setVec2("size", sky->getSize());
  starShader.lock()->setVec2("center", sky->getCenter());
  starShader.lock()->setFloat("focalLength", sky->getFocalLength());
  starShader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio());
  starShader.lock()->setFloat("limit", sky->getLimit());
  starShader.lock()->setVec3("paper", sky->getPaper());
  starShader.lock()->setVec3("ink", sky->getInk());
  glBindVertexArray(VAO);
  glDrawArrays(GL_TRIANGLES, 0, stars.size() * 6);
  glBindVertexArray(0);
  glUseProgram(0);
}

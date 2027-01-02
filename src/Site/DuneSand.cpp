#include "DuneSand.h"
#include "DuneCamera.h"
#include "DuneExposure.h"
#include "DuneHold.h"
#include "DuneLand.h"
#include "DuneLights.h"
#include "DuneWind.h"

#include <algorithm>
#include <cmath>
#include <iostream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneSand> DuneSand::pageSand;

void DuneSand::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLand> _land)
{
  core = getCore();
  pageSand = getEntity()->getComponent<DuneSand>();
  camera = _camera;
  wind = _wind;
  hold = _hold;
  land = _land;
  moveShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneMoveShader");
  sandShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneSandShader");
  seed = 90210u;
  current = 0;
  isSettling = false;
  hasPlaces = false;

  core.lock()->prepare([this]() { linkAgain(); return true; });
  core.lock()->prepare([this]() { return addGrains(); });
  core.lock()->prepare([this]() { buildGrains(); return true; });
  core.lock()->prepareShaders();
#ifndef __EMSCRIPTEN__
  glEnable(GL_PROGRAM_POINT_SIZE);
#endif
}

void DuneSand::linkAgain()
{
  //What the first shader writes has to be known before it is linked, so link it again
  const char* written[2] = { "movedPos", "movedVelocity" };
  glTransformFeedbackVaryings(moveShader.lock()->getID(), 2, written, GL_INTERLEAVED_ATTRIBS);
  glLinkProgram(moveShader.lock()->getID());
#ifndef __EMSCRIPTEN__
  int success;
  glGetProgramiv(moveShader.lock()->getID(), GL_LINK_STATUS, &success);
  if (!success)
  {
    std::cout << "ERROR::SHADER:: The sand can't be moved, the program didn't link again" << std::endl;
  }
#endif
}

float DuneSand::getRandom()
{
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed & 0xffffff) / 16777216.0f;
}

void DuneSand::addGrain(glm::vec3 _home, glm::vec3 _normal, float _tint, float _kind)
{
  //Everything starts on the ground, more of it near the flame
  float x = (getRandom() * 2.0f - 1.0f) * 8.0f;
  float z = 5.5f - 13.0f * getRandom();
  moving.insert(moving.end(), { x, land.lock()->getHeight(x, z), z, 0.0f, 0.0f, 0.0f });
  fixed.insert(fixed.end(), { _home.x, _home.y, _home.z, _normal.x, _normal.y, _normal.z, getRandom(), getRandom(), _tint, _kind });
}

bool DuneSand::addGrains()
{
  const int ALL = FRAME + HAND + HAND + LOOSE;
  if (homes.empty())
  {
    homes = hold.lock()->getGrains(0, FRAME);
    homes.resize(FRAME);
    fixed.reserve(ALL * FIXED);
    moving.reserve(ALL * 6);
    firstGrain[0] = 0;
    firstGrain[1] = FRAME;
    firstGrain[2] = FRAME + HAND;
  }

  int i = fixed.size() / FIXED;
  while (i < ALL && core.lock()->getHasTime() == true)
  {
    for (int last = std::min(i + 500, ALL); i < last; i++)
    {
      if (i < FRAME)
      {
        addGrain(homes.at(i).position, homes.at(i).normal, 0.0f, 0.0f);
      }
      else if (i < FRAME + HAND + HAND)
      {
        //The hands aren't there yet, so their grains don't know where they belong
        float side = -1.0f;
        if (i >= FRAME + HAND)
        {
          side = 1.0f;
        }
        addGrain(DuneGeometry::Grain().position, DuneGeometry::Grain().normal, side, 1.0f);
      }
      else
      {
        addGrain(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 0.0f, 2.0f);
      }
    }
  }
  return i == ALL;
}

void DuneSand::buildGrains()
{
  std::vector<DuneGeometry::Grain>().swap(homes);
  count = moving.size() / 6;

  glGenVertexArrays(2, VAO);
  glGenBuffers(2, VBO);
  glGenBuffers(1, &fixedVBO);
  glBindBuffer(GL_ARRAY_BUFFER, fixedVBO);
  glBufferData(GL_ARRAY_BUFFER, fixed.size() * sizeof(float), &fixed.at(0), GL_STATIC_DRAW);
  for (int i = 0; i < 2; i++)
  {
    glBindVertexArray(VAO[i]);
    glBindBuffer(GL_ARRAY_BUFFER, VBO[i]);
    glBufferData(GL_ARRAY_BUFFER, moving.size() * sizeof(float), &moving.at(0), GL_DYNAMIC_COPY);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, fixedVBO);
    glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, 10 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(4);
  }
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DuneSand::setHome(int _number)
{
  std::vector<DuneGeometry::Grain> grains = hold.lock()->getGrains(_number, HAND);
  int first = firstGrain[_number] * FIXED;
  for (int i = 0; i < grains.size(); i++)
  {
    for (int axis = 0; axis < 3; axis++)
    {
      fixed[first + i * FIXED + axis] = grains.at(i).position[axis];
      fixed[first + i * FIXED + 3 + axis] = grains.at(i).normal[axis];
    }
  }
  glBindBuffer(GL_ARRAY_BUFFER, fixedVBO);
  glBufferSubData(GL_ARRAY_BUFFER, first * sizeof(float), grains.size() * FIXED * sizeof(float), &fixed.at(first));
  glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void DuneSand::setLights(std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure)
{
  lights = _lights;
  exposure = _exposure;
}

void DuneSand::setPlaces(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  _shader->setMat4("frame", hold.lock()->getMatrix(0));
  _shader->setMat4("magusHand", hold.lock()->getMatrix(1));
  _shader->setMat4("smithHand", hold.lock()->getMatrix(2));
  _shader->setVec2("gather", glm::vec2(hold.lock()->getGather(0), hold.lock()->getGather(1)));
  _shader->setFloat("size", camera.lock()->getShapeScale());
}

void DuneSand::onTick()
{
  if (camera.lock()->getStep() > 0.0f || isSettling == true)
  {
    moveGrains();
  }
  isSettling = false;
}

void DuneSand::moveGrains()
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  glm::mat4 lookAt = cameraContext->getView();

  moveShader.lock()->useShader();
  setPlaces(moveShader.lock());
  const std::string NAMES[3] = { "frameBefore", "magusBefore", "smithBefore" };
  for (int i = 0; i < 3; i++)
  {
    if (isSettling == true || !hasPlaces)
    {
      before[i] = hold.lock()->getMatrix(i);
    }
    moveShader.lock()->setMat4(NAMES[i], before[i]);
    before[i] = hold.lock()->getMatrix(i);
  }
  hasPlaces = true;
  moveShader.lock()->setMat4("viewProjection", cameraContext->getProjection() * lookAt);
  moveShader.lock()->setVec3("cameraRight", glm::vec3(lookAt[0][0], lookAt[1][0], lookAt[2][0]));
  moveShader.lock()->setVec3("cameraUp", glm::vec3(lookAt[0][1], lookAt[1][1], lookAt[2][1]));
  moveShader.lock()->setFloat("aspect", (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight());
  moveShader.lock()->setVec3("wind", wind.lock()->getWind());
  moveShader.lock()->setVec2("pointer", wind.lock()->getPointer());
  moveShader.lock()->setVec2("push", wind.lock()->getPush());
  moveShader.lock()->setFloat("burst", wind.lock()->getBurst());
  moveShader.lock()->setFloat("time", camera.lock()->getTime());
  moveShader.lock()->setFloat("deltaTime", camera.lock()->getStep());
  moveShader.lock()->setFloat("mapSize", DuneLand::MAPSIZE);
  moveShader.lock()->setBool("isSettling", isSettling);
  moveShader.lock()->setInt("heightMap", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, land.lock()->getHeightMap());

  //Nothing is drawn here, the graphics chip only works out where every grain goes
  int next = 1 - current;
  glEnable(GL_RASTERIZER_DISCARD);
  glBindVertexArray(VAO[current]);
  glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, VBO[next]);
  glBeginTransformFeedback(GL_POINTS);
  glDrawArrays(GL_POINTS, 0, count);
  glEndTransformFeedback();
  glBindBufferBase(GL_TRANSFORM_FEEDBACK_BUFFER, 0, 0);
  glBindVertexArray(0);
  glDisable(GL_RASTERIZER_DISCARD);
  glUseProgram(0);
  current = next;
}

void DuneSand::onDisplay()
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();

  sandShader.lock()->useShader();
  sandShader.lock()->setMat4("projection", cameraContext->getProjection());
  sandShader.lock()->setMat4("view", cameraContext->getView());
  setPlaces(sandShader.lock());
  lights.lock()->use(sandShader.lock());
  sandShader.lock()->setVec2("solid", glm::vec2(hold.lock()->getSolid(0), hold.lock()->getSolid(1)));
  sandShader.lock()->setVec3("viewPos", camera.lock()->getPosition());
  sandShader.lock()->setVec2("pointer", wind.lock()->getPointer());
  sandShader.lock()->setFloat("aspect", (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight());
  sandShader.lock()->setFloat("screenHeight", exposure.lock()->getHeight());
  sandShader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio() * exposure.lock()->getHeight() / std::max(core.lock()->getScreenHeight(), 1));
  sandShader.lock()->setFloat("fade", camera.lock()->getFade());
  sandShader.lock()->setFloat("mapSize", DuneLand::MAPSIZE);
  sandShader.lock()->setInt("heightMap", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, land.lock()->getHeightMap());

  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(VAO[current]);
  glDrawArrays(GL_POINTS, 0, count);
  glBindVertexArray(0);
  glDisable(GL_BLEND);
  glUseProgram(0);
}

void DuneSand::settle()
{
  hold.lock()->settle();
  isSettling = true;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void duneSettle()
{
  if (!DuneSand::pageSand.expired())
  {
    DuneSand::pageSand.lock()->settle();
  }
}
#endif

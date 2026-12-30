#include "DuneSand.h"
#include "DuneCamera.h"
#include "DuneFlame.h"
#include "DuneLand.h"
#include "DuneShape.h"
#include "DuneWind.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <iostream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneSand> DuneSand::pageSand;

void DuneSand::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneFlame> _flame, std::shared_ptr<DuneLand> _land)
{
  core = getCore();
  pageSand = getEntity()->getComponent<DuneSand>();
  camera = _camera;
  wind = _wind;
  flame = _flame;
  land = _land;
  moveShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneMoveShader");
  sandShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneSandShader");
  seed = 90210u;
  current = 0;
  isSettling = false;
  cycle = 0.0f;
  glassesGather = 0.0f;
  handsGather = 0.0f;

  //What the first shader writes has to be known before it is linked, so link it again
  const char* written[2] = { "movedPos", "movedVelocity" };
  glTransformFeedbackVaryings(moveShader.lock()->getID(), 2, written, GL_INTERLEAVED_ATTRIBS);
  glLinkProgram(moveShader.lock()->getID());
  int success;
  glGetProgramiv(moveShader.lock()->getID(), GL_LINK_STATUS, &success);
  if (!success)
  {
    std::cout << "ERROR::SHADER:: The sand can't be moved, the program didn't link again" << std::endl;
  }

#ifndef __EMSCRIPTEN__
  glEnable(GL_PROGRAM_POINT_SIZE);
#endif

  buildGrains();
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

void DuneSand::buildGrains()
{
  std::vector<DuneShape::Grain> glasses = DuneShape::drawGlasses().getGrains(GLASSES);
  for (int i = 0; i < glasses.size(); i++)
  {
    addGrain(glasses.at(i).position, glasses.at(i).normal, 0.0f, 0.0f);
  }
  for (int side = -1; side <= 1; side += 2)
  {
    std::vector<DuneShape::Grain> hand = DuneShape::drawHand(side).getGrains(HAND);
    for (int i = 0; i < hand.size(); i++)
    {
      addGrain(hand.at(i).position, hand.at(i).normal, side, 1.0f);
    }
  }
  for (int i = 0; i < LOOSE; i++)
  {
    addGrain(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), 0.0f, 2.0f);
  }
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

glm::mat4 DuneSand::getShape()
{
  float time = camera.lock()->getTime();
  glm::vec3 floating = camera.lock()->getShapePosition() + glm::vec3(0.0f, std::sin(time * 0.6f) * 0.03f, 0.0f);
  float hands = glm::clamp(camera.lock()->getView(), 0.0f, 1.0f);
  glm::mat4 shape = glm::translate(glm::mat4(1.0f), floating);
  shape = glm::rotate(shape, (0.1f + 0.14f * std::sin(time * 0.23f)) * (1.0f - hands) + 0.05f * std::sin(time * 0.3f) * hands, glm::vec3(0.0f, 1.0f, 0.0f));
  shape = glm::rotate(shape, 0.1f, glm::vec3(1.0f, 0.0f, 0.0f));
  return glm::scale(shape, glm::vec3(camera.lock()->getShapeScale()));
}

void DuneSand::onTick()
{
  float step = camera.lock()->getStep();
  float view = camera.lock()->getView();

  //Over the dunes the glasses come and go. The hands keep hold of them, and the last view is for the flame
  bool isGlasses = false;
  if (view < 0.5f)
  {
    cycle += step;
    if (cycle > 26.0f)
    {
      cycle = 0.0f;
    }
    isGlasses = cycle > 0.7f && cycle < 20.0f;
  }
  else
  {
    cycle = 1.0f;
    isGlasses = view < 1.45f;
  }
  bool isHands = view > 0.5f && view < 1.45f;

  float glassesTarget = 0.0f;
  float handsTarget = 0.0f;
  if (isGlasses == true)
  {
    glassesTarget = 1.0f;
  }
  if (isHands == true)
  {
    handsTarget = 1.0f;
  }
  glassesGather += glm::clamp(glassesTarget - glassesGather, -step / 3.2f, step / 2.6f);
  handsGather += glm::clamp(handsTarget - handsGather, -step / 2.4f, step / 2.6f);

  if (isSettling == true)
  {
    glassesGather = glassesTarget;
    handsGather = handsTarget;
    if (view < 0.5f)
    {
      glassesGather = 1.0f;
      cycle = 4.0f;
    }
  }
  if (step > 0.0f || isSettling == true)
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
  moveShader.lock()->setMat4("shape", getShape());
  moveShader.lock()->setMat4("viewProjection", cameraContext->getProjection() * lookAt);
  moveShader.lock()->setVec3("cameraRight", glm::vec3(lookAt[0][0], lookAt[1][0], lookAt[2][0]));
  moveShader.lock()->setVec3("cameraUp", glm::vec3(lookAt[0][1], lookAt[1][1], lookAt[2][1]));
  moveShader.lock()->setFloat("aspect", (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight());
  moveShader.lock()->setVec3("wind", wind.lock()->getWind());
  moveShader.lock()->setVec2("pointer", wind.lock()->getPointer());
  moveShader.lock()->setVec2("push", wind.lock()->getPush());
  moveShader.lock()->setFloat("burst", wind.lock()->getBurst());
  moveShader.lock()->setVec2("gather", glm::vec2(glassesGather, handsGather));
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
  sandShader.lock()->setMat4("shape", getShape());
  sandShader.lock()->setVec3("viewPos", camera.lock()->getPosition());
  sandShader.lock()->setVec3("flamePos", flame.lock()->getLightPosition());
  sandShader.lock()->setFloat("flameLight", flame.lock()->getLight());
  sandShader.lock()->setVec2("gather", glm::vec2(glassesGather, handsGather));
  sandShader.lock()->setVec2("pointer", wind.lock()->getPointer());
  sandShader.lock()->setFloat("aspect", (float)core.lock()->getScreenWidth() / core.lock()->getScreenHeight());
  sandShader.lock()->setFloat("screenHeight", core.lock()->getScreenHeight());
  sandShader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio());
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

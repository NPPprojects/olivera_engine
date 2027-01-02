#include "DuneHold.h"
#include "DuneArcs.h"
#include "DuneCamera.h"
#include "DuneExposure.h"
#include "DuneLights.h"
#include "DuneSand.h"
#include "DuneStandIn.h"
#include <olivera/stb_image.h>

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneHold> DuneHold::pageHold;

void DuneHold::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure)
{
  core = getCore();
  camera = _camera;
  lights = _lights;
  exposure = _exposure;
  solidShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneSolidShader");
  depthShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneDepthShader");
  turn = -0.7f;
  turnSpeed = 0.0f;
  shadowFrame = 0;
  isSettling = false;

  geometries.resize(3);
  solids.resize(3);
  hasFrame = false;
  for (int i = 0; i < 3; i++)
  {
    gather[i] = 0.0f;
    isReady[i] = i == 0;
  }
  hasSkin = false;
  hasCloth = false;
  hasMetal = false;
  loadingStep = -1;
  pageHold = getEntity()->getComponent<DuneHold>();

  core.lock()->prepareShaders();
  core.lock()->prepare([this]() { linkAgain(); return true; });
  core.lock()->prepare([this]() { loadFrame(); return true; });
  core.lock()->prepare([this]()
  {
    if (hasFrame == true)
    {
      geometries.at(0).fitFrame("/frame.obj");
    }
    return true;
  });
  core.lock()->prepareShaders();
  core.lock()->prepare([this]()
  {
    solids.at(0) = std::make_shared<DuneSolid>(geometries.at(0));
    createTextures();
    return true;
  });

  //From 72 sides, a few of them in every frame
  core.lock()->prepare([this]()
  {
    return solids.at(0)->bakeOcclusion(depthShader.lock(), core.lock()->getResources()->load<olivera::ShaderProgram>("duneBakeShader"), 8);
  });

#ifndef __EMSCRIPTEN__
  //Only a page has them somewhere else
  loadHands();
#endif
}

void DuneHold::linkAgain()
{
  //What the shader writes has to be known before it is linked, so link it again
  std::shared_ptr<olivera::ShaderProgram> bakeShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneBakeShader");
  const char* written[1] = { "seen" };
  glTransformFeedbackVaryings(bakeShader->getID(), 1, written, GL_INTERLEAVED_ATTRIBS);
  glLinkProgram(bakeShader->getID());
}

void DuneHold::loadFrame()
{
  //The page brings the real Frame along, it is never one of the engine's own files
  if (geometries.at(0).loadFile("/frame.obj", ACETATE))
  {
    hasFrame = true;
  }
  else
  {
    geometries.at(0) = DuneStandIn::getFrame();
  }
}

void DuneHold::setSand(std::shared_ptr<DuneSand> _sand)
{
  sand = _sand;
}

void DuneHold::setArcs(std::shared_ptr<DuneArcs> _arcs)
{
  arcs = _arcs;
}

const std::vector<DuneHold::End> &DuneHold::getEnds()
{
  return ends;
}

void DuneHold::loadHands()
{
  if (loadingStep < 0)
  {
    loadingStep = 0;
  }
}

bool DuneHold::getHasHands()
{
  return isReady[1] && isReady[2];
}

void DuneHold::loadStep()
{
  //A little in every frame, so that nothing on the screen stands still meanwhile
  const int BAKES = 9;
  int step = loadingStep;
  loadingStep++;
  if (step < 9)
  {
    loadTexture(step);
    return;
  }
  step -= 9;
  int number = 1 + step / (BAKES + 3);
  step = step % (BAKES + 3);
  if (number > 2)
  {
    loadingStep = -2;
    return;
  }
  if (step == 0)
  {
    const std::string PATHS[3] = { "", "../resources/objects/Site/duneMagus.obj", "../resources/objects/Site/duneSmith.obj" };
    const int MATERIALS[3] = { ACETATE, SKIN, PLATE };
    if (!geometries.at(number).loadFile(PATHS[number], MATERIALS[number]))
    {
      geometries.at(number) = DuneStandIn::getHand(number * 2 - 3);
      if (number == 1)
      {
        hasSkin = false;
        hasCloth = false;
      }
      else
      {
        hasMetal = false;
      }
    }
    if (number == 2)
    {
      loadEnds();
    }
#ifdef __EMSCRIPTEN__
    //Files are kept in memory there, and nobody reads them twice
    std::remove(PATHS[number].c_str());
#endif
    return;
  }
  if (step == 1)
  {
    solids.at(number) = std::make_shared<DuneSolid>(geometries.at(number));
    return;
  }
  if (step < BAKES + 2)
  {
    solids.at(number)->bakeOcclusion(depthShader.lock(), core.lock()->getResources()->load<olivera::ShaderProgram>("duneBakeShader"), 8);
    return;
  }
  sand.lock()->setHome(number);
  geometries.at(number) = DuneGeometry();
  isReady[number] = true;
}

void DuneHold::createTextures()
{
  for (int i = 0; i < 9; i++)
  {
    GLuint texture;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    const unsigned char GREY[4] = { 128, 128, 255, 255 };
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, GREY);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    textures.push_back(texture);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
}

void DuneHold::loadTexture(int _number)
{
  const std::string NAMES[9] = { "duneMagusSkin", "duneMagusSkinNormal", "duneMagusSkinShade", "duneMagusCloth", "duneMagusClothNormal", "duneMagusClothShade", "duneSmith", "duneSmithNormal", "duneSmithSurface" };
  bool* all[3] = { &hasSkin, &hasCloth, &hasMetal };
  if (_number % 3 == 0)
  {
    *all[_number / 3] = true;
  }
  int width, height, channels;
  stbi_set_flip_vertically_on_load(true);
  unsigned char* data = stbi_load(("../resources/textures/Site/" + NAMES[_number] + ".jpg").c_str(), &width, &height, &channels, 4);
  if (!data)
  {
    data = stbi_load(("../resources/textures/Site/" + NAMES[_number] + ".png").c_str(), &width, &height, &channels, 4);
  }
  if (!data)
  {
    *all[_number / 3] = false;
    return;
  }
  glBindTexture(GL_TEXTURE_2D, textures.at(_number));
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
  glGenerateMipmap(GL_TEXTURE_2D);
  stbi_image_free(data);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  //Cables and the hem go around, and start again
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  //Sharp also where the cloth is seen from the side
  glTexParameterf(GL_TEXTURE_2D, 0x84FE, 6.0f);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void DuneHold::loadEnds()
{
  //Where they are on the plain hand
  ends.clear();
  ends.resize(5);
  const glm::vec3 PLACES[5] = { glm::vec3(26.0f, 3.6f, 1.0f), glm::vec3(24.2f, 4.6f, 0.4f), glm::vec3(28.6f, -11.4f, 1.8f), glm::vec3(26.6f, -12.0f, 1.2f), glm::vec3(31.0f, 2.4f, -1.0f) };
  const glm::vec3 DIRECTIONS[5] = { glm::vec3(-0.7f, 0.6f, 0.2f), glm::vec3(-0.7f, 0.6f, 0.2f), glm::vec3(-0.6f, -0.7f, 0.3f), glm::vec3(-0.6f, -0.7f, 0.3f), glm::vec3(-0.3f, 0.9f, 0.2f) };
  for (int i = 0; i < 5; i++)
  {
    ends.at(i).middle = PLACES[i];
    ends.at(i).direction = DIRECTIONS[i];
  }
  std::ifstream file("../resources/objects/Site/duneHands.txt");
  std::string line;
  while (std::getline(file, line))
  {
    std::istringstream words(line);
    std::string name;
    End end;
    if (words >> name >> end.middle.x >> end.middle.y >> end.middle.z >> end.direction.x >> end.direction.y >> end.direction.z)
    {
      for (int i = 0; i < 5; i++)
      {
        if (name == "smith.spark" + std::to_string(i + 1))
        {
          ends.at(i) = end;
        }
      }
    }
  }

  for (End &end : ends)
  {
    end.direction = glm::normalize(end.direction);
    //The strands spread from one point. Whatever is furthest from there is a tip, and then the next one beside it
    glm::vec3 root = end.middle - end.direction * 0.75f;
    std::vector<std::pair<float, glm::vec3>> strands;
    std::vector<std::pair<float, glm::vec3>> metal;
    for (const DuneGeometry::Vertex &vertex : geometries.at(2).vertices)
    {
      float away = glm::length(vertex.position - end.middle);
      int material = (int)(vertex.material + 0.5f);
      if (material == COPPER && away < 1.2f)
      {
        strands.push_back(std::make_pair(-glm::length(vertex.position - root), vertex.position));
      }
      if ((material == PLATE || material == EDGE || material == BOLT) && away < 6.5f && glm::dot(vertex.normal, end.middle - vertex.position) > 0.3f * away)
      {
        metal.push_back(std::make_pair(away, vertex.position));
      }
    }
    std::sort(strands.begin(), strands.end(), [](const std::pair<float, glm::vec3> &_a, const std::pair<float, glm::vec3> &_b) { return _a.first < _b.first; });
    for (const std::pair<float, glm::vec3> &strand : strands)
    {
      bool isNew = strand.first < -0.55f && end.tips.size() < 8;
      for (const glm::vec3 &tip : end.tips)
      {
        isNew = isNew && glm::length(tip - strand.second) > 0.32f;
      }
      if (isNew == true)
      {
        end.tips.push_back(strand.second);
      }
    }
    if (end.tips.empty())
    {
      end.tips.push_back(end.middle);
    }
    std::sort(metal.begin(), metal.end(), [](const std::pair<float, glm::vec3> &_a, const std::pair<float, glm::vec3> &_b) { return _a.first < _b.first; });
    for (const std::pair<float, glm::vec3> &place : metal)
    {
      bool isNew = end.targets.size() < 6;
      for (const glm::vec3 &target : end.targets)
      {
        isNew = isNew && glm::length(target - place.second) > 0.5f;
      }
      if (isNew == true)
      {
        end.targets.push_back(place.second);
      }
    }
  }
}

void DuneHold::onTick()
{
  float step = camera.lock()->getStep();
  float view = camera.lock()->getView();
  if (loadingStep >= 0)
  {
    loadStep();
  }

  //First the Frame alone, then the hands that hold it, and at the end only sand
  bool isThere[3] = { view < 1.42f && camera.lock()->getTime() > 0.15f, view > 0.5f && view < 1.42f, view > 0.5f && view < 1.42f };
  for (int i = 0; i < 3; i++)
  {
    float target = 0.0f;
    if (isThere[i] == true && isReady[i] == true)
    {
      target = 1.0f;
    }
    float seconds = 2.7f;
    if (i == 0)
    {
      seconds = 2.1f;
    }
    gather[i] += glm::clamp(target - gather[i], -step / 2.6f, step / seconds);
    if (isSettling == true)
    {
      gather[i] = target;
      if (i == 0 && view < 1.42f)
      {
        gather[i] = 1.0f;
      }
    }
  }

  //It turns by itself, until somebody takes hold of it and it has to face forwards
  float forwards = std::round(turn / 6.2831853f) * 6.2831853f;
  if (view < 0.5f)
  {
    //Slower while its face shows, quicker past its back
    float wanted = 0.13f + 0.3f * (0.5f - 0.5f * std::cos(turn - 0.15f));
    turnSpeed += (wanted - turnSpeed) * (1.0f - std::exp(-1.2f * step));
    turn += turnSpeed * step;
  }
  else
  {
    turnSpeed = 0.0f;
    turn += (forwards - turn) * (1.0f - std::exp(-3.4f * step));
    if (isSettling == true)
    {
      turn = forwards;
    }
  }
  lights.lock()->setMiddle(camera.lock()->getShapePosition());

  //The air behind the Frame shines a little, so that something black stands out against it
  if (getSolid(1) > 0.1f)
  {
    arcs.lock()->addGlow(glm::vec3(getMatrix(1) * glm::vec4(0.5f, 0.6f, -18.0f, 1.0f)), camera.lock()->getShapeScale() * 27.0f, glm::vec3(0.015f, 0.023f, 0.037f) * getSolid(1), true);
  }
  isSettling = false;
}

glm::mat4 DuneHold::getMatrix(int _number)
{
  float time = camera.lock()->getTime();
  float hands = glm::clamp(camera.lock()->getView(), 0.0f, 1.0f);
  glm::mat4 matrix = glm::translate(glm::mat4(1.0f), camera.lock()->getShapePosition() + glm::vec3(0.0f, std::sin(time * 0.6f) * 0.025f, 0.0f));
  matrix = glm::rotate(matrix, camera.lock()->getShapeRoll(), glm::vec3(0.0f, 0.0f, 1.0f));
  matrix = glm::rotate(matrix, 0.13f - 0.12f * hands + 0.02f * std::sin(time * 0.43f), glm::vec3(1.0f, 0.0f, 0.0f));
  matrix = glm::rotate(matrix, camera.lock()->getShapeYaw() + 0.05f * std::sin(time * 0.29f) * hands, glm::vec3(0.0f, 1.0f, 0.0f));
  matrix = glm::scale(matrix, glm::vec3(camera.lock()->getShapeScale()));
  if (_number == 0)
  {
    //Around a point between the lenses and the ends of the temples
    glm::vec3 pivot = glm::vec3(0.0f, 0.0f, -5.5f);
    matrix = glm::translate(matrix, pivot * hands);
    matrix = glm::rotate(matrix, turn, glm::vec3(0.0f, 1.0f, 0.0f));
    return glm::translate(matrix, -pivot);
  }

  //The hands come in from the sides, and breathe a little once they are there
  float side = 1.0f;
  if (_number == 1)
  {
    side = -1.0f;
  }
  float away = 1.0f - glm::smoothstep(0.0f, 0.95f, gather[_number]);
  matrix = glm::translate(matrix, glm::vec3(side * away * 9.0f, -away * 3.0f, 0.0f));
  glm::vec3 hinge = glm::vec3(side * 6.9f, 1.1f, -0.6f);
  matrix = glm::translate(matrix, hinge);
  if (hasFrame == true && _number == 2)
  {
    //The smith's fingers were fitted to a plain Frame. The real one has its hinges further back, so he moves by a few millimetres.
    //The magus was fitted to the real one
    glm::vec3 grip = glm::vec3(side * 6.6f, 0.95f, -1.5f) - hinge;
    glm::vec3 shift = glm::vec3(0.003f, -0.118f, -0.416f);
    glm::vec3 turning = glm::vec3(-0.0452f, -0.0233f, -0.0344f);
    matrix = glm::translate(matrix, grip + shift);
    matrix = glm::rotate(matrix, glm::length(turning), glm::normalize(turning));
    matrix = glm::translate(matrix, -grip);
  }
  matrix = glm::rotate(matrix, 0.012f * std::sin(time * 0.7f + side), glm::vec3(0.0f, 0.0f, 1.0f));
  return glm::translate(matrix, -hinge);
}

std::vector<DuneGeometry::Grain> DuneHold::getGrains(int _number, int _count)
{
  return geometries.at(_number).getGrains(_count, 4242u + _number);
}

float DuneHold::getGather(int _number)
{
  return gather[_number];
}

float DuneHold::getSolid(int _number)
{
  return glm::smoothstep(0.62f, 1.0f, gather[_number]);
}

void DuneHold::onShadowDisplay()
{
  //On slow chips the shadows follow two or three frames behind
  shadowFrame++;
  if (shadowFrame % exposure.lock()->getShadowPause() != 0)
  {
    return;
  }
  glDisable(GL_CULL_FACE);
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.5f, 3.0f);
  for (int pass = 0; pass < 2; pass++)
  {
    if (pass == 0)
    {
      lights.lock()->startFlameShadow(depthShader.lock());
    }
    else
    {
      lights.lock()->startMoonShadow(depthShader.lock());
    }
    for (int i = 0; i < 3; i++)
    {
      if (getSolid(i) > 0.45f)
      {
        depthShader.lock()->setMat4("model", getMatrix(i));
        solids.at(i)->draw();
      }
    }
  }
  glDisable(GL_POLYGON_OFFSET_FILL);
  glEnable(GL_CULL_FACE);
  lights.lock()->finishShadow();
}

void DuneHold::drawModel(int _number, bool _isLens)
{
  float solid = getSolid(_number);
  if (solid <= 0.0f)
  {
    return;
  }
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  glm::mat4 matrix = getMatrix(_number);
  solidShader.lock()->useShader();
  lights.lock()->use(solidShader.lock());
  solidShader.lock()->setMat4("projection", cameraContext->getProjection());
  solidShader.lock()->setMat4("view", cameraContext->getView());
  solidShader.lock()->setMat4("model", matrix);
  solidShader.lock()->setVec3("viewPos", camera.lock()->getPosition());
  solidShader.lock()->setFloat("solid", solid);
  solidShader.lock()->setFloat("held", glm::clamp(camera.lock()->getView(), 0.0f, 1.0f));
  solidShader.lock()->setFloat("size", camera.lock()->getShapeScale());
  solidShader.lock()->setFloat("time", camera.lock()->getTime());
  solidShader.lock()->setInt("detail", exposure.lock()->getDetail());
  solidShader.lock()->setBool("hasSkin", hasSkin);
  solidShader.lock()->setBool("hasCloth", hasCloth);
  solidShader.lock()->setBool("hasMetal", hasMetal);
  const std::string SAMPLERS[9] = { "skinColor", "skinNormal", "skinShade", "clothColor", "clothNormal", "clothShade", "metalColor", "metalNormal", "metalShade" };
  for (int i = 0; i < 9; i++)
  {
    solidShader.lock()->setInt(SAMPLERS[i], 4 + i);
    glActiveTexture(GL_TEXTURE4 + i);
    glBindTexture(GL_TEXTURE_2D, textures.at(i));
  }
  glActiveTexture(GL_TEXTURE0);
  if (_isLens == true)
  {
    solids.at(_number)->drawLenses();
  }
  else
  {
    solids.at(_number)->draw();
  }
  glUseProgram(0);
}

void DuneHold::onDisplay()
{
  glDisable(GL_CULL_FACE);
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  for (int i = 0; i < 3; i++)
  {
    if (getSolid(i) < 1.0f)
    {
      drawModel(i, false);
      continue;
    }

    //First only how far away everything is, so that the costly light is worked out once for each pixel
    depthShader.lock()->useShader();
    depthShader.lock()->setBool("isRound", false);
    depthShader.lock()->setMat4("lightView", cameraContext->getProjection() * cameraContext->getView());
    depthShader.lock()->setMat4("model", getMatrix(i));
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(0.6f, 2.0f);
    solids.at(i)->draw();
    glDisable(GL_POLYGON_OFFSET_FILL);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthMask(GL_FALSE);
    glDepthFunc(GL_LEQUAL);
    drawModel(i, false);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
  }
  glEnable(GL_CULL_FACE);
}

void DuneHold::drawLenses()
{
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  drawModel(0, true);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
}

void DuneHold::settle()
{
  isSettling = true;
}

void DuneLenses::onInitialise(std::shared_ptr<DuneHold> _hold)
{
  hold = _hold;
}

void DuneLenses::onDisplay()
{
  hold.lock()->drawLenses();
}

#ifdef __EMSCRIPTEN__
//The page calls this when the files of the hands are there, or when it's clear that they won't come
extern "C" EMSCRIPTEN_KEEPALIVE void duneHands()
{
  if (!DuneHold::pageHold.expired())
  {
    DuneHold::pageHold.lock()->loadHands();
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE int duneHasHands()
{
  return !DuneHold::pageHold.expired() && DuneHold::pageHold.lock()->getHasHands();
}
#endif

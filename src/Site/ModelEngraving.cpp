#include "ModelEngraving.h"
#include "ModelCamera.h"
#include "ModelShadowMap.h"
#include "ModelShape.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

void ModelEngraving::onInitialise(std::shared_ptr<ModelShape> _shape, std::shared_ptr<ModelCamera> _camera)
{
  core = getCore();
  shape = _shape;
  camera = _camera;
  surfaceShader = core.lock()->getResources()->load<olivera::ShaderProgram>("modelSurfaceShader");
  groundShader = core.lock()->getResources()->load<olivera::ShaderProgram>("modelGroundShader");
  edgeShader = core.lock()->getResources()->load<olivera::ShaderProgram>("modelEdgeShader");
  depthShader = core.lock()->getResources()->load<olivera::ShaderProgram>("modelDepthShader");

  sunMap = std::make_shared<ModelShadowMap>(1536);
  skyMap = std::make_shared<ModelShadowMap>(1536);
  comparedSampler = ModelShadowMap::createSampler(true);
  plainSampler = ModelShadowMap::createSampler(false);

  //The ground has no points of its own, but OpenGL wants something bound
  glGenVertexArrays(1, &groundVAO);

  toSun = glm::vec3(0.0f, 0.0f, 1.0f);
  paper = glm::vec3(231, 230, 222) / 255.0f;
  ink = glm::vec3(19, 18, 15) / 255.0f;
  isWire = false;
  isSkyDrawn = false;
  lastPicture = glm::mat4(0.0f);
  stillFrames = 0;
  isSleeping = false;
}

void ModelEngraving::onTick()
{
  //The sun stands over your left shoulder and walks with you
  glm::vec3 towardsYou = glm::normalize(glm::cross(camera.lock()->getRight(), glm::vec3(0.0f, 0.0f, 1.0f)));
  toSun = glm::normalize(camera.lock()->getRight() * -0.62f + towardsYou * 0.50f + glm::vec3(0.0f, 0.0f, 0.86f));

  //When nothing moves the last picture stays on the page, and the graphics chip can rest
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  glm::mat4 picture = cameraContext->getProjection() * cameraContext->getView();
  stillFrames++;
  if (picture != lastPicture)
  {
    stillFrames = 0;
  }
  lastPicture = picture;
#ifdef __EMSCRIPTEN__
  isSleeping = false;
  if (stillFrames > 2)
  {
    isSleeping = true;
    emscripten_pause_main_loop();
  }
#endif
}

void ModelEngraving::wake()
{
  stillFrames = 0;
#ifdef __EMSCRIPTEN__
  if (isSleeping == true)
  {
    isSleeping = false;
    emscripten_resume_main_loop();
  }
#endif
}

void ModelEngraving::onShadowDisplay()
{
  if (shape.lock()->getTriangles() == 0 || isWire == true)
  {
    return;
  }

  float reach = glm::length(glm::vec2(shape.lock()->getRadius(), shape.lock()->getHalfHeight())) * 1.404f;
  depthShader.lock()->useShader();
  sunMap->start(toSun, reach);
  depthShader.lock()->setMat4("lightView", sunMap->getLightView());
  shape.lock()->drawSurface();
  sunMap->finish();

  //The sky never moves, so it is enough to look down from it once
  if (isSkyDrawn != true)
  {
    skyMap->start(glm::vec3(0.0f, 0.0f, 1.0f), reach);
    depthShader.lock()->setMat4("lightView", skyMap->getLightView());
    shape.lock()->drawSurface();
    skyMap->finish();
    isSkyDrawn = true;
  }
  glUseProgram(0);
}

void ModelEngraving::onDisplay()
{
#ifdef __EMSCRIPTEN__
  //The paper of the page shows through
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
#else
  glClearColor(paper.r, paper.g, paper.b, 1.0f);
#endif
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
  if (shape.lock()->getTriangles() == 0)
  {
    return;
  }

  sunMap->bind(0, comparedSampler);
  skyMap->bind(1, comparedSampler);
  sunMap->bind(2, plainSampler);

  drawSurface();
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  drawGround();
  drawEdges();
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);

  for (int i = 0; i < 3; i++)
  {
    glActiveTexture(GL_TEXTURE0 + i);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindSampler(i, 0);
  }
  glActiveTexture(GL_TEXTURE0);
  glUseProgram(0);
}

void ModelEngraving::setUniforms(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();

  //Lines are closer together on a small picture
  float lineSpace = 3.3f;
  if (camera.lock()->getPageWidth() < 500.0f)
  {
    lineSpace = 2.9f;
  }

  _shader->useShader();
  _shader->setMat4("projection", cameraContext->getProjection());
  _shader->setMat4("view", cameraContext->getView());
  _shader->setVec3("viewPos", camera.lock()->getEntity()->getComponent<olivera::Transform>()->getPosition());
  _shader->setVec3("viewFront", camera.lock()->getFront());
  _shader->setVec3("viewRight", camera.lock()->getRight());
  _shader->setVec3("viewUp", camera.lock()->getUp());
  _shader->setVec2("screenSize", glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()));
  _shader->setFloat("pixelSize", camera.lock()->getPixelSize());
  _shader->setFloat("pixelRatio", core.lock()->getPixelRatio());
  _shader->setFloat("lineSpace", lineSpace);
  _shader->setFloat("wobbleSize", std::pow(camera.lock()->getZoom(), -0.8f));
  _shader->setFloat("groundHeight", -shape.lock()->getHalfHeight());
  _shader->setBool("isWire", isWire);
  _shader->setVec3("paper", paper);
  _shader->setVec3("ink", ink);
  _shader->setVec3("toSun", toSun);
  _shader->setMat4("sunView", sunMap->getLightView());
  _shader->setMat4("skyView", skyMap->getLightView());
  _shader->setInt("sunMap", 0);
  _shader->setInt("skyMap", 1);
  _shader->setInt("sunDepth", 2);
}

void ModelEngraving::drawSurface()
{
  setUniforms(surfaceShader.lock());
  surfaceShader.lock()->setBool("isGround", false);

  //A little further away, so that the edges lie on top
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.0f, 1.0f);
  shape.lock()->drawSurface();
  glDisable(GL_POLYGON_OFFSET_FILL);
}

void ModelEngraving::drawGround()
{
  if (isWire == true || camera.lock()->getPitch() < 0.02f)
  {
    return;
  }
  setUniforms(groundShader.lock());
  groundShader.lock()->setBool("isGround", true);
  glBindVertexArray(groundVAO);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
}

void ModelEngraving::drawEdges()
{
  setUniforms(edgeShader.lock());
  shape.lock()->drawEdges();
}

void ModelEngraving::setIsWire(bool _isWire)
{
  isWire = _isWire;
}

bool ModelEngraving::getIsWire()
{
  return isWire;
}

void ModelEngraving::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

std::shared_ptr<ModelShape> ModelEngraving::getShape()
{
  return shape.lock();
}

#include "WizardWorld.h"
#include "WizardCamera.h"
#include "WizardCostume.h"
#include "WizardDisplay.h"
#include "WizardLand.h"
#include "WizardLayout.h"
#include "WizardMesh.h"
#include "WizardShape.h"
#include "WizardSpell.h"
#include <olivera/ShadowsFBO.h>

#include <algorithm>
#include <cmath>

void WizardWorld::onInitialise(std::shared_ptr<WizardCamera> _camera, std::shared_ptr<WizardSpell> _spell)
{
  core = getCore();
  camera = _camera;
  spell = _spell;
  layout = _camera->getLayout();
  costume = std::make_shared<WizardCostume>();
  land = std::make_shared<WizardLand>();

  engravingShader = core.lock()->getResources()->load<olivera::ShaderProgram>("wizardEngravingShader");
  outlineShader = core.lock()->getResources()->load<olivera::ShaderProgram>("wizardOutlineShader");
  skyShader = core.lock()->getResources()->load<olivera::ShaderProgram>("wizardSkyShader");
  moonShader = core.lock()->getResources()->load<olivera::ShaderProgram>("wizardMoonShader");
  depthShader = core.lock()->getResources()->load<olivera::ShaderProgram>("depthShader");
  square = core.lock()->getResources()->load<olivera::VertexArray>("PostProcessingSquare");

  version = 0;
  part = 0;
  isMoonMapOld = true;
  isMagicMapOld = true;
  moonLight = 1.0f;
  moonDirection = glm::normalize(glm::vec3(0.62f, 0.62f, 0.55f));
  makeMoonMap();
}

void WizardWorld::makeMoonMap()
{
  glGenFramebuffers(1, &FBO);
  glGenTextures(1, &moonMap);
  glBindTexture(GL_TEXTURE_2D, moonMap);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, MOON_RESOLUTION, MOON_RESOLUTION, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, moonMap, 0);
  GLenum drawBuffer = GL_NONE;
  glDrawBuffers(1, &drawBuffer);
  glReadBuffer(GL_NONE);
#ifndef __EMSCRIPTEN__
  //A page would wait for the graphics chip, only to hear that all is well
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
  {
    std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << std::endl;
  }
#endif
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
}

bool WizardWorld::build()
{
  part++;
  if (part == 1)
  {
    version = camera.lock()->getVersion();
    landShape = std::make_shared<WizardShape>();
    thingsShape = std::make_shared<WizardShape>();
    land->build(layout, landShape, thingsShape);
    return false;
  }
  if (part == 2)
  {
    costume->build(layout, thingsShape);
    return false;
  }
  if (part == 3)
  {
    landMesh = landShape->build();
    return false;
  }
  thingsMesh = thingsShape->build();
  landShape = nullptr;
  thingsShape = nullptr;
  part = 0;
  isMoonMapOld = true;
  isMagicMapOld = true;

  //From the costume to behind the tower
  float half = layout->width * 0.5f / layout->unit;
  glm::vec3 center = glm::vec3(half * 0.35f, layout->eye.y - 1.0f, -8.0f);
  float reach = half * 1.6f + 5.0f;
  moonMatrix = glm::ortho(-reach, reach, -reach, reach, 1.0f, 60.0f) * glm::lookAt(center + moonDirection * 30.0f, center, glm::vec3(0.0f, 1.0f, 0.0f));
  return true;
}

void WizardWorld::onTick()
{
  if (version != camera.lock()->getVersion())
  {
    while (!build())
    {
    }
  }

  //The moon steps back while something brighter is about
  float wanted = 1.0f;
  if (spell.lock()->getLightStrength() > 0.6f)
  {
    wanted = 0.44f;
  }
  moonLight += (wanted - moonLight) * (1.0f - std::exp(-6.0f * std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f)));
  if (camera.lock()->getIsCalm() == true)
  {
    moonLight = wanted;
  }

  magicPosition = layout->toDepth(spell.lock()->getLightPlace(), spell.lock()->getLightDepth());
}

void WizardWorld::onShadowDisplay()
{
  if (isMoonMapOld == true)
  {
    drawMoonMap();
    isMoonMapOld = false;
  }
  if (isMagicMapOld == true || glm::distance(magicPosition, drawnMagicPosition) > 0.001f)
  {
    drawMagicMap();
    drawnMagicPosition = magicPosition;
    isMagicMapOld = false;
  }
}

void WizardWorld::drawMoonMap()
{
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glViewport(0, 0, MOON_RESOLUTION, MOON_RESOLUTION);
  glClear(GL_DEPTH_BUFFER_BIT);
  moonShader.lock()->useShader();
  moonShader.lock()->setMat4("moonMatrix", moonMatrix);
  landMesh->draw();
  thingsMesh->draw();
  glUseProgram(0);
}

void WizardWorld::drawMagicMap()
{
  std::shared_ptr<olivera::ShadowsFBO> shadows = core.lock()->getShadowFBO();
  shadows->createCubemapTransformationMatrices(magicPosition);
  depthShader.lock()->useShader();
  depthShader.lock()->setVec3("lightPos", magicPosition);
  depthShader.lock()->setFloat("far_plane", shadows->getFarPlane());
  depthShader.lock()->setMat4("model", glm::mat4(1.0f));
  shadows->bindFBO(core.lock()->getResources(), "depthShader");
#ifdef __EMSCRIPTEN__
  for (unsigned int i = 0; i < 6; i++)
  {
    shadows->bindFace(i);
    depthShader.lock()->setMat4("shadowMatrix", shadows->getShadowTransform(i));
    thingsMesh->draw();
  }
#else
  thingsMesh->draw();
#endif
  glUseProgram(0);
}

void WizardWorld::setCamera(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  _shader->useShader();
  _shader->setMat4("projection", camera.lock()->getCurrentContext()->getProjection());
  _shader->setMat4("view", camera.lock()->getCurrentContext()->getView());
  _shader->setFloat("pixelRatio", core.lock()->getPixelRatio());
  _shader->setVec3("paper", spell.lock()->getPaper());
  _shader->setVec3("ink", spell.lock()->getInk());
}

void WizardWorld::drawSky()
{
  std::shared_ptr<olivera::ShaderProgram> shader = skyShader.lock();
  setCamera(shader);

  //What is endlessly far away goes along with the camera
  glm::vec3 moved = camera.lock()->getPosition() - layout->eye;
  shader->setVec2("shift", glm::vec2(moved.x, -moved.y) * layout->unit);
  shader->setVec2("size", glm::vec2(layout->width, layout->height));
  shader->setFloat("scale", layout->size);
  shader->setFloat("horizon", layout->horizon);
  shader->setVec3("moon", glm::vec3(layout->moon, layout->moonRadius));
  shader->setVec3("rune", glm::vec3(layout->rune, layout->runeRadius));
  shader->setFloat("hush", spell.lock()->getHush());

  glm::vec2 place = layout->toPixels(magicPosition, camera.lock()->getPosition());
  shader->setVec4("magic", glm::vec4(place, spell.lock()->getLightReach(), spell.lock()->getLightStrength()));

  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  glBindVertexArray(square.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, square.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glEnable(GL_CULL_FACE);
  glDepthMask(GL_TRUE);
}

void WizardWorld::onDisplay()
{
  drawSky();

  setCamera(outlineShader.lock());
  outlineShader.lock()->setVec2("lineSize", glm::vec2(3.0f) / glm::vec2(layout->width, layout->height));

  //Everything a little bigger and only its back, so that just the edges stick out
  glCullFace(GL_FRONT);
  landMesh->draw();
  thingsMesh->draw();
  glCullFace(GL_BACK);

  std::shared_ptr<olivera::ShaderProgram> shader = engravingShader.lock();
  setCamera(shader);
  shader->setVec3("viewPos", camera.lock()->getPosition());
  shader->setVec3("moonDirection", moonDirection);
  shader->setMat4("moonMatrix", moonMatrix);
  shader->setFloat("moonLight", moonLight);
  shader->setVec3("lightPos", magicPosition);
  shader->setFloat("lightStrength", spell.lock()->getLightStrength());
  shader->setFloat("lightReach", 1.7f * spell.lock()->getLightReach() / layout->unit * (WizardLayout::DISTANCE - magicPosition.z) / WizardLayout::DISTANCE);
  shader->setFloat("far_plane", core.lock()->getShadowFBO()->getFarPlane());
  shader->setFloat("unit", layout->unit);
  shader->setVec2("frameSize", layout->frameSize);
  shader->setInt("display", 13);
  shader->setInt("moonMap", 14);
  shader->setInt("depthMap", 15);

  glActiveTexture(GL_TEXTURE0 + 13);
  glBindTexture(GL_TEXTURE_2D, spell.lock()->getDisplay()->getTexture());
  glActiveTexture(GL_TEXTURE0 + 14);
  glBindTexture(GL_TEXTURE_2D, moonMap);
  glActiveTexture(GL_TEXTURE0 + 15);
  glBindTexture(GL_TEXTURE_CUBE_MAP, core.lock()->getShadowFBO()->getDepthCubemap());

  landMesh->draw();
  thingsMesh->draw();

  //WebGL doesn't like to draw into a shadow map that is still in reach of a shader
  glActiveTexture(GL_TEXTURE0 + 14);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0 + 15);
  glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
  glActiveTexture(GL_TEXTURE0);
  glUseProgram(0);
}

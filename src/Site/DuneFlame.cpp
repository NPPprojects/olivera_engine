#include "DuneFlame.h"
#include "DuneCamera.h"
#include "DuneLights.h"
#include "DuneWind.h"

#include <cmath>

void DuneFlame::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneLights> _lights)
{
  transform = getEntity()->getComponent<olivera::Transform>();
  shader = getCore()->getResources()->load<olivera::ShaderProgram>("duneFlameShader");
  mesh = getCore()->getResources()->load<olivera::VertexArray>("square");
  camera = _camera;
  wind = _wind;
  lights = _lights;
  lean = 0.12f;
  leanSpeed = 0.0f;
  light = 1.0f;
}

void DuneFlame::onTick()
{
  float step = camera.lock()->getStep();
  float time = camera.lock()->getTime();

  //The flame bends with the wind and swings back like something light on a string
  glm::vec2 pointer = wind.lock()->getPointer();
  float near = std::exp(-glm::dot(pointer - glm::vec2(0.0f, -0.5f), pointer - glm::vec2(0.0f, -0.5f)) * 3.0f);
  float target = wind.lock()->getWind().x * 0.11f + wind.lock()->getPush().x * near * 0.22f;
  leanSpeed += ((target - lean) * 38.0f - leanSpeed * 7.0f) * step;
  lean = glm::clamp(lean + leanSpeed * step, -0.9f, 0.9f);

  light = 0.94f + 0.05f * std::sin(time * 7.3f) + 0.04f * std::sin(time * 11.9f + 1.7f) + 0.05f * std::sin(time * 3.1f + 0.6f);
  light *= 1.0f - 0.25f * std::abs(lean);
  lights.lock()->setFlame(getLightPosition(), getLight());
}

glm::vec3 DuneFlame::getLightPosition()
{
  float scale = camera.lock()->getFlameScale();
  return transform.lock()->getPosition() + glm::vec3(lean * 0.35f, 0.52f, 0.0f) * scale;
}

float DuneFlame::getLight()
{
  return light * camera.lock()->getFlameScale();
}

void DuneFlame::onDisplay()
{
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();

  shader.lock()->useShader();
  shader.lock()->setMat4("projection", cameraContext->getProjection());
  shader.lock()->setMat4("view", cameraContext->getView());
  shader.lock()->setVec3("position", transform.lock()->getPosition());
  shader.lock()->setFloat("size", camera.lock()->getFlameScale());
  shader.lock()->setFloat("lean", lean);
  shader.lock()->setFloat("light", light);
  shader.lock()->setFloat("time", camera.lock()->getTime());
  shader.lock()->setFloat("fade", camera.lock()->getFade());

  //Light adds up, whatever is behind it
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  glDepthMask(GL_FALSE);
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(mesh.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, mesh.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glEnable(GL_DEPTH_TEST);
  glDepthMask(GL_TRUE);
  glDisable(GL_BLEND);
  glUseProgram(0);
}

#include "RoomWithin.h"
#include "GymLamp.h"
#include <olivera/ShadowsFBO.h>

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

void RoomWithin::onInitialise(std::string _model, std::string _shader, std::string _outlineShader, std::shared_ptr<olivera::Entity> _light)
{
  core = getCore();
  cameraContext = core.lock()->getCameraList()->getCurrentCamera();
  model = core.lock()->getResources()->load<olivera::Model>(_model);
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_shader);
  outlineShader = core.lock()->getResources()->load<olivera::ShaderProgram>(_outlineShader);
  light = _light;

  shader.lock()->useShader();
  shader.lock()->setInt("depthMap", 15); // where Mesh::draw binds the shadow cubemap
}

void RoomWithin::onTick()
{
  isTerminal = true;
}

void RoomWithin::onDisplay()
{
  float pixelRatio = 1.0f;
#ifdef __EMSCRIPTEN__
  pixelRatio = std::min(emscripten_get_device_pixel_ratio(), 2.0);
#endif

  shader.lock()->useShader();
  shader.lock()->setVec3("lightPos", light.lock()->getComponent<olivera::Transform>()->getPosition());
  shader.lock()->setFloat("ambientLight", light.lock()->getComponent<GymLamp>()->getAmbient());
  shader.lock()->setVec3("viewPos", glm::vec3(0.0f, 0.0f, 5.0f)); // pictures don't change when you walk past them
  shader.lock()->setFloat("far_plane", core.lock()->getShadowFBO()->getFarPlane());
  shader.lock()->setFloat("pixelRatio", pixelRatio);
  shader.lock()->setBool("isTerminal", isTerminal);

  outlineShader.lock()->useShader();
  outlineShader.lock()->setVec2("lineSize", glm::vec2(2.4f * pixelRatio) / glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()));

  if (isTerminal == true)
  {
    outlineShader.lock()->setVec2("lineSize", glm::vec2(1.6f, 1.4f) / glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) * 6.0f * pixelRatio / 4.0f);
  }

  //From the smallest room to the biggest. Each has a hole in its wall where the one before shows
  for (int i = DEPTH; i > 0; i--)
  {
    float size = std::pow(0.329877f, i);
    drawRoom(size);
    if (i < 4)
    {
      drawOutlines(size);
    }
    glClear(GL_DEPTH_BUFFER_BIT);
  }

  //The MeshRenderer draws the room itself, after this
  drawOutlines(0.0f);
  shader.lock()->useShader();
  shader.lock()->setFloat("pictureSize", 0.0f);
  isTerminal = false;
  shader.lock()->setVec3("viewPos", glm::vec3(glm::inverse(cameraContext.lock()->getView())[3]));
}

void RoomWithin::drawRoom(float _size)
{
  shader.lock()->useShader();
  shader.lock()->setMat4("projection", cameraContext.lock()->getProjection());
  shader.lock()->setMat4("view", cameraContext.lock()->getView());
  shader.lock()->setMat4("model", glm::mat4(1.0f));
  shader.lock()->setFloat("pictureSize", _size);
  model.lock()->draw(shader.lock(), core.lock()->getShadowFBO()->getDepthCubemap());
}

void RoomWithin::drawOutlines(float _size)
{
  outlineShader.lock()->useShader();
  outlineShader.lock()->setMat4("projection", cameraContext.lock()->getProjection());
  outlineShader.lock()->setMat4("view", cameraContext.lock()->getView());
  outlineShader.lock()->setFloat("pictureSize", _size);

  //Everything a little bigger and only its back, so that just the edges stick out
  glCullFace(GL_FRONT);
  model.lock()->draw();
  glCullFace(GL_BACK);
}

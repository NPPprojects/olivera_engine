#include "Terminal.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

std::weak_ptr<Terminal> Terminal::current;

void Terminal::onInitialise(std::shared_ptr<olivera::CurrentCamera> _camera, std::string _shader, std::string _characters)
{
  core = getCore();
  camera = _camera;
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_shader);
  characters = core.lock()->getResources()->load<olivera::Texture>(_characters);
  divider = 0.6f;
  direction = 0.0f;
}

void Terminal::onTick()
{
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_Q)
    {
      direction = -1.0f;
    }
    if (key == SDL_SCANCODE_E)
    {
      direction = 1.0f;
    }
  }
  for (int key : core.lock()->getKeyboard()->getKeyReleased())
  {
    if (key == SDL_SCANCODE_Q || key == SDL_SCANCODE_E)
    {
      direction = 0.0f;
    }
  }
  setDivider(divider + direction * 0.6f * std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f));

  float pixelRatio = 1.0f;
#ifdef __EMSCRIPTEN__
  pixelRatio = std::min(emscripten_get_device_pixel_ratio(), 2.0);
#endif

  //A whole number of characters, each drawn from 4 by 8 pixels
  int width = core.lock()->getScreenWidth();
  int height = core.lock()->getScreenHeight();
  int columns = std::max(1.0f, std::round(width / (6.0f * pixelRatio)));
  int rows = std::max(1.0f, std::round(height / (12.0f * pixelRatio)));
  camera->getFrameBuffer()->resize(columns * 4, rows * 8);

  int left = std::round(divider * width);
  camera->setViewport(glm::vec4(left, 0, width - left, height));

  shader.lock()->useShader();
  shader.lock()->setInt("screenTexture", 0);
  shader.lock()->setInt("characters", 1);
  shader.lock()->setVec2("grid", glm::vec2(columns, rows));
  shader.lock()->setVec2("cellSize", glm::vec2((float)width / columns, (float)height / rows));
  glUseProgram(0);

  glActiveTexture(GL_TEXTURE0 + 1);
  glBindTexture(GL_TEXTURE_2D, characters.lock()->getId());
  glActiveTexture(GL_TEXTURE0);
}

float Terminal::getDivider()
{
  return divider;
}

void Terminal::setDivider(float _divider)
{
  divider = glm::clamp(_divider, 0.0f, 1.0f);
}

#ifdef __EMSCRIPTEN__
//The page has the handle to drag
extern "C" EMSCRIPTEN_KEEPALIVE float getDivider()
{
  if (Terminal::current.expired())
  {
    return 1.0f;
  }
  return Terminal::current.lock()->getDivider();
}

extern "C" EMSCRIPTEN_KEEPALIVE void setDivider(float _divider)
{
  if (!Terminal::current.expired())
  {
    Terminal::current.lock()->setDivider(_divider);
  }
}
#endif

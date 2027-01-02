#include "TextScreen.h"
#include "Core.h"
#include "CurrentCamera.h"
#include "PostProcessing.h"
#include "ResourceManager.h"
#include "ShaderProgram.h"
#include "Texture.h"

#include <algorithm>
#include <cmath>

namespace olivera
{
  void TextScreen::onInitialise(std::shared_ptr<CurrentCamera> _camera, std::string _shader, std::string _characters)
  {
    core = getCore();
    camera = _camera;
    shader = core.lock()->getResources()->load<ShaderProgram>(_shader);
    camera->getFrameBuffer()->addTexture(core.lock()->getResources()->load<Texture>(_characters));
    characterSize = glm::vec2(6.0f, 12.0f);
    background = glm::vec3(0.0f);
    dark = glm::vec3(0.35f);
    light = glm::vec3(1.0f);
    edge = glm::vec3(1.0f);
    divider = 0.0f;
    area = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
    tint = 0.0f;
    gapMiddle = glm::vec2(0.5f);
    gapRadius = 0.0f;
    gapHeat = 0.0f;
  }

  void TextScreen::onTick()
  {
    float pixelRatio = core.lock()->getPixelRatio();
    int width = core.lock()->getScreenWidth();
    int height = core.lock()->getScreenHeight();

    //A whole number of characters, each drawn from 4 by 8 pixels
    int columns = std::max(1.0f, std::round(width / (characterSize.x * pixelRatio)));
    int rows = std::max(1.0f, std::round(height / (characterSize.y * pixelRatio)));
    camera->getFrameBuffer()->resize(columns * 4, rows * 8);

    int right = std::round((area.x + area.z) * width);
    int left = std::min((int)std::round(std::max(divider, area.x) * width), right);
    int bottom = std::round(area.y * height);
    int top = std::round((area.y + area.w) * height);
    camera->setViewport(glm::vec4(left, bottom, right - left, top - bottom));
    if (neighbour != nullptr)
    {
      //Whole characters, and one more in case of rounding. The neighbour also shows through a gap in the text
      float from = std::max(0.0f, std::floor((float)left / width * columns) - 1.0f) / columns;
      camera->setPart(glm::vec4(from, 0.0f, left < width ? 1.0f - from : 0.0f, 1.0f));
      neighbour->setPart(glm::vec4(0.0f, 0.0f, gapRadius > 0.0f ? 1.0f : (float)left / width, 1.0f));
    }

    shader.lock()->useShader();
    shader.lock()->setInt("screenTexture", 0);
    shader.lock()->setInt("characters", 1);
    shader.lock()->setVec2("grid", glm::vec2(columns, rows));
    glm::vec4 picture = core.lock()->getPictureArea();
    shader.lock()->setVec2("corner", glm::vec2(picture.x, picture.y));
    shader.lock()->setVec2("cellSize", glm::vec2(picture.z / columns, picture.w / rows));
    shader.lock()->setVec3("backgroundColor", background);
    shader.lock()->setVec3("darkColor", dark);
    shader.lock()->setVec3("lightColor", light);
    shader.lock()->setVec3("edgeColor", edge);
    shader.lock()->setFloat("tint", tint);
    shader.lock()->setVec3("gap", glm::vec3(gapMiddle * glm::vec2(picture.z, picture.w) + glm::vec2(picture.x, picture.y), gapRadius * pixelRatio));
    shader.lock()->setFloat("gapHeat", gapHeat);
    glUseProgram(0);
  }

  void TextScreen::setCharacterSize(glm::vec2 _characterSize)
  {
    characterSize = _characterSize;
  }

  void TextScreen::setColors(glm::vec3 _background, glm::vec3 _dark, glm::vec3 _light, glm::vec3 _edge)
  {
    background = _background;
    dark = _dark;
    light = _light;
    edge = _edge;
  }

  float TextScreen::getDivider()
  {
    return divider;
  }

  void TextScreen::setDivider(float _divider)
  {
    divider = glm::clamp(_divider, 0.0f, 1.0f);
  }

  void TextScreen::setTint(float _tint)
  {
    tint = _tint;
  }

  void TextScreen::setGap(glm::vec2 _middle, float _radius, float _heat)
  {
    gapMiddle = _middle;
    gapRadius = _radius;
    gapHeat = _heat;
  }

  void TextScreen::setNeighbour(std::shared_ptr<CurrentCamera> _neighbour)
  {
    neighbour = _neighbour;
  }

  void TextScreen::setArea(glm::vec4 _area)
  {
    area = _area;
  }

}

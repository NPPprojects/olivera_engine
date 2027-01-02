#include "SkySigns.h"
#include "SkyView.h"

#include <GL/glew.h>

#include <algorithm>
#include <cmath>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<SkySigns> SkySigns::pageSigns;

void SkySigns::onInitialise(std::shared_ptr<SkyView> _view, std::string _shader)
{
  core = getCore();
  view = _view;
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_shader);
  words.resize(COUNT);

  glGenVertexArrays(1, &VAO);
  glGenBuffers(1, &VBO);
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(4 * sizeof(float)));
  glEnableVertexAttribArray(1);
  glBindVertexArray(0);

  //Without a page there are no words
  const unsigned char NOTHING[4] = { 0, 0, 0, 0 };
  glGenTextures(1, &picture);
  setPicture(NOTHING, 1, 1);
}

void SkySigns::setPicture(const unsigned char* _data, int _width, int _height)
{
  pictureSize = glm::vec2(_width, _height);
  glBindTexture(GL_TEXTURE_2D, picture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, _width, _height, 0, GL_RGBA, GL_UNSIGNED_BYTE, _data);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}

void SkySigns::setWord(int _word, glm::vec4 _area, float _width, float _below)
{
  words.at(_word).area = _area;
  words.at(_word).width = _width;
  words.at(_word).below = _below;
}

void SkySigns::addVertex(glm::vec2 _position, glm::vec2 _inside, int _shape, float _first, float _second, bool _isPaper)
{
  bufferData.push_back(_position.x);
  bufferData.push_back(_position.y);
  bufferData.push_back(_inside.x);
  bufferData.push_back(_inside.y);
  bufferData.push_back(_shape);
  bufferData.push_back(_first);
  bufferData.push_back(_second);
  bufferData.push_back((float)_isPaper);
}

void SkySigns::addQuad(glm::vec2 _minimum, glm::vec2 _maximum, glm::vec4 _inside, int _shape, float _first, float _second, bool _isPaper)
{
  const glm::vec2 CORNERS[6] = { glm::vec2(0, 0), glm::vec2(1, 0), glm::vec2(1, 1), glm::vec2(0, 0), glm::vec2(1, 1), glm::vec2(0, 1) };
  for (int i = 0; i < 6; i++)
  {
    addVertex(glm::mix(_minimum, _maximum, CORNERS[i]), glm::mix(glm::vec2(_inside.x, _inside.y), glm::vec2(_inside.z, _inside.w), CORNERS[i]), _shape, _first, _second, _isPaper);
  }
}

void SkySigns::addBox(glm::vec2 _minimum, glm::vec2 _maximum, bool _isPaper)
{
  addQuad(_minimum, _maximum, glm::vec4(0.0f), SOLID, 0.0f, 0.0f, _isPaper);
}

void SkySigns::addStroke(glm::vec2 _from, glm::vec2 _to, float _width, bool _isPaper)
{
  //Along and across the stroke, with room for its soft edge
  glm::vec2 along = glm::normalize(_to - _from);
  glm::vec2 across = glm::vec2(-along.y, along.x);
  float length = glm::length(_to - _from) * 0.5f;
  glm::vec2 half = glm::vec2(length + 1.0f, _width * 0.5f + 1.0f);
  glm::vec2 middle = (_from + _to) * 0.5f;

  const glm::vec2 CORNERS[6] = { glm::vec2(-1, -1), glm::vec2(1, -1), glm::vec2(1, 1), glm::vec2(-1, -1), glm::vec2(1, 1), glm::vec2(-1, 1) };
  for (int i = 0; i < 6; i++)
  {
    glm::vec2 inside = CORNERS[i] * half;
    addVertex(middle + along * inside.x + across * inside.y, inside, STROKE, length, _width * 0.5f, _isPaper);
  }
}

void SkySigns::addRing(glm::vec2 _center, float _radius, float _width, bool _isPaper)
{
  float half = _radius + _width * 0.5f + 1.0f;
  addQuad(_center - half, _center + half, glm::vec4(-half, -half, half, half), RING, _radius, _width * 0.5f, _isPaper);
}

void SkySigns::addTriangle(glm::vec2 _first, glm::vec2 _second, glm::vec2 _third, bool _isPaper)
{
  addVertex(_first, glm::vec2(0.0f), SOLID, 0.0f, 0.0f, _isPaper);
  addVertex(_second, glm::vec2(0.0f), SOLID, 0.0f, 0.0f, _isPaper);
  addVertex(_third, glm::vec2(0.0f), SOLID, 0.0f, 0.0f, _isPaper);
}

void SkySigns::addWord(int _word, glm::vec2 _position, bool _isPaper)
{
  addWordFrom(_word, _position - glm::vec2(words.at(_word).width * 0.5f, 0.0f), _isPaper);
}

void SkySigns::addWordFrom(int _word, glm::vec2 _position, bool _isPaper)
{
  //Letters are sharpest when their pixels are those of the screen
  float pixelRatio = core.lock()->getPixelRatio();
  glm::vec4 area = words.at(_word).area;
  glm::vec2 size = glm::vec2(area.z, area.w) / pixelRatio;
  float side = (size.x - words.at(_word).width) * 0.5f;
  glm::vec2 corner = glm::round((_position + glm::vec2(-side, words.at(_word).below - size.y)) * pixelRatio) / pixelRatio;
  glm::vec4 inside = glm::vec4(area.x, area.y, area.x + area.z, area.y + area.w) / glm::vec4(pictureSize, pictureSize);

  if (_word >= GROUND && _word < TRUENORTH)
  {
    addQuad(corner, corner + size, inside, RIM, 0.0f, 0.0f, !_isPaper);
  }
  addQuad(corner, corner + size, inside, LETTERS, 0.0f, 0.0f, _isPaper);
}

float SkySigns::getNumberWidth(int _first, int _number, int _digits)
{
  std::string text = std::to_string(_number);
  text.insert(0, std::max(0, _digits - (int)text.size()), '0');
  float width = words.at(_first + 10).width;
  for (int i = 0; i < text.size(); i++)
  {
    width += words.at(_first + text.at(i) - '0').width;
  }
  return width;
}

void SkySigns::addNumber(int _first, int _number, int _digits, glm::vec2 _position, bool _isPaper)
{
  std::string text = std::to_string(_number);
  text.insert(0, std::max(0, _digits - (int)text.size()), '0');
  _position.x -= getNumberWidth(_first, _number, _digits) * 0.5f;
  for (int i = 0; i < text.size(); i++)
  {
    int word = _first + text.at(i) - '0';
    addWordFrom(word, _position, _isPaper);
    _position.x += words.at(word).width;
  }
  addWordFrom(_first + 10, _position, _isPaper);
}

void SkySigns::addPlate(glm::vec2 &_position, glm::vec2 _size)
{
  //Stay inside the picture
  glm::vec2 half = _size * 0.5f;
  _position.x = glm::clamp(_position.x, half.x + 8.0f, view.lock()->getSize().x - half.x - 8.0f);
  addBox(_position - half - 4.0f, _position + half + 4.0f, false);
  addBox(_position - half, _position + half, true);
}

void SkySigns::addGroundLetters()
{
  std::shared_ptr<SkyView> sky = view.lock();
  for (int i = 0; i < 8; i++)
  {
    glm::vec3 seen = sky->getFrame() * SkyView::getDirection(glm::radians(i * 45.0f), glm::radians(-3.1f));
    if (seen.z > 0.5f)
    {
      addWord(GROUND + i, sky->getCenter() + glm::vec2(seen.x, -seen.y) * sky->getFocalLength() / seen.z, true);
    }
  }
}

void SkySigns::addReticle()
{
  std::shared_ptr<SkyView> sky = view.lock();
  glm::vec2 center = sky->getSpot();
  float closed = sky->getClosed();
  float radius = sky->getRadius() * (1.0f - 0.16f * closed);
  bool isLocked = sky->getIsLocked();
  //What stands under it has to stay in the picture, which is low on a phone on its side
  float lowest = sky->getSize().y - 24.0f;

  float width = 1.5f;
  if (isLocked == true)
  {
    width = 3.0f;
  }
  addRing(center, radius, 9.0f, false);
  addRing(center, radius, width, true);
  if (closed > 0.02f)
  {
    addRing(center, radius + 15.0f - 6.0f * closed, 5.0f, false);
    addRing(center, radius + 15.0f - 6.0f * closed, 1.5f, true);
  }

  //First the ink around the marks, then the marks
  for (int i = 0; i < 2; i++)
  {
    float markWidth = 6.0f - 4.5f * i;
    for (int j = 0; j < 4; j++)
    {
      glm::vec2 way = glm::round(glm::vec2(std::cos(j * 1.5708f), std::sin(j * 1.5708f)));
      addStroke(center + way * (radius - 2.0f - 12.0f * closed), center + way * (radius - 15.0f - 12.0f * closed), markWidth, i == 1);
    }
    if (!isLocked)
    {
      addStroke(center - glm::vec2(5.0f, 0.0f), center + glm::vec2(5.0f, 0.0f), markWidth, i == 1);
      addStroke(center - glm::vec2(0.0f, 5.0f), center + glm::vec2(0.0f, 5.0f), markWidth, i == 1);
    }
  }

  if (isLocked == true)
  {
    glm::vec2 position = glm::vec2(center.x, std::min(center.y + sky->getRadius() + 38.0f, lowest));
    if (words.at(FOUND).width > 0.0f)
    {
      addPlate(position, glm::vec2(words.at(FOUND).width + 20.0f, 32.0f));
    }
    addWord(FOUND, position + glm::vec2(0.0f, 6.5f), false);
    return;
  }

  //The arrow around the reticle, and how far it is
  glm::vec2 along = sky->getArrow() * glm::vec2(1.0f, -1.0f);
  glm::vec2 across = glm::vec2(-along.y, along.x);
  for (int i = 0; i < 2; i++)
  {
    float rim = 5.0f - 5.0f * i;
    glm::vec2 tip = center + along * (radius + 37.0f + rim * 1.7f);
    glm::vec2 notch = center + along * (radius + 15.0f - rim);
    glm::vec2 back = center + along * (radius + 9.0f - rim);
    glm::vec2 wing = across * (17.0f + rim * 1.4f);
    addTriangle(tip, back + wing, notch, i == 1);
    addTriangle(tip, notch, back - wing, i == 1);
  }
  int degrees = std::round(glm::degrees(sky->getApart()));
  glm::vec2 position = center + along * (radius + 41.0f) + along * glm::vec2(32.0f, 21.0f);

  //A phone on its side has no room for it above or below the arrow, so there it gives way to the side
  float kept = glm::clamp(position.y, sky->getStrip() + 32.0f, lowest);
  float aside = 2.5f * std::abs(position.y - kept);
  if (along.x < 0.0f)
  {
    aside = -aside;
  }
  position = glm::vec2(position.x + aside, kept);
  if (words.at(DISTANCE).width > 0.0f)
  {
    addPlate(position, glm::vec2(getNumberWidth(DISTANCE, degrees, 1) + 20.0f, 35.0f));
  }
  addNumber(DISTANCE, degrees, 1, position + glm::vec2(0.0f, 7.5f), false);

  if (!sky->getIsTouched() && words.at(DRAG).width > 0.0f)
  {
    glm::vec2 below = glm::vec2(center.x, std::min(center.y + radius + 42.0f, lowest));
    addPlate(below, glm::vec2(words.at(DRAG).width + 20.0f, 32.0f));
    addWord(DRAG, below + glm::vec2(0.0f, 6.5f), false);
  }
}

void SkySigns::addCompass()
{
  std::shared_ptr<SkyView> sky = view.lock();
  float width = sky->getSize().x;
  float height = sky->getStrip();
  float half = height * 0.5f;
  float middle = width * 0.5f;
  float perDegree = glm::radians(sky->getFocalLength()) * 0.82f;
  addBox(glm::vec2(0.0f), glm::vec2(width, height), true);
  addBox(glm::vec2(0.0f, half - 0.5f), glm::vec2(width, half + 0.5f), false);

  //One row from true north, and one from magnetic north
  for (int i = 0; i < 2; i++)
  {
    float heading = glm::degrees(sky->getYaw()) - DECLINATION * i;
    float top = half * i;
    float span = middle / perDegree + 4.0f;
    for (int degree = std::ceil(heading - span); degree < heading + span; degree++)
    {
      int mark = ((degree % 360) + 360) % 360;
      float x = middle + (degree - heading) * perDegree;
      if (mark % 2 == 0)
      {
        float length = 4.0f;
        if (mark % 10 == 0)
        {
          length = 7.0f;
        }
        addStroke(glm::vec2(x, top), glm::vec2(x, top + length), 1.0f, false);
      }

      //Not under the number in the middle
      if (std::abs(x - middle) > 40.0f && mark % 45 == 0)
      {
        addWord(POINT + mark / 45, glm::vec2(x, top + half - 4.0f), false);
      }
      else if (std::abs(x - middle) > 40.0f && mark % 30 == 0)
      {
        addWord(NUMBER + mark / 30, glm::vec2(x, top + half - 4.0f), false);
      }
    }
  }

  float names = words.at(MAGNETICNORTH).width + 20.0f;
  if (words.at(MAGNETICNORTH).width > 0.0f)
  {
    addBox(glm::vec2(0.0f), glm::vec2(names, half - 0.5f), true);
    addBox(glm::vec2(0.0f, half + 0.5f), glm::vec2(names, height), true);
    addBox(glm::vec2(names, 0.0f), glm::vec2(names + 1.0f, height), false);
  }
  addWordFrom(TRUENORTH, glm::vec2(10.0f, half - 7.0f), false);
  addWordFrom(MAGNETICNORTH, glm::vec2(10.0f, height - 7.0f), false);

  addBox(glm::vec2(middle - 25.0f, 0.0f), glm::vec2(middle + 25.0f, height), false);
  addBox(glm::vec2(middle - 25.0f, half - 0.5f), glm::vec2(middle + 25.0f, half + 0.5f), true);
  for (int i = 0; i < 2; i++)
  {
    int heading = std::round(glm::degrees(sky->getYaw()) - DECLINATION * i);
    addNumber(HEADING, ((heading % 360) + 360) % 360, 3, glm::vec2(middle + 2.0f, half * (i + 1) - 7.0f), true);
  }
  addBox(glm::vec2(0.0f, height), glm::vec2(width, height + 1.5f), false);
  addTriangle(glm::vec2(middle - 9.0f, height), glm::vec2(middle + 9.0f, height), glm::vec2(middle, height + 10.0f), false);
}

void SkySigns::draw()
{
  glBindVertexArray(VAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, bufferData.size() * sizeof(float), &bufferData.at(0), GL_STREAM_DRAW);

  shader.lock()->useShader();
  shader.lock()->setInt("words", 0);
  shader.lock()->setVec2("size", view.lock()->getSize());
  shader.lock()->setFloat("pixelRatio", core.lock()->getPixelRatio());
  shader.lock()->setVec3("paper", view.lock()->getPaper());
  shader.lock()->setVec3("ink", view.lock()->getInk());
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, picture);
  glDrawArrays(GL_TRIANGLES, 0, bufferData.size() / 8);
  glBindVertexArray(0);
  glUseProgram(0);
}

void SkySigns::onDisplay()
{
  bufferData.clear();
  addGroundLetters();
  addReticle();
  addCompass();

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
  draw();
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void skyWords(const unsigned char* _data, int _width, int _height)
{
  SkySigns::pageSigns.lock()->setPicture(_data, _width, _height);
}

extern "C" EMSCRIPTEN_KEEPALIVE void skyWord(int _word, float _x, float _y, float _areaWidth, float _areaHeight, float _width, float _below)
{
  SkySigns::pageSigns.lock()->setWord(_word, glm::vec4(_x, _y, _areaWidth, _areaHeight), _width, _below);
}
#endif

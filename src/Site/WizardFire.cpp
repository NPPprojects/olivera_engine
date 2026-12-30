#include "WizardFire.h"
#include "WizardCamera.h"
#include "WizardCostume.h"
#include "WizardInk.h"
#include "WizardLayout.h"
#include "WizardRune.h"
#include "WizardSpell.h"

#include <algorithm>
#include <cmath>

void WizardFire::onInitialise(std::shared_ptr<WizardCamera> _camera, std::shared_ptr<WizardSpell> _spell, std::string _shader)
{
  camera = _camera;
  spell = _spell;
  shader = getCore()->getResources()->load<olivera::ShaderProgram>(_shader);
  layout = _camera->getLayout();
  ink = std::make_shared<WizardInk>(layout);
}

void WizardFire::onDisplay()
{
  std::shared_ptr<WizardSpell> magic = spell.lock();
  float since = magic->getSince();
  float time = magic->getTime();
  bool isCalm = magic->getIsCalm();
  if (isCalm == true)
  {
    time = 0.0f;
  }

  ink->setDepth(-60.0f);
  drawStars();
  finish(false);

  ink->setDepth(WizardCostume::STAFF_DEPTH);
  drawEmber(layout->orb, 12.5f * layout->size, magic->getCharge(), time);
  finish(false);

  if (magic->getState() == WizardSpell::FLYING && isCalm == false)
  {
    float share = glm::clamp(since / WizardSpell::FLIGHT, 0.0f, 1.0f);
    float radius = 27.0f * layout->size;
    if (layout->isTall == true)
    {
      radius = 16.0f;
    }

    //The tail reaches back towards the staff
    ink->setDepth(magic->getLightDepth());
    ink->setSlope(magic->getLightPlace(), -WizardInk::turn(magic->getDirection()), 0.016f);
    drawFireball(magic->getLightPlace(), magic->getDirection(), radius * glm::mix(0.62f, 1.15f, WizardLayout::smooth(0.0f, 0.3f, share)), time);
    finish(false);
  }
  if (magic->getState() == WizardSpell::RECHARGING && (since < WizardSpell::BURST || isCalm == true))
  {
    float share = since / WizardSpell::BURST;
    if (isCalm == true)
    {
      share = 0.3f;
    }
    float radius = 158.0f * layout->size;
    if (layout->isTall == true)
    {
      radius = 88.0f;
    }
    ink->setDepth(WizardSpell::TARGET_DEPTH);
    drawBurst(layout->target, radius, share);
    finish(false);
  }

  //The rune and what is drawn over it are on the window itself
  ink->setDepth(0.0f);
  if (magic->getHush() > 0.5f)
  {
    drawGuide();
  }
  drawStrokes();
  finish(true);

  if (magic->getState() == WizardSpell::FIZZLED)
  {
    float share = glm::clamp(since / 1.7f, 0.0f, 1.0f);
    if (isCalm == true)
    {
      share = 0.42f;
    }
    float radius = 74.0f * layout->size;
    if (layout->isTall == true)
    {
      radius = 44.0f;
    }
    ink->setDepth(WizardCostume::STAFF_DEPTH + 0.3f);
    drawFizzle(layout->orb, radius, share);
    finish(false);
  }
}

void WizardFire::finish(bool _isInFront)
{
  shader.lock()->useShader();
  shader.lock()->setMat4("projection", camera.lock()->getCurrentContext()->getProjection());
  shader.lock()->setMat4("view", camera.lock()->getCurrentContext()->getView());
  shader.lock()->setVec3("paper", spell.lock()->getPaper());
  shader.lock()->setVec3("ink", spell.lock()->getInk());

  //Later strokes cover earlier ones, whatever their depth
  glDepthMask(GL_FALSE);
  glDisable(GL_CULL_FACE);
  if (_isInFront == true)
  {
    glDisable(GL_DEPTH_TEST);
  }
  ink->draw();
  ink->clear();
  glEnable(GL_DEPTH_TEST);
  glEnable(GL_CULL_FACE);
  glDepthMask(GL_TRUE);
  glUseProgram(0);
}

void WizardFire::drawStars()
{
  int count = 62;
  if (layout->isTall == true)
  {
    count = 26;
  }
  ink->setIsPaper(true);
  for (int i = 0; i < count; i++)
  {
    glm::vec2 center = glm::vec2(WizardLayout::hash(i, 71.0f) * layout->width, WizardLayout::hash(i, 72.0f) * layout->horizon * 0.86f);
    float radius = 1.7f + std::pow(WizardLayout::hash(i, 73.0f), 3.0f) * 4.6f;
    if (glm::distance(center, layout->moon) < layout->moonRadius * 2.2f)
    {
      continue;
    }
    std::vector<glm::vec2> points = { center };
    for (int k = 0; k <= 8; k++)
    {
      float reach = radius * 1.9f;
      if (k % 4 == 2)
      {
        reach = radius * 1.25f;
      }
      if (k % 2 == 1)
      {
        reach = radius * 0.42f;
      }
      points.push_back(center + reach * WizardInk::turn(k * 0.7853982f));
    }
    ink->drawFan(points);
  }
}

void WizardFire::drawEmber(glm::vec2 _center, float _radius, float _charge, float _time)
{
  ink->setIsPaper(true);
  ink->drawDisc(_center, _radius);
  ink->setIsPaper(false);
  ink->drawArc(_center, _radius, 0.0f, 6.2831853f, 1.5f);

  //Empty it is dark, and it fills with light from the bottom
  for (float y = -_radius + 1.2f; y < _radius * (1.0f - 2.0f * _charge); y += 2.4f)
  {
    float half = std::sqrt(std::max(_radius * _radius - y * y, 0.0f));
    ink->drawLine({ _center + glm::vec2(-half, y), _center + glm::vec2(half, y) }, 1.0f);
  }
  if (_charge > 0.4f)
  {
    for (int i = 0; i < 3; i++)
    {
      ink->drawBrush(spiral(_center, _radius * 0.82f, _time * 1.6f + i * 2.0943951f, 0.6f, 30), _radius * 0.2f);
    }
  }
  if (_charge >= 1.0f)
  {
    for (int i = 0; i < 14; i++)
    {
      glm::vec2 away = WizardInk::turn(i / 14.0f * 6.2831853f + 0.1f);
      float from = _radius * (1.28f + 0.1f * std::sin(_time * 5.0f + i * 2.4f));
      float length = _radius * 0.42f;
      if (i % 2 == 1)
      {
        length = _radius * 0.22f;
      }
      ink->setIsPaper(true);
      ink->drawBrush({ _center + away * (from - 1.0f), _center + away * (from + length * 0.5f), _center + away * (from + length + 1.0f) }, 4.0f);
      ink->setIsPaper(false);
      ink->drawBrush({ _center + away * from, _center + away * (from + length * 0.5f), _center + away * (from + length) }, 1.9f);
    }
  }
}

void WizardFire::drawGuide()
{
  std::vector<glm::vec2> path = WizardRune::spread(spell.lock()->getRunePath(), std::round(layout->runeRadius * 1.15f));
  int count = path.size();
  glm::vec2 start = path.at(0);
  glm::vec2 end = path.at(count - 1);

  ink->setIsPaper(false);
  for (int i = 1; i < count - 2; i++)
  {
    ink->drawDisc(path.at(i), 1.55f);
  }
  ink->drawDisc(start, 5.5f);
  ink->drawArc(start, 9.0f, 0.0f, 6.2831853f, 1.2f);
  ink->drawFan({ end + glm::vec2(0.0f, 3.5f), end + glm::vec2(-6.0f, 7.0f), end + glm::vec2(0.0f, -5.0f), end + glm::vec2(6.0f, 7.0f) });

  //Which way round
  int i = 0;
  while (i < count - 2 && glm::distance(path.at(i), start) <= layout->runeRadius * 0.62f)
  {
    i++;
  }
  glm::vec2 ahead = path.at(i + 1) - path.at(i);
  float angle = std::atan2(ahead.y, ahead.x);
  ink->drawFan({ path.at(i) + 8.0f * WizardInk::turn(angle), path.at(i) + 7.0f * WizardInk::turn(angle + 2.5f), path.at(i) + 7.0f * WizardInk::turn(angle + 3.78f) });
}

void WizardFire::drawStrokes()
{
  std::shared_ptr<WizardSpell> magic = spell.lock();
  float since = magic->getSince();
  float gone = 0.0f;
  float drop = 0.0f;
  if (magic->getState() == WizardSpell::GATHERING)
  {
    gone = WizardLayout::smooth(0.0f, 1.0f, since / WizardSpell::GATHER);
  }
  if (magic->getState() == WizardSpell::FIZZLED)
  {
    drop = since;
  }
  if (drop > 1.1f || (magic->getIsCalm() == true && (gone > 0.0f || drop > 0.0f)))
  {
    return;
  }

  std::vector<std::vector<glm::vec2>> lines;
  for (const std::vector<glm::vec2>& stroke : magic->getStrokes())
  {
    std::vector<glm::vec2> line;
    int count = stroke.size();
    for (int i = 0; i < count; i++)
    {
      //Into the staff, or falling apart
      float share = std::pow(glm::clamp(gone * 1.9f - (float)i / count * 0.9f, 0.0f, 1.0f), 1.6f);
      glm::vec2 point = glm::mix(stroke.at(i), layout->orb, share);
      point.x += std::sin(share * 6.0f) * 22.0f * layout->size * (1.0f - share);
      point.y += drop * drop * 95.0f * (0.5f + WizardLayout::hash(i / 4, 2.0f)) + drop * 6.0f * std::sin((float)i);
      line.push_back(point);
    }
    if (count == 1)
    {
      line.push_back(line.at(0) + glm::vec2(0.1f, 0.0f));
    }
    lines.push_back(line);
  }

  if (drop > 0.0f)
  {
    //In pieces that get smaller
    ink->setIsPaper(false);
    float width = 3.4f * (1.0f - drop / 1.1f) + 0.6f;
    for (const std::vector<glm::vec2>& line : lines)
    {
      for (int i = 0; i + 1 < (int)line.size(); i++)
      {
        float share = 1.0f / (1.0f + drop * 2.2f);
        ink->drawLine({ line.at(i), glm::mix(line.at(i), line.at(i + 1), share) }, width);
      }
    }
    return;
  }

  for (int layer = 0; layer < 2; layer++)
  {
    float width = 3.8f;
    if (layer == 0)
    {
      width = 9.8f;
      if (gone > 0.3f)
      {
        continue;
      }
    }
    ink->setIsPaper(layer == 0);
    for (const std::vector<glm::vec2>& line : lines)
    {
      ink->drawLine(line, width);
      ink->drawDisc(line.front(), width * 0.5f);
      ink->drawDisc(line.back(), width * 0.5f);
    }
  }
  ink->setIsPaper(false);
}

std::vector<glm::vec2> WizardFire::trail(glm::vec2 _from, float _direction, float _length, float _curl, float _wave, int _steps)
{
  std::vector<glm::vec2> points = { _from };
  for (int i = 1; i <= _steps; i++)
  {
    float along = (float)i / _steps;
    float angle = _direction + _curl * along * along + std::sin(_wave + along * 5.0f) * 0.34f * along;
    points.push_back(points.back() + WizardInk::turn(angle) * _length / (float)_steps);
  }
  return points;
}

std::vector<glm::vec2> WizardFire::spiral(glm::vec2 _center, float _radius, float _angle, float _turns, int _steps)
{
  std::vector<glm::vec2> points;
  for (int i = 0; i <= _steps; i++)
  {
    float along = (float)i / _steps;
    points.push_back(_center + _radius * std::pow(1.0f - along, 0.9f) * WizardInk::turn(_angle + along * _turns * 6.2831853f));
  }
  return points;
}

void WizardFire::drawTongue(glm::vec2 _from, float _direction, float _length, float _width, float _curl, float _wave)
{
  std::vector<glm::vec2> line = trail(_from, _direction, _length, _curl, _wave, 14);
  std::vector<glm::vec2> left;
  std::vector<glm::vec2> right;
  for (int i = 0; i < (int)line.size(); i++)
  {
    float along = (float)i / (line.size() - 1);
    float width = _width * std::pow(1.0f - along, 0.75f) * (0.72f + 0.6f * std::sin(std::min(1.0f, along * 1.7f) * 3.1415927f));
    glm::vec2 side = WizardInk::getSide(line, i) * width;
    left.push_back(line.at(i) + side);
    right.push_back(line.at(i) - side);
  }

  ink->setIsPaper(true);
  ink->drawStrip(left, right);
  ink->setIsPaper(false);
  ink->drawLine(left, 1.5f);
  ink->drawLine(right, 1.5f);
  ink->drawLine({ left.front(), right.front() }, 1.5f);
  ink->drawBrush(std::vector<glm::vec2>(line.begin() + 1, line.begin() + 11), std::min(2.6f, _width * 0.3f));
  if (_width > 5.0f)
  {
    std::vector<glm::vec2> above;
    std::vector<glm::vec2> below;
    for (int i = 1; i < 9; i++)
    {
      above.push_back(glm::mix(line.at(i), left.at(i), 0.52f));
      below.push_back(glm::mix(line.at(i), right.at(i), 0.60f));
    }
    ink->drawLine(above, 1.0f);
    ink->drawLine(below, 1.0f);
  }
}

void WizardFire::drawLick(glm::vec2 _center, float _angle, float _radius, float _length, float _width, float _lean, int _index, float _time)
{
  float beat = std::floor(_time * 14.0f);
  drawTongue(_center + WizardInk::turn(_angle) * _radius * 0.6f, _angle + _lean, _radius * _length * (0.82f + 0.32f * WizardLayout::hash(_index, beat)), _radius * _width, _lean * 0.9f + 0.3f * std::sin(_time * 9.0f + _index * 2.0f), _time * 13.0f + _index * 1.7f);
}

void WizardFire::drawFireball(glm::vec2 _center, float _direction, float _radius, float _time)
{
  float beat = std::floor(_time * 14.0f);
  float back = _direction + 3.1415927f;
  glm::vec2 behind = WizardInk::turn(back);
  glm::vec2 side = glm::vec2(-behind.y, behind.x);

  //Sparks in its trail
  ink->setIsPaper(false);
  for (int i = 0; i < 26; i++)
  {
    float distance = _radius * (1.7f + WizardLayout::hash(i, beat) * 5.6f);
    float across = (WizardLayout::hash(i, beat + 9.0f) - 0.5f) * _radius * (0.7f + distance / _radius * 0.34f);
    glm::vec2 place = _center + behind * distance + side * across + glm::vec2(0.0f, distance * 0.05f);
    if (i % 5 == 0)
    {
      ink->drawArc(place, 1.4f + WizardLayout::hash(i, 0.0f) * 1.6f, 0.0f, 6.2831853f, 1.1f);
    }
    else
    {
      ink->drawBrush(trail(place, back + across * 0.012f, 3.0f + WizardLayout::hash(i, 3.0f) * 11.0f * _radius / 26.0f, 0.3f, i, 5), 1.9f);
    }
  }

  //Every flame bends towards the tail
  const float tail[9][3] = { { 1.5f, 2.2f, 0.2f }, { -1.5f, 2.3f, 0.2f }, { 1.1f, 3.4f, 0.26f }, { -1.1f, 3.1f, 0.26f }, { 0.72f, 4.6f, 0.3f }, { -0.7f, 4.3f, 0.3f }, { 0.36f, 5.6f, 0.33f }, { -0.32f, 6.0f, 0.33f }, { 0.04f, 5.0f, 0.38f } };
  for (int i = 0; i < 9; i++)
  {
    drawLick(_center, back + tail[i][0], _radius, tail[i][1], tail[i][2], -tail[i][0] * 0.66f, i, _time);
  }
  for (int i = 0; i < 9; i++)
  {
    float away = 1.9f - i * 0.22f;
    if (i % 2 == 0)
    {
      away = -away;
    }
    float angle = _direction + away;
    float bend = std::atan2(std::sin(back - angle), std::cos(back - angle)) * 0.8f;
    drawLick(_center, angle, _radius, 0.8f + 0.25f * WizardLayout::hash(i, 6.0f), 0.17f, bend, i + 20, _time);
  }
  drawFlare(_center, _radius * 1.2f, 15, 0.2f, 0.056f, back, std::fmod(beat, 5.0f), true);

  //The white middle: strokes that curl into it
  for (int i = 0; i < 9; i++)
  {
    float angle = _time * 5.0f + i * 0.6981317f;
    if (i % 3 == 0)
    {
      std::vector<glm::vec2> line = spiral(_center, _radius * 0.84f * 0.8f, angle, 0.62f, 24);
      ink->drawBrush(std::vector<glm::vec2>(line.begin(), line.begin() + 22), _radius * 0.084f);
    }
    else
    {
      std::vector<glm::vec2> line = spiral(_center, _radius * 0.84f * 0.76f, angle, 0.55f, 24);
      ink->drawBrush(std::vector<glm::vec2>(line.begin(), line.begin() + 9), _radius * 0.063f);
    }
  }
}

void WizardFire::drawFlare(glm::vec2 _center, float _radius, int _count, float _deep, float _lean, float _back, float _seed, bool _isBare)
{
  float inner = _radius * (1.0f - _deep);
  std::vector<glm::vec2> outline;
  std::vector<std::vector<glm::vec2>> strokes;

  for (int i = 0; i < _count; i++)
  {
    //From one valley over the tip to the next
    float low = (i - 0.5f + (WizardLayout::hash(i, _seed + 1.0f) - 0.5f) * 0.4f) / _count * 6.2831853f;
    float high = (i + 0.5f + (WizardLayout::hash((i + 1) % _count, _seed + 1.0f) - 0.5f) * 0.4f) / _count * 6.2831853f;
    glm::vec2 from = _center + inner * (0.9f + 0.2f * WizardLayout::hash(i, _seed + 2.0f)) * WizardInk::turn(low);
    glm::vec2 to = _center + inner * (0.9f + 0.2f * WizardLayout::hash((i + 1) % _count, _seed + 2.0f)) * WizardInk::turn(high);

    float angle = (float)i / _count * 6.2831853f;
    float reach = _radius * (0.62f + 0.56f * WizardLayout::hash(i, _seed));
    float bend = _lean * std::sin(angle * 4.0f + _seed);
    float corner = inner * 1.04f;
    if (_isBare == true)
    {
      reach = _radius * (0.9f + 0.25f * WizardLayout::hash(i, _seed));
      bend = _lean * std::atan2(std::sin(_back - angle), std::cos(_back - angle));
      corner = inner * 1.12f;
    }
    glm::vec2 tip = _center + reach * WizardInk::turn(angle + bend);
    float open = (high - low) * 0.5f;
    glm::vec2 before = _center + corner * WizardInk::turn(angle - open * 0.3f);
    glm::vec2 after = _center + corner * WizardInk::turn(angle + open * 0.3f);
    for (int k = 0; k < 7; k++)
    {
      float t = k / 7.0f;
      outline.push_back(glm::mix(glm::mix(from, before, t), glm::mix(before, tip, t), t));
    }
    for (int k = 0; k < 7; k++)
    {
      float t = k / 7.0f;
      outline.push_back(glm::mix(glm::mix(tip, after, t), glm::mix(after, to, t), t));
    }

    //Strokes inside the flame
    int lines = 0;
    if (_isBare == false)
    {
      if (_radius > 34.0f)
      {
        lines = 1;
      }
      if (_radius > 62.0f)
      {
        lines = 3;
      }
      if (_radius > 110.0f)
      {
        lines = 5;
      }
    }
    for (int k = 0; k < lines; k++)
    {
      float place = (k - (lines - 1) * 0.5f) * 0.29f + 0.02f;
      if (lines == 3)
      {
        place *= 1.3f;
      }
      glm::vec2 out = WizardInk::turn(angle + open * place);
      float length = (0.62f - std::abs(place) * 0.75f) * (0.7f + 0.5f * WizardLayout::hash(i * 3.0f + place * 9.0f, _seed));
      glm::vec2 foot = _center + out * inner * (0.86f + 0.1f * WizardLayout::hash(i, 3.0f));
      strokes.push_back({ foot, glm::mix(foot, tip, length * 0.5f) + out * _radius * 0.02f, glm::mix(foot, tip, length) });
    }
  }

  std::vector<glm::vec2> fan = { _center };
  fan.insert(fan.end(), outline.begin(), outline.end());
  fan.push_back(outline.at(0));
  ink->setIsPaper(true);
  ink->drawFan(fan);
  ink->setIsPaper(false);
  float width = 1.15f;
  if (_radius > 62.0f)
  {
    width = 1.5f;
  }
  ink->drawLoop(outline, width);
  for (const std::vector<glm::vec2>& stroke : strokes)
  {
    float thick = 1.2f;
    if (_radius > 110.0f)
    {
      thick = 1.7f;
    }
    ink->drawBrush(stroke, thick);
  }
}

void WizardFire::drawPuff(glm::vec2 _center, float _radius, float _angle, float _left, float _side)
{
  if (_left <= 0.03f || _radius < 1.5f)
  {
    return;
  }
  if (_left > 0.55f)
  {
    ink->setIsPaper(true);
    ink->drawDisc(_center, _radius);
  }
  ink->setIsPaper(false);
  ink->drawArc(_center, _radius, _angle, _angle + 5.4035394f * _left, 1.4f);
  ink->drawBrush(spiral(_center, _radius * 0.72f, _angle + 0.4f, _side * 1.15f * _left, 30), 2.2f);
  if (_radius > 7.0f)
  {
    for (int i = 1; i < 6; i++)
    {
      float inside = _radius - i * std::max(2.3f, _radius * 0.1f);
      if (inside < 2.0f)
      {
        break;
      }
      ink->drawArc(_center, inside, 0.15f + i * 0.13f, 0.15f + i * 0.13f + (1.5f - i * 0.13f) * _left, 1.0f);
    }
  }
}

void WizardFire::drawBurst(glm::vec2 _center, float _radius, float _time)
{
  float out = 1.0f - std::pow(1.0f - _time, 3.0f);
  float beat = std::floor(_time * 18.0f);
  float gone = WizardLayout::smooth(0.4f, 0.86f, _time);

  //Rays
  ink->setIsPaper(false);
  for (int i = 0; i < 64; i++)
  {
    glm::vec2 away = WizardInk::turn(i / 64.0f * 6.2831853f + (WizardLayout::hash(i, 0.0f) - 0.5f) * 0.05f);
    float from = _radius * (0.84f + 0.2f * WizardLayout::hash(i, 2.0f)) * glm::mix(0.55f, 1.22f, out);
    float length = 0.13f;
    float width = 1.7f;
    if (i % 4 == 0)
    {
      length = 0.34f;
      width = 2.6f;
    }
    length *= _radius * (0.5f + WizardLayout::hash(i, 5.0f)) * (1.0f - gone);
    if (length > 1.0f)
    {
      ink->drawBrush({ _center + away * from, _center + away * (from + length * 0.5f), _center + away * (from + length) }, width);
    }
  }

  //Smoke
  for (int i = 0; i < 21; i++)
  {
    float angle = i / 21.0f * 6.2831853f + 0.35f * WizardLayout::hash(i, 7.0f);
    float distance = _radius * (0.6f + 0.26f * WizardLayout::hash(i, 1.0f)) * out;
    glm::vec2 place = _center + WizardInk::turn(angle) * distance * glm::vec2(1.0f, 0.9f) - glm::vec2(0.0f, _radius * 0.5f * _time * _time);
    float size = _radius * (0.11f + 0.12f * WizardLayout::hash(i, 4.0f)) * WizardLayout::smooth(0.0f, 0.3f, _time) * (1.0f + 0.25f * _time);
    drawPuff(place, size, angle + 2.4f + _time, 1.0f - WizardLayout::smooth(0.55f + 0.25f * WizardLayout::hash(i, 8.0f), 0.98f, _time), (float)(i % 2) * 2.0f - 1.0f);
  }

  //Two stars of flame, one in the other, white in the middle
  float flame = WizardLayout::smooth(-0.08f, 0.15f, _time) * (1.0f - WizardLayout::smooth(0.4f, 0.66f, _time));
  if (flame > 0.04f)
  {
    for (int i = 0; i < 12; i++)
    {
      float angle = i / 12.0f * 6.2831853f + 0.5f * WizardLayout::hash(i, 21.0f);
      drawTongue(_center + WizardInk::turn(angle) * _radius * 0.3f * flame, angle, _radius * flame * (0.62f + 0.4f * WizardLayout::hash(i, 22.0f)), std::max(3.4f, _radius * 0.032f), (WizardLayout::hash(i, 23.0f) - 0.5f) * 1.6f, i * 2.0f + beat * 0.4f);
    }
    float flicker = std::fmod(std::floor(beat * 0.5f), 2.0f);
    drawFlare(_center, _radius * 0.98f * flame, 21, 0.52f, 0.09f, 0.0f, 2.0f + flicker, false);
    drawFlare(_center, _radius * 0.6f * flame, 14, 0.44f, 0.12f, 0.0f, 9.0f + flicker, false);
    for (int i = 0; i < 26; i++)
    {
      glm::vec2 away = WizardInk::turn(i / 26.0f * 6.2831853f + 0.12f * WizardLayout::hash(i, 31.0f));
      float length = 0.05f;
      if (i % 3 == 0)
      {
        length = 0.12f;
      }
      ink->drawBrush({ _center + away * _radius * 0.27f * flame, _center + away * _radius * (0.27f - length * 0.5f) * flame, _center + away * _radius * (0.27f - length) * flame }, 1.8f);
    }
  }

  //Sparks that fall
  for (int i = 0; i < 44; i++)
  {
    glm::vec2 away = WizardInk::turn(WizardLayout::hash(i, 11.0f) * 6.2831853f);
    glm::vec2 place = _center + away * _radius * (0.9f + WizardLayout::hash(i, 12.0f)) * out * 0.9f + glm::vec2(0.0f, _radius * 0.85f * _time * _time);
    float length = 9.0f * (1.0f - WizardLayout::smooth(0.45f, 1.0f, _time + WizardLayout::hash(i, 13.0f) * 0.2f));
    if (length > 0.8f && _time > 0.04f)
    {
      ink->drawBrush({ place, place - away * length * 0.5f - glm::vec2(0.0f, length * _time * 0.3f), place - away * length - glm::vec2(0.0f, length * _time) }, 2.3f);
    }
  }
}

void WizardFire::drawFizzle(glm::vec2 _center, float _radius, float _time)
{
  //A sad puff and one spark that gives up
  for (int i = 0; i < 9; i++)
  {
    float age = glm::clamp(_time * 1.5f - i * 0.055f, 0.0f, 1.0f);
    if (age <= 0.0f)
    {
      continue;
    }
    float up = std::pow(age, 0.7f) * (1.02f - i * 0.1f);
    float turned = -1.0f;
    if (i % 3 != 0)
    {
      turned = 1.0f;
    }
    glm::vec2 place = _center + _radius * glm::vec2(0.17f * std::sin(i * 2.1f + up * 3.0f) + 0.62f * up * up, 0.1f - 0.98f * up);
    drawPuff(place, _radius * (0.13f + 0.16f * up + 0.05f * WizardLayout::hash(i, 2.0f)) * WizardLayout::smooth(0.0f, 0.25f, age), i * 1.7f + age, 1.0f - WizardLayout::smooth(0.62f, 1.0f, _time + WizardLayout::hash(i, 5.0f) * 0.12f), turned);
  }

  ink->setIsPaper(false);
  if (_time < 0.75f)
  {
    float share = _time / 0.75f;
    glm::vec2 spark = _center + _radius * glm::vec2(0.75f * share, 2.2f * share * share - 0.5f * share);
    ink->drawBrush({ spark, spark + glm::vec2(-3.0f, -6.0f), spark + glm::vec2(-5.0f, -14.0f) }, 3.0f);
    for (int i = 0; i < 4; i++)
    {
      glm::vec2 away = WizardInk::turn(i * 1.5707963f + 0.6f);
      ink->drawBrush({ spark + away * 5.0f, spark + away * 7.0f, spark + away * 9.0f }, 1.7f);
    }
  }
}

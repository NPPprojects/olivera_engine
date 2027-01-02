#include "WizardLayout.h"

#include <algorithm>
#include <cmath>

const float WizardLayout::DISTANCE = 13.0f;
const float WizardLayout::TOWER_DEPTH = -15.0f;

void WizardLayout::setSize(float _width, float _height)
{
  width = _width;
  height = _height;
  isTall = width < 620.0f;
  //A phone shows all of the figure, smaller
  size = glm::clamp(width * 0.00164f, 0.46f, 0.66f);
  if (!isTall)
  {
    size = glm::clamp(width / 1000.0f, 0.74f, 1.0f);
  }
  unit = 100.0f * size;

  frameSize = glm::vec2(276.0f, 148.0f);
  if (isTall == true)
  {
    hand = glm::vec2(width * 0.40f, 75.0f + 310.0f * size);
    orb = hand + glm::vec2(25.0f, -248.0f) * size;
    runeRadius = std::min(54.0f, width * 0.146f);
    rune = glm::vec2(hand.x + 86.0f * size + runeRadius, 190.0f);
    frame = glm::vec2(std::round(std::min(hand.x + 40.0f * size, (width - frameSize.x) / 2.0f)), height - frameSize.y - 12.0f);
    tower = glm::vec2(width * 0.87f, 354.0f);
    towerSize = 0.52f;
    target = glm::vec2(width * 0.82f, 262.0f);
    moon = glm::vec2(width * 0.84f, 54.0f);
    moonRadius = 21.0f;
    burstRadius = 88.0f;
    horizon = height * 0.62f;
  }
  else
  {
    hand = glm::vec2(width * 0.30f, height * 0.555f);
    orb = hand + glm::vec2(25.0f, -250.0f) * size;
    runeRadius = 70.0f * glm::clamp(width / 1000.0f, 0.76f, 1.0f);
    rune = glm::vec2(width * 0.575f, height * 0.375f);
    frame = glm::vec2(std::round(hand.x + 40.0f * size), height - frameSize.y - 18.0f);
    tower = glm::vec2(width * 0.865f, height * 0.8f);
    towerSize = glm::clamp(width / 1000.0f, 0.72f, 1.0f);
    target = glm::vec2(width * 0.85f, height * 0.48f);
    moon = glm::vec2(width * 0.8f, height * 0.155f);
    moonRadius = 34.0f * size;
    burstRadius = 158.0f * size;
    horizon = height * 0.70f;
  }
  if (height < 460.0f)
  {
    //A phone on its side has no height: the wizard, the rune and the screen stand beside each other, and the tower looks out above the screen.
    //His back reaches as far to the left as his staff is high
    isTall = true;
    size = std::min(height * 0.00165f, width * 0.00105f);
    unit = 100.0f * size;
    hand = glm::vec2(std::max(width * 0.20f, 220.0f * size), height * 0.60f);
    orb = hand + glm::vec2(25.0f, -248.0f) * size;
    runeRadius = height * 0.18f;
    rune = glm::vec2(hand.x + 86.0f * size + runeRadius, height * 0.36f);
    frame = glm::vec2(std::round(width - frameSize.x - 12.0f), height - frameSize.y - 12.0f);
    if (rune.x + runeRadius > frame.x - 8.0f)
    {
      //No room beside the screen, so it goes above it. Its arrow is as high as the circle is wide
      runeRadius = std::min(runeRadius, (frame.y - 14.0f) / 3.0f);
      rune.y = 2.0f * runeRadius + 6.0f;
    }
    tower = glm::vec2(width * 0.86f, height * 0.42f);
    towerSize = height * 0.0017f;
    target = tower - glm::vec2(width * 0.02f, 100.0f * towerSize);
    moon = glm::vec2(width * 0.62f, height * 0.14f);
    moonRadius = 18.0f;
    burstRadius = height * 0.20f;
    horizon = height * 0.42f;
  }
  screen = frame + 10.0f;

  //The camera stands as high as the horizon, so the land gets flatter towards it
  eye = toWorld(glm::vec2(width * 0.5f, horizon));
  eye.z = DISTANCE;
}

glm::vec3 WizardLayout::toWorld(glm::vec2 _pixels)
{
  return glm::vec3((_pixels.x - width * 0.5f) / unit, (height * 0.5f - _pixels.y) / unit, 0.0f);
}

glm::vec3 WizardLayout::toDepth(glm::vec2 _pixels, float _z)
{
  return eye + (toWorld(_pixels) - eye) * (DISTANCE - _z) / DISTANCE;
}

glm::vec2 WizardLayout::toPixels(glm::vec3 _world, glm::vec3 _eye)
{
  glm::vec3 seen = _eye + (_world - _eye) * _eye.z / (_eye.z - _world.z);
  return glm::vec2(width * 0.5f + seen.x * unit, height * 0.5f - seen.y * unit);
}

float WizardLayout::smooth(float _from, float _to, float _value)
{
  float t = glm::clamp((_value - _from) / (_to - _from), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float WizardLayout::hash(float _i, float _j)
{
  float s = std::sin(_i * 12.71f + _j * 31.17f) * 437.585f;
  return s - std::floor(s);
}

float WizardLayout::noise(float _x, float _y)
{
  float i = std::floor(_x);
  float j = std::floor(_y);
  float u = smooth(0.0f, 1.0f, _x - i);
  float v = smooth(0.0f, 1.0f, _y - j);
  return glm::mix(glm::mix(hash(i, j), hash(i + 1.0f, j), u), glm::mix(hash(i, j + 1.0f), hash(i + 1.0f, j + 1.0f), u), v);
}

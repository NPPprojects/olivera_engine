#include "SkyNoise.h"

#include <cmath>

SkyNoise::SkyNoise()
{
  uint32_t seed = 11;
  for (int i = 0; i < 4096; i++)
  {
    table.push_back(takeRandom(seed));
  }
}

float SkyNoise::takeRandom(uint32_t &_seed)
{
  _seed += 0x6D2B79F5;
  uint32_t mixed = (_seed ^ (_seed >> 15)) * (1 | _seed);
  mixed = (mixed + (mixed ^ (mixed >> 7)) * (61 | mixed)) ^ mixed;
  return (mixed ^ (mixed >> 14)) / 4294967296.0;
}

float SkyNoise::getCorner(int _x, int _y, int _z)
{
  return table[(_x * 157 + _y * 1069 + _z * 2741) & 4095];
}

float SkyNoise::getNoise(glm::vec3 _position)
{
  glm::vec3 cell = glm::floor(_position);
  glm::vec3 share = _position - cell;
  share = share * share * (3.0f - 2.0f * share);
  int x = cell.x;
  int y = cell.y;
  int z = cell.z;

  float near = glm::mix(glm::mix(getCorner(x, y, z), getCorner(x + 1, y, z), share.x), glm::mix(getCorner(x, y + 1, z), getCorner(x + 1, y + 1, z), share.x), share.y);
  float far = glm::mix(glm::mix(getCorner(x, y, z + 1), getCorner(x + 1, y, z + 1), share.x), glm::mix(getCorner(x, y + 1, z + 1), getCorner(x + 1, y + 1, z + 1), share.x), share.y);
  return glm::mix(near, far, share.z);
}

float SkyNoise::getCloud(glm::vec3 _position, float _scale)
{
  float cloud = getNoise(_position * _scale + 9.0f) * 4.0f;
  cloud += getNoise(_position * _scale * 2.3f + glm::vec3(31.0f, 5.0f, 17.0f)) * 2.0f;
  cloud += getNoise(_position * _scale * 5.1f + glm::vec3(3.0f, 41.0f, 23.0f));
  return cloud / 7.0f;
}

float SkyNoise::getGlow(float _longitude, float _latitude)
{
  glm::vec3 position = glm::vec3(std::cos(_latitude) * std::cos(_longitude), std::cos(_latitude) * std::sin(_longitude), std::sin(_latitude));
  float l = glm::degrees(_longitude);
  float b = glm::degrees(_latitude);
  float near = std::exp(-l * l / 1500.0f);

  float height = b * (0.55f + 0.95f * getCloud(position, 5.0f)) / (5.5f + 4.0f * near);
  float band = std::exp(-height * height) * (0.36f + 0.17f * near) * (0.35f + 1.15f * glm::smoothstep(0.26f, 0.72f, getCloud(position, 6.0f)));
  float bulge = 1.2f * std::exp(-l * l / 105.0f - b * b / 66.0f);

  //The dark lane of dust along the middle
  float lane = b - 1.1f - 1.5f * std::sin(_longitude * 2.6f + 1.0f) - 5.0f * (getCloud(position, 9.0f) - 0.5f);
  lane /= (1.1f + 1.6f * near) * (0.4f + getCloud(position, 13.0f));
  float dust = std::exp(-lane * lane) * (1.0f - glm::smoothstep(40.0f, 95.0f, std::abs(l))) * (1.0f - 0.55f * std::exp(-(l * l + b * b) / 14.0f));
  return (band + bulge) * (1.0f - 0.93f * dust);
}

#ifndef SKYNOISE_H
#define SKYNOISE_H

#include <glm/glm.hpp>

#include <cstdint>
#include <vector>

class SkyNoise
{

public:
  SkyNoise();

  //Smooth noise in space, so it has no seam anywhere on the sphere
  float getNoise(glm::vec3 _position);

  float getCloud(glm::vec3 _position, float _scale);

  //How bright the Milky Way is, from longitude and latitude along it. Its middle is at 0, 0
  float getGlow(float _longitude, float _latitude);

  //The same numbers in the same order for the same seed, from 0 to 1
  static float takeRandom(uint32_t &_seed);

private:
  float getCorner(int _x, int _y, int _z);

  std::vector<float> table;
};

#endif

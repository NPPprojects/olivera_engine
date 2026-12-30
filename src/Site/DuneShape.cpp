#include "DuneShape.h"

#include <algorithm>
#include <cmath>

DuneShape::DuneShape(unsigned int _seed)
{
  seed = _seed;
  tubeCount = 0;
}

float DuneShape::getRandom()
{
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed & 0xffffff) / 16777216.0f;
}

void DuneShape::addTube(std::vector<glm::vec3> _points, std::vector<float> _radius)
{
  for (int i = 0; i + 1 < _points.size(); i++)
  {
    Piece piece;
    piece.from = _points.at(i);
    piece.to = _points.at(i + 1);
    piece.fromRadius = _radius.at(std::min(i, (int)_radius.size() - 1));
    piece.toRadius = _radius.at(std::min(i + 1, (int)_radius.size() - 1));
    piece.tube = tubeCount;
    pieces.push_back(piece);
  }
  tubeCount++;
}

float DuneShape::getDistance(Piece _piece, glm::vec3 _point)
{
  glm::vec3 line = _piece.to - _piece.from;
  float along = glm::clamp(glm::dot(_point - _piece.from, line) / glm::dot(line, line), 0.0f, 1.0f);
  return glm::length(_point - _piece.from - line * along) - glm::mix(_piece.fromRadius, _piece.toRadius, along);
}

std::vector<DuneShape::Grain> DuneShape::getGrains(int _count)
{
  std::vector<float> area;
  float total = 0.0f;
  for (int i = 0; i < pieces.size(); i++)
  {
    float radius = (pieces.at(i).fromRadius + pieces.at(i).toRadius) / 2.0f;
    total += (glm::length(pieces.at(i).to - pieces.at(i).from) + radius) * radius;
    area.push_back(total);
  }

  std::vector<Grain> grains;
  grains.reserve(_count);
  for (int tries = 0; grains.size() < _count && tries < _count * 12; tries++)
  {
    int chosen = std::lower_bound(area.begin(), area.end(), getRandom() * total) - area.begin();
    Piece piece = pieces.at(std::min(chosen, (int)pieces.size() - 1));
    glm::vec3 line = piece.to - piece.from;
    float length = glm::length(line);
    line /= length;

    //A little past both ends, where the round caps are
    glm::vec3 across = glm::normalize(glm::cross(line, glm::vec3(0.31f, 0.52f, 0.79f)));
    glm::vec3 up = glm::cross(line, across);
    float around = getRandom() * 6.2831853f;
    glm::vec3 outward = across * std::cos(around) + up * std::sin(around);
    float reach = getRandom() * (length + piece.fromRadius + piece.toRadius) - piece.fromRadius;
    float along = glm::clamp(reach / length, 0.0f, 1.0f);
    float radius = glm::mix(piece.fromRadius, piece.toRadius, along);
    float past = 0.0f;
    if (reach < 0.0f)
    {
      past = reach / piece.fromRadius;
    }
    if (reach > length)
    {
      past = (reach - length) / piece.toRadius;
    }

    Grain grain;
    grain.normal = glm::normalize(outward * std::sqrt(std::max(1.0f - past * past, 0.0f)) + line * past);
    grain.position = piece.from + line * (along * length) + grain.normal * radius;

    bool isInside = false;
    for (int i = 0; i < pieces.size(); i++)
    {
      if (getDistance(pieces.at(i), grain.position) < -0.012f)
      {
        isInside = true;
        break;
      }
    }
    if (!isInside)
    {
      grain.position += grain.normal * (getRandom() * getRandom() * 0.03f);
      grains.push_back(grain);
    }
  }
  return grains;
}

DuneShape DuneShape::drawGlasses()
{
  DuneShape glasses(20250131u);

  for (int side = -1; side <= 1; side += 2)
  {
    //The rim is round below and a little flatter above, and bends around a face
    std::vector<glm::vec3> rim;
    std::vector<float> rimRadius;
    for (int i = 0; i <= 56; i++)
    {
      float angle = i / 56.0f * 6.2831853f;
      float across = std::cos(angle);
      float up = std::sin(angle);
      float x = 0.575f * std::copysign(std::pow(std::abs(across), 0.92f), across) * (1.0f + 0.07f * up);
      float y = 0.52f * std::copysign(std::pow(std::abs(up), 0.94f), up);
      x = side * (0.735f + x);
      rim.push_back(glm::vec3(x, y, -0.07f * x * x));
      rimRadius.push_back(0.036f + 0.022f * std::max(up, 0.0f) + 0.01f * std::max(across, 0.0f));
    }
    glasses.addTube(rim, rimRadius);

    //Hinge, and the temple that goes back over the ear
    glasses.addTube({ glm::vec3(side * 1.27f, 0.2f, -0.12f), glm::vec3(side * 1.4f, 0.27f, -0.16f), glm::vec3(side * 1.45f, 0.27f, -0.3f) }, { 0.06f, 0.058f, 0.05f });
    glasses.addTube({ glm::vec3(side * 1.45f, 0.27f, -0.3f), glm::vec3(side * 1.44f, 0.25f, -1.3f), glm::vec3(side * 1.38f, 0.2f, -2.1f), glm::vec3(side * 1.33f, 0.02f, -2.45f), glm::vec3(side * 1.3f, -0.24f, -2.65f) }, { 0.042f, 0.034f, 0.036f, 0.044f, 0.046f });

    //Where it rests on the nose
    glasses.addTube({ glm::vec3(side * 0.205f, -0.08f, -0.05f), glm::vec3(side * 0.225f, -0.24f, -0.12f) }, { 0.024f, 0.036f });
  }

  //Bridge
  std::vector<glm::vec3> bridge;
  for (int i = 0; i <= 10; i++)
  {
    float across = i / 5.0f - 1.0f;
    bridge.push_back(glm::vec3(across * 0.2f, 0.235f - 0.1f * across * across, 0.0f));
  }
  glasses.addTube(bridge, { 0.045f });
  return glasses;
}

DuneShape DuneShape::drawHand(float _side)
{
  DuneShape hand(7771u + (int)(_side * 13.0f));
  glm::vec3 mirror = glm::vec3(_side, 1.0f, 1.0f);

  //The back of the hand, four bones wide
  hand.addTube({ glm::vec3(3.12f, -0.36f, 0.0f) * mirror, glm::vec3(2.42f, 0.27f, 0.06f) * mirror }, { 0.24f, 0.19f });
  hand.addTube({ glm::vec3(3.14f, -0.42f, -0.03f) * mirror, glm::vec3(2.33f, 0.08f, 0.02f) * mirror }, { 0.25f, 0.2f });
  hand.addTube({ glm::vec3(3.18f, -0.5f, -0.05f) * mirror, glm::vec3(2.36f, -0.12f, -0.04f) * mirror }, { 0.24f, 0.18f });
  hand.addTube({ glm::vec3(3.22f, -0.58f, -0.06f) * mirror, glm::vec3(2.48f, -0.31f, -0.1f) * mirror }, { 0.21f, 0.15f });

  //First finger, on top of the hinge
  hand.addTube({ glm::vec3(2.42f, 0.27f, 0.06f) * mirror, glm::vec3(2.02f, 0.62f, 0.05f) * mirror, glm::vec3(1.68f, 0.6f, -0.04f) * mirror, glm::vec3(1.49f, 0.42f, -0.14f) * mirror }, { 0.145f, 0.122f, 0.105f, 0.082f });

  //Thumb, below it and nearer
  hand.addTube({ glm::vec3(3.0f, -0.46f, 0.12f) * mirror, glm::vec3(2.52f, -0.28f, 0.27f) * mirror, glm::vec3(1.98f, -0.06f, 0.2f) * mirror, glm::vec3(1.55f, 0.12f, -0.06f) * mirror }, { 0.23f, 0.2f, 0.145f, 0.095f });

  //The others hang relaxed, each a bit further back
  hand.addTube({ glm::vec3(2.33f, 0.08f, 0.02f) * mirror, glm::vec3(1.9f, -0.14f, -0.16f) * mirror, glm::vec3(1.72f, -0.44f, -0.2f) * mirror, glm::vec3(1.7f, -0.67f, -0.14f) * mirror }, { 0.145f, 0.12f, 0.103f, 0.08f });
  hand.addTube({ glm::vec3(2.36f, -0.12f, -0.04f) * mirror, glm::vec3(2.05f, -0.42f, -0.2f) * mirror, glm::vec3(1.94f, -0.73f, -0.22f) * mirror, glm::vec3(1.95f, -0.94f, -0.15f) * mirror }, { 0.135f, 0.112f, 0.096f, 0.076f });
  hand.addTube({ glm::vec3(2.48f, -0.31f, -0.1f) * mirror, glm::vec3(2.28f, -0.6f, -0.24f) * mirror, glm::vec3(2.21f, -0.84f, -0.26f) * mirror, glm::vec3(2.23f, -1.02f, -0.2f) * mirror }, { 0.12f, 0.096f, 0.083f, 0.066f });

  //Wrist and arm, which the wind takes apart further on
  hand.addTube({ glm::vec3(3.15f, -0.45f, -0.02f) * mirror, glm::vec3(3.5f, -0.68f, -0.04f) * mirror, glm::vec3(4.1f, -1.0f, -0.08f) * mirror, glm::vec3(5.0f, -1.42f, -0.12f) * mirror }, { 0.27f, 0.26f, 0.29f, 0.36f });
  return hand;
}

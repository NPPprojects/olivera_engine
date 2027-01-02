#include "DuneStandIn.h"
#include "DuneClay.h"

#include <algorithm>
#include <cmath>

//Acetate glasses, in centimetres: 14.2 wide, 4.9 high, with the temples open
class DuneFrameForm : public DuneForm
{

public:
  static float getBend(float _x)
  {
    return 0.011f * _x * _x;
  }

  static float getHole(float _x, float _y)
  {
    //A soft round shape, a little wider above than below
    glm::vec2 place = glm::vec2(std::abs(_x) - 3.42f, _y + 0.12f);
    place.x /= 1.0f + 0.05f * place.y;
    glm::vec2 round = glm::vec2(2.38f, 2.06f);
    glm::vec2 inside = glm::abs(place / round);
    float power = 2.25f;
    float value = std::pow(std::pow(inside.x, power) + std::pow(inside.y, power), 1.0f / power);
    glm::vec2 slope = glm::vec2(std::pow(inside.x, power - 1.0f), std::pow(inside.y, power - 1.0f)) / round / std::max(std::pow(value, power - 1.0f), 0.01f);
    return (value - 1.0f) / std::max(glm::length(slope), 0.2f);
  }

  static float join(float _a, float _b, float _soft)
  {
    float amount = std::max(_soft - std::abs(_a - _b), 0.0f) / _soft;
    return std::min(_a, _b) - amount * amount * _soft * 0.25f;
  }

  static float box(glm::vec2 _point, glm::vec2 _half, float _round)
  {
    glm::vec2 outside = glm::abs(_point) - _half + _round;
    return glm::length(glm::max(outside, 0.0f)) + std::min(std::max(outside.x, outside.y), 0.0f) - _round;
  }

  float getDistance(glm::vec3 _point)
  {
    float x = std::abs(_point.x);
    float y = _point.y;
    float z = _point.z + getBend(x) + 0.22f;

    //The front is one flat piece: two rims, a bridge between them, and an end for each temple
    float hole = getHole(x, y);
    float rim = hole - glm::mix(0.33f, 0.47f, glm::smoothstep(-1.2f, 1.7f, y));
    float bridge = std::max(std::abs(y - 0.92f + 0.16f * x * x) - 0.31f, x - 1.6f);
    float ending = box(glm::vec2(x - 6.2f, y - 1.12f), glm::vec2(0.9f, 0.56f), 0.3f);
    float flat = join(join(rim, bridge, 0.7f), ending, 0.6f);
    float round = 0.16f;
    float opening = -hole;
    glm::vec2 edge = glm::vec2(std::max(flat, opening) + round, std::abs(z) - 0.22f + round);
    if (flat > opening - round * 2.0f && opening > flat - round * 2.0f)
    {
      edge.x = -join(-flat, -opening, 0.12f) + round;
    }
    float front = glm::length(glm::max(edge, 0.0f)) + std::min(std::max(edge.x, edge.y), 0.0f) - round;

    //Pads for the nose, out of the same piece
    glm::vec3 pad = (_point - glm::vec3(0.0f, -0.62f, -0.62f)) * glm::vec3(1.0f);
    pad.x = x - 1.06f + 0.22f * pad.y;
    glm::vec3 padSize = glm::vec3(0.2f, 0.78f, 0.42f);
    float nose = (glm::length(pad / padSize) - 1.0f) * 0.2f;
    front = join(front, nose, 0.35f);

    //The temple goes straight back, and down behind the ear
    float back = -_point.z;
    float bow = std::max(back - 9.3f, 0.0f);
    float middle = 1.12f - 0.105f * bow * bow;
    float slope = 0.21f * bow;
    float inward = 6.88f - 0.035f * std::max(back - 2.0f, 0.0f) - 0.02f * bow * bow;
    float half = glm::mix(0.52f, 0.4f, glm::smoothstep(0.0f, 6.0f, back)) + 0.05f * glm::smoothstep(10.0f, 14.0f, back);
    float temple = box(glm::vec2(x - inward, (y - middle) / std::sqrt(1.0f + slope * slope)), glm::vec2(0.2f, half), 0.15f);
    temple = std::max(temple, std::max(0.72f - back, back - 14.0f));
    glm::vec3 ear = glm::vec3(x - 6.29f, y + 1.2f, back - 14.0f);
    temple = join(temple, (glm::length(ear / glm::vec3(0.2f, 0.45f, 0.35f)) - 1.0f) * 0.2f, 0.12f);

    //The end turns the corner and meets the temple, with a gap as thin as paper between them
    float corner = box(glm::vec2(x - 6.82f, y - 1.12f), glm::vec2(0.26f, 0.54f), 0.17f);
    corner = std::max(corner, std::max(-back + 0.45f, back - 0.69f));
    front = join(front, corner, 0.22f);

    return std::min(front, std::min(temple, getHinge(_point)));
  }

  float getHinge(glm::vec3 _point)
  {
    glm::vec2 place = glm::vec2(std::abs(_point.x) - 6.6f, _point.z + 0.71f);
    float barrel = std::max(glm::length(place) - 0.1f, std::abs(_point.y - 1.12f) - 0.3f);
    return barrel;
  }

  int getMaterial(glm::vec3 _point)
  {
    if (getHinge(_point) < 0.02f)
    {
      return HINGE;
    }
    return ACETATE;
  }
};

//Fingers and sleeves out of soft tubes that run into each other
class DuneHandForm : public DuneForm
{

public:
  struct Tube
  {
    glm::vec3 from;
    glm::vec3 to;
    float fromRadius;
    float toRadius;
    float soft;
    int material;
  };

  std::vector<Tube> tubes;

  void add(int _material, float _soft, std::vector<glm::vec3> _points, std::vector<float> _radius)
  {
    for (size_t i = 0; i + 1 < _points.size(); i++)
    {
      Tube tube = { _points.at(i), _points.at(i + 1), _radius.at(i), _radius.at(i + 1), _soft, _material };
      tubes.push_back(tube);
    }
  }

  float getTube(const Tube &_tube, glm::vec3 _point)
  {
    glm::vec3 line = _tube.to - _tube.from;
    float along = glm::clamp(glm::dot(_point - _tube.from, line) / glm::dot(line, line), 0.0f, 1.0f);
    glm::vec3 away = _point - _tube.from - line * along;
    float radius = glm::mix(_tube.fromRadius, _tube.toRadius, along);
    if (_tube.material == VELVET)
    {
      //Folds
      float angle = std::atan2(away.y, away.z);
      radius *= 1.0f + 0.11f * std::sin(angle * 7.0f + along * 2.2f) + 0.05f * std::sin(angle * 13.0f - along * 5.0f);
    }
    return (glm::length(away) - radius) * 0.85f;
  }

  float getDistance(glm::vec3 _point)
  {
    float distance = 1000.0f;
    for (const Tube &tube : tubes)
    {
      distance = DuneFrameForm::join(distance, getTube(tube, _point), tube.soft);
    }
    return distance;
  }

  int getMaterial(glm::vec3 _point)
  {
    int material = SKIN;
    float nearest = 1000.0f;
    for (const Tube &tube : tubes)
    {
      float distance = getTube(tube, _point);
      if (distance < nearest)
      {
        nearest = distance;
        material = tube.material;
      }
    }
    return material;
  }
};

void DuneStandIn::addLens(DuneGeometry &_geometry, float _side)
{
  const int RINGS = 10;
  const int STEPS = 64;
  unsigned int first = _geometry.vertices.size();
  for (int ring = 0; ring <= RINGS; ring++)
  {
    for (int i = 0; i < STEPS; i++)
    {
      //Walk outwards until the hole of the frame ends
      float angle = i * 6.2831853f / STEPS;
      glm::vec2 direction = glm::vec2(std::cos(angle), std::sin(angle));
      float reach = 1.0f;
      for (int j = 0; j < 14; j++)
      {
        reach -= DuneFrameForm::getHole(3.42f + direction.x * reach, -0.12f + direction.y * reach);
      }
      float out = (float)ring / RINGS;
      glm::vec2 place = glm::vec2(3.42f, -0.12f) + direction * (reach + 0.05f) * out;
      float bulge = 0.2f * (1.0f - out * out);
      glm::vec3 position = glm::vec3(place.x * _side, place.y, -DuneFrameForm::getBend(place.x) - 0.26f + bulge);
      glm::vec3 normal = glm::normalize(glm::vec3((0.02f * place.x + 0.4f * out * direction.x / reach) * _side, 0.4f * out * direction.y / reach, 1.0f));
      _geometry.addVertex(position, normal, glm::vec2(out, 0.0f), LENS);
    }
  }
  for (int ring = 0; ring < RINGS; ring++)
  {
    for (int i = 0; i < STEPS; i++)
    {
      unsigned int a = first + ring * STEPS + i;
      unsigned int b = first + ring * STEPS + (i + 1) % STEPS;
      _geometry.addTriangle(a, a + STEPS, b + STEPS);
      _geometry.addTriangle(a, b + STEPS, b);
    }
  }
}

DuneGeometry DuneStandIn::getFrame()
{
  DuneGeometry geometry;
  DuneFrameForm form;
  DuneClay::addSkin(geometry, form, glm::vec3(-7.35f, -2.75f, -14.6f), glm::vec3(7.35f, 2.75f, 0.35f), 0.1f, true);
  addLens(geometry, -1.0f);
  addLens(geometry, 1.0f);
  return geometry;
}

DuneGeometry DuneStandIn::getHand(int _side)
{
  DuneHandForm form;
  glm::vec3 m = glm::vec3(_side, 1.0f, 1.0f);
  int finger = SKIN;
  int palm = SKIN;
  float thick = 1.0f;
  if (_side > 0)
  {
    finger = PLATE;
    palm = LEATHER;
    thick = 1.22f;
  }

  //Palm and the four fingers. The first finger holds the hinge from above and the thumb from below, the others are raised
  form.add(palm, 1.4f, { glm::vec3(18.9f, -1.5f, 0.1f) * m, glm::vec3(12.9f, 5.8f, 1.1f) * m }, { 1.9f * thick, 1.2f * thick });
  form.add(palm, 1.4f, { glm::vec3(18.9f, -1.6f, -0.6f) * m, glm::vec3(13.7f, 6.4f, -1.0f) * m }, { 1.9f * thick, 1.25f * thick });
  form.add(palm, 1.4f, { glm::vec3(18.8f, -1.8f, -1.3f) * m, glm::vec3(14.5f, 6.0f, -3.0f) * m }, { 1.8f * thick, 1.2f * thick });
  form.add(palm, 1.4f, { glm::vec3(18.7f, -2.0f, -1.9f) * m, glm::vec3(15.3f, 5.3f, -4.9f) * m }, { 1.6f * thick, 1.05f * thick });
  form.add(finger, 0.5f, { glm::vec3(12.9f, 5.8f, 1.1f) * m, glm::vec3(8.7f, 4.8f, -0.4f) * m, glm::vec3(6.9f, 2.9f, -1.3f) * m, glm::vec3(6.1f, 2.2f, -1.7f) * m }, { 1.08f * thick, 0.9f * thick, 0.8f * thick, 0.66f * thick });
  form.add(finger, 0.5f, { glm::vec3(13.7f, 6.4f, -1.0f) * m, glm::vec3(9.5f, 8.7f, -2.4f) * m, glm::vec3(6.6f, 8.6f, -3.5f) * m, glm::vec3(5.2f, 8.3f, -4.1f) * m }, { 1.1f * thick, 0.92f * thick, 0.8f * thick, 0.66f * thick });
  form.add(finger, 0.5f, { glm::vec3(14.5f, 6.0f, -3.0f) * m, glm::vec3(11.0f, 8.9f, -4.2f) * m, glm::vec3(8.3f, 9.5f, -5.2f) * m, glm::vec3(6.9f, 9.5f, -5.7f) * m }, { 1.04f * thick, 0.87f * thick, 0.76f * thick, 0.62f * thick });
  form.add(finger, 0.5f, { glm::vec3(15.3f, 5.3f, -4.9f) * m, glm::vec3(12.8f, 8.0f, -5.7f) * m, glm::vec3(10.9f, 8.9f, -6.3f) * m, glm::vec3(9.7f, 9.2f, -6.7f) * m }, { 0.92f * thick, 0.77f * thick, 0.68f * thick, 0.56f * thick });
  form.add(finger, 0.8f, { glm::vec3(17.6f, -1.4f, 0.9f) * m, glm::vec3(16.4f, -0.8f, 1.2f) * m, glm::vec3(11.9f, -0.6f, -0.1f) * m, glm::vec3(8.5f, -0.6f, -1.0f) * m, glm::vec3(6.8f, -0.6f, -1.4f) * m }, { 1.7f * thick, 1.45f * thick, 1.1f * thick, 0.98f * thick, 0.84f * thick });

  //The forearm comes from the side, a little from below and towards you
  glm::vec3 wrist = glm::vec3(19.4f, -2.1f, -0.1f);
  glm::vec3 arm = glm::normalize(glm::vec3(0.95f, -0.20f, 0.28f));
  form.add(palm, 1.0f, { wrist * m, (wrist + arm * 6.0f) * m }, { 2.3f * thick, 2.5f * thick });
  if (_side < 0)
  {
    form.add(RING, 0.05f, { glm::vec3(-11.9f, 7.5f, -1.65f), glm::vec3(-11.5f, 7.7f, -1.78f) }, { 1.2f, 1.2f });
    form.add(CUFF, 0.2f, { (wrist + arm * 3.2f) * m, (wrist + arm * 6.0f) * m }, { 3.0f, 3.4f });
    form.add(HEM, 0.2f, { (wrist + arm * 4.6f) * m, (wrist + arm * 8.0f) * m }, { 4.9f, 5.3f });
    form.add(VELVET, 0.2f, { (wrist + arm * 8.0f) * m, (wrist + arm * 17.0f) * m, (wrist + arm * 34.0f) * m }, { 5.2f, 6.6f, 8.4f });
  }
  else
  {
    form.add(EDGE, 0.05f, { wrist + arm * 3.0f, wrist + arm * 4.6f }, { 3.1f, 3.1f });
    form.add(LEATHER, 0.4f, { wrist + arm * 3.0f, wrist + arm * 34.0f }, { 2.2f, 2.6f });
    glm::vec3 up = glm::normalize(glm::cross(arm, glm::vec3(0.0f, 0.0f, -1.0f)));
    glm::vec3 across = glm::cross(arm, up);
    for (int i = 0; i < 9; i++)
    {
      float angle = i * 0.698f;
      glm::vec3 out = up * std::cos(angle) + across * std::sin(angle);
      int material = CABLE;
      if (i % 3 == 1)
      {
        material = RUBBER;
      }
      float radius = 0.32f + 0.12f * (i % 4);
      form.add(material, 0.05f, { wrist + arm * 4.0f + out * 2.6f, wrist + arm * 11.0f + out * (3.4f + 0.7f * std::sin(i * 2.4f)), wrist + arm * 20.0f + out * 3.1f, wrist + arm * 34.0f + out * 3.4f }, { radius, radius, radius, radius });
    }
    glm::vec3 ends[5] = { glm::vec3(20.5f, 6.4f, 2.4f), glm::vec3(23.4f, 5.0f, 3.0f), glm::vec3(21.6f, -8.2f, 3.4f), glm::vec3(18.4f, -7.4f, 2.6f), glm::vec3(26.4f, 3.4f, 4.4f) };
    for (int i = 0; i < 5; i++)
    {
      glm::vec3 start = wrist + arm * 11.0f + up * (i % 2 * 2.0f - 1.0f) * 1.8f + across * 1.2f;
      glm::vec3 middle = (start + ends[i]) * 0.5f + glm::vec3(1.6f, 0.6f, 1.5f);
      glm::vec3 last = glm::normalize(ends[i] - middle);
      form.add(RUBBER, 0.05f, { start, middle, ends[i] - last * 1.0f }, { 0.34f, 0.32f, 0.3f });
      form.add(COPPER, 0.02f, { ends[i] - last * 1.0f, ends[i] }, { 0.17f, 0.14f });
    }
  }

  DuneGeometry geometry;
  glm::vec3 low = glm::vec3(4.0f, -20.0f, -9.0f);
  glm::vec3 high = glm::vec3(54.0f, 12.0f, 20.0f);
  if (_side < 0)
  {
    low.x = -54.0f;
    high.x = -4.0f;
  }
  DuneClay::addSkin(geometry, form, low, high, 0.24f);
  return geometry;
}

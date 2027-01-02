#include "DuneSparks.h"
#include "DuneArcs.h"
#include "DuneCamera.h"
#include "DuneHold.h"
#include "DuneLand.h"
#include "DuneLights.h"
#include "DuneWind.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneSparks> DuneSparks::pageSparks;

void DuneSparks::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLights> _lights)
{
  pageSparks = getEntity()->getComponent<DuneSparks>();
  camera = _camera;
  wind = _wind;
  hold = _hold;
  lights = _lights;
  seed = 60601u;
  isCalm = false;
  quiet = 0.0f;
  for (int i = 0; i < 5; i++)
  {
    bursts[i].wait = 0.15f + 0.23f * i;
  }
}

void DuneSparks::setPlace(std::shared_ptr<DuneArcs> _arcs, std::shared_ptr<DuneLand> _land)
{
  arcs = _arcs;
  land = _land;
}

void DuneSparks::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

int DuneSparks::getBurning()
{
  int burning = 0;
  for (int i = 0; i < 5; i++)
  {
    if (bursts[i].left > 0.0f)
    {
      burning |= 1 << i;
    }
  }
  return burning;
}

float DuneSparks::getRandom()
{
  seed ^= seed << 13;
  seed ^= seed >> 17;
  seed ^= seed << 5;
  return (seed & 0xffffff) / 16777216.0f;
}

glm::vec3 DuneSparks::getRandomDirection()
{
  float height = getRandom() * 2.0f - 1.0f;
  float around = getRandom() * 6.2831853f;
  float side = std::sqrt(1.0f - height * height);
  return glm::vec3(std::cos(around) * side, height, std::sin(around) * side);
}

void DuneSparks::addBolt(Burst &_burst, glm::vec3 _from, glm::vec3 _to, float _width, float _light, int _forks)
{
  //Bent in the middle, and then every half again, less each time
  std::vector<glm::vec3> bent = { _from, _to };
  float reach = glm::length(_to - _from) * 0.27f;
  int times = 4;
  if (glm::length(_to - _from) > 3.2f)
  {
    times = 5;
  }
  for (int i = 0; i < times; i++)
  {
    std::vector<glm::vec3> next;
    for (size_t j = 0; j + 1 < bent.size(); j++)
    {
      next.push_back(bent.at(j));
      next.push_back(glm::mix(bent.at(j), bent.at(j + 1), 0.35f + 0.3f * getRandom()) + getRandomDirection() * reach * (0.55f + 0.45f * getRandom()));
    }
    next.push_back(bent.back());
    bent = next;
    reach *= 0.56f;
  }
  Bolt bolt;
  bolt.points = bent;
  bolt.width = _width;
  bolt.light = _light;
  _burst.bolts.push_back(bolt);

  for (int i = 0; i < _forks; i++)
  {
    int at = (int)(bent.size() * (0.25f + 0.5f * getRandom()));
    glm::vec3 along = _to - _from;
    glm::vec3 away = (along * 0.55f + getRandomDirection() * glm::length(along) * 0.6f) * (0.5f + 0.5f * getRandom());
    addBolt(_burst, bent.at(at), bent.at(at) + away, _width * 0.6f, _light * 0.55f, 0);
  }
}

void DuneSparks::shape(int _end)
{
  Burst &burst = bursts[_end];
  const std::vector<DuneHold::End> &ends = hold.lock()->getEnds();
  const DuneHold::End &end = ends.at(_end);
  burst.bolts.clear();
  burst.shapeLeft = burst.shapeTime;
  burst.flicker = 0.75f + 0.25f * getRandom();

  //Out of one strand into the air
  int tip = (int)(getRandom() * end.tips.size());
  glm::vec3 from = end.tips.at(tip);
  glm::vec3 to = from + glm::normalize(end.direction + getRandomDirection() * 0.85f) * (1.5f + 1.5f * getRandom());
  if (burst.partner >= 5)
  {
    to = end.targets.at(burst.partner - 5);
  }
  else if (burst.partner >= 0)
  {
    const std::vector<glm::vec3> &others = ends.at(burst.partner).tips;
    to = others.at((int)(getRandom() * others.size()));
  }
  addBolt(burst, from, to, 0.29f, 1.0f, 1 + (int)(getRandom() * 2.0f));
  burst.place = from + (to - from) * 0.3f;

  //Smaller ones out of other strands, or across to the one beside it
  int more = 1 + (int)(getRandom() * 2.0f);
  for (int i = 0; i < more; i++)
  {
    glm::vec3 other = end.tips.at((tip + 1 + i) % end.tips.size());
    glm::vec3 goal = other + glm::normalize(end.direction * 0.7f + getRandomDirection()) * (0.7f + 0.9f * getRandom());
    if (getRandom() < 0.35f && end.tips.size() > 3)
    {
      goal = end.tips.at((tip + 3 + i) % end.tips.size());
    }
    addBolt(burst, other, goal, 0.2f, 0.7f, i == 0 ? 1 : 0);
  }
}

void DuneSparks::start(int _end)
{
  Burst &burst = bursts[_end];
  const std::vector<DuneHold::End> &ends = hold.lock()->getEnds();
  const DuneHold::End &end = ends.at(_end);
  float size = camera.lock()->getShapeScale();
  burst.since = 0.0f;
  burst.wait = SHORTEST + (0.1f + 0.9f * getRandom());
  burst.left = 0.14f + 0.11f * getRandom();
  burst.shapeTime = burst.left / (2.0f + std::floor(getRandom() * 3.0f)) + 0.0001f;
  burst.strength = 0.65f + 0.35f * getRandom();

  //Now and then it finds metal to jump to, or another end
  burst.partner = -1;
  float chance = getRandom();
  if (chance < 0.24f && !end.targets.empty())
  {
    burst.partner = 5 + (int)(getRandom() * end.targets.size());
  }
  else if (chance < 0.4f)
  {
    for (int i = 0; i < 5; i++)
    {
      if (i != _end && glm::length(ends.at(i).middle - end.middle) < 7.0f)
      {
        burst.partner = i;
      }
    }
  }
  shape(_end);

  glm::mat4 matrix = hold.lock()->getMatrix(2);
  glm::vec3 direction = glm::normalize(glm::mat3(matrix) * end.direction);
  int count = 8 + (int)(getRandom() * 9.0f);
  for (int i = 0; i < count && sparks.size() < 150; i++)
  {
    Spark spark;
    spark.position = glm::vec3(matrix * glm::vec4(end.tips.at((int)(getRandom() * end.tips.size())), 1.0f));
    float speed = 0.4f + 2.0f * getRandom() * getRandom();
    spark.velocity = (direction * 0.5f + getRandomDirection() * 1.25f + glm::vec3(-0.1f, 0.4f, 0.2f)) * speed * (0.6f + size * 2.4f);
    for (int j = 0; j < 5; j++)
    {
      spark.trail[j] = spark.position;
    }
    spark.age = 0.0f;
    spark.life = 0.7f + 1.4f * getRandom();
    spark.heat = 0.45f + 0.95f * getRandom();
    sparks.push_back(spark);
  }
}

void DuneSparks::plan(float _step)
{
  bool isOff = hold.lock()->getSolid(2) < 0.92f || isCalm == true || hold.lock()->getEnds().empty();
  glm::mat4 matrix = hold.lock()->getMatrix(2);
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  float aspect = cameraContext->getViewport().z / std::max(cameraContext->getViewport().w, 1.0f);

  //On an upright phone two of them lie under the sand, and nothing crackles out of the ground
  bool isBuried[5] = {};
  for (int i = 0; i < 5 && isOff == false; i++)
  {
    glm::vec3 place = glm::vec3(matrix * glm::vec4(hold.lock()->getEnds().at(i).middle, 1.0f));
    isBuried[i] = place.y < land.lock()->getHeight(place.x, place.z);
  }

  //Where nothing has crackled for a moment, the end that would be next doesn't wait any longer
  int next = -1;
  quiet += _step;
  if (getBurning() != 0 || isOff == true)
  {
    quiet = 0.0f;
  }
  if (quiet > 0.16f)
  {
    for (int i = 0; i < 5; i++)
    {
      if (isBuried[i] == false && bursts[i].since > SHORTEST && (next < 0 || bursts[i].wait < bursts[next].wait))
      {
        next = i;
      }
    }
  }

  //A hand draws lightning out of the end that is closest to it
  int drawn = -1;
  float closest = 0.16f;
  if (isOff == false && glm::length(wind.lock()->getPush()) > 0.35f)
  {
    for (int i = 0; i < 5; i++)
    {
      glm::vec4 screen = cameraContext->getProjection() * cameraContext->getView() * matrix * glm::vec4(hold.lock()->getEnds().at(i).middle, 1.0f);
      glm::vec2 apart = (glm::vec2(screen) / std::max(screen.w, 0.01f) - wind.lock()->getPointer()) * glm::vec2(aspect, 1.0f);
      if (isBuried[i] == false && glm::length(apart) < closest)
      {
        closest = glm::length(apart);
        drawn = i;
      }
    }
  }
  for (int i = 0; i < 5; i++)
  {
    Burst &burst = bursts[i];
    burst.since += _step;
    if (isOff == true || isBuried[i] == true)
    {
      burst.left = 0.0f;
      burst.wait = std::max(burst.wait, 0.1f + 0.2f * i);
      continue;
    }
    if (burst.left > 0.0f)
    {
      //Another way through the air every few hundredths of a second, without going dark in between
      burst.left -= _step;
      burst.shapeLeft -= _step;
      if (burst.left > 0.0f && burst.shapeLeft <= 0.0f)
      {
        shape(i);
      }
    }
    burst.wait -= _step;
    if (burst.wait <= 0.0f || i == next || (i == drawn && burst.since > SHORTEST))
    {
      start(i);
    }
  }
}

void DuneSparks::moveSparks(float _step)
{
  glm::vec3 sum = glm::vec3(0.0f);
  float warmth = 0.0f;
  for (size_t i = 0; i < sparks.size(); i++)
  {
    Spark &spark = sparks.at(i);
    spark.age += _step;
    if (spark.age > spark.life)
    {
      sparks.at(i) = sparks.back();
      sparks.pop_back();
      i--;
      continue;
    }
    spark.velocity.y -= 3.7f * _step;
    spark.velocity *= 1.0f - 0.45f * _step;
    spark.position += spark.velocity * _step;
    float ground = land.lock()->getHeight(spark.position.x, spark.position.z) + 0.01f;
    if (spark.position.y < ground)
    {
      //Sand takes most of the jump
      spark.position.y = ground;
      spark.velocity = glm::vec3(spark.velocity.x * 0.5f, -spark.velocity.y * (0.22f + 0.2f * getRandom()), spark.velocity.z * 0.5f);
      spark.life -= 0.12f;
    }

    //The end of a trail follows its front, later the further back it is
    glm::vec3 before = spark.position;
    for (int j = 0; j < 5; j++)
    {
      spark.trail[j] += (before - spark.trail[j]) * (1.0f - std::exp(-_step * 95.0f));
      before = spark.trail[j];
    }
    float heat = std::max(1.0f - spark.age / spark.life, 0.0f) * spark.heat;
    if (spark.position.y < ground + 0.7f)
    {
      sum += spark.position * heat;
      warmth += heat;
    }
  }
  glm::vec3 middle = glm::vec3(0.0f, -10.0f, 0.0f);
  if (warmth > 0.001f)
  {
    middle = sum / warmth + glm::vec3(0.0f, 0.12f, 0.0f);
  }
  lights.lock()->setSpark(5, middle, std::min(warmth * 0.012f, 0.16f));
}

void DuneSparks::drawBolts(float _step)
{
  glm::mat4 matrix = hold.lock()->getMatrix(2);
  float size = camera.lock()->getShapeScale();
  for (int i = 0; i < 5; i++)
  {
    //The light stays a moment longer than the lightning, so nothing goes dark at once
    Burst &burst = bursts[i];
    if (burst.left > 0.0f)
    {
      float wanted = burst.strength * burst.flicker;
      burst.light += (wanted - burst.light) * (1.0f - std::exp(-_step * 60.0f));
    }
    else
    {
      burst.light *= std::exp(-_step * 13.0f);
    }
    glm::vec3 place = glm::vec3(matrix * glm::vec4(burst.place, 1.0f));
    lights.lock()->setSpark(i, place, burst.light);
    if (burst.left <= 0.0f)
    {
      continue;
    }
    float light = burst.strength * (0.8f + 0.2f * burst.shapeLeft / burst.shapeTime);
    for (const Bolt &bolt : burst.bolts)
    {
      std::vector<glm::vec3> points;
      std::vector<glm::vec3> colors;
      std::vector<float> widths;
      for (size_t j = 0; j < bolt.points.size(); j++)
      {
        float along = (float)j / (bolt.points.size() - 1);
        points.push_back(glm::vec3(matrix * glm::vec4(bolt.points.at(j), 1.0f)));
        colors.push_back(glm::vec3(0.35f, 1.35f, 4.2f) * light * bolt.light * (1.0f - 0.45f * along));
        widths.push_back(size * bolt.width * (1.0f - 0.5f * along) * glm::smoothstep(-0.05f, 0.08f, along));
      }
      arcs.lock()->addLine(points, widths, colors, 1.0f);
    }
    arcs.lock()->addGlow(place, size * 4.0f, glm::vec3(0.05f, 0.22f, 0.75f) * light, false);
  }
}

void DuneSparks::drawSparks()
{
  float size = camera.lock()->getShapeScale();
  for (const Spark &spark : sparks)
  {
    //White from heat, then electric blue, then gone
    float left = glm::clamp(1.0f - spark.age / spark.life, 0.0f, 1.0f);
    glm::vec3 color = glm::mix(glm::vec3(0.12f, 0.60f, 2.2f), glm::vec3(1.2f, 3.2f, 7.0f), glm::smoothstep(0.35f, 0.9f, left)) * spark.heat * std::sqrt(left);
    //A round, bright dot, and a thin tail behind it
    arcs.lock()->addGlow(spark.position, size * 0.17f * spark.heat, color * 1.3f, false);
    std::vector<glm::vec3> points = { spark.position };
    std::vector<glm::vec3> colors = { color * 0.7f };
    std::vector<float> widths = { size * 0.09f * spark.heat };
    for (int j = 0; j < 5; j++)
    {
      float along = (j + 1) / 5.0f;
      points.push_back(spark.trail[j]);
      colors.push_back(color * 0.7f * (1.0f - along) * (1.0f - along));
      widths.push_back(size * 0.09f * spark.heat * (1.0f - 0.7f * along));
    }
    arcs.lock()->addLine(points, widths, colors, 0.8f * left);
  }
}

void DuneSparks::onTick()
{
  float step = camera.lock()->getStep();
  if (step > 0.0f)
  {
    plan(step);
  }
  moveSparks(step);
  drawBolts(step);
  drawSparks();
}

#ifdef __EMSCRIPTEN__
//How the page's tests count how often it crackles
extern "C" EMSCRIPTEN_KEEPALIVE int duneBurning()
{
  return DuneSparks::pageSparks.expired() ? 0 : DuneSparks::pageSparks.lock()->getBurning();
}

extern "C" EMSCRIPTEN_KEEPALIVE void duneCalm(int _isCalm)
{
  if (!DuneSparks::pageSparks.expired())
  {
    DuneSparks::pageSparks.lock()->setIsCalm(_isCalm != 0);
  }
}
#endif

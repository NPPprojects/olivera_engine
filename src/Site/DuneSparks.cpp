#include "DuneSparks.h"
#include "DuneCamera.h"
#include "DuneHold.h"
#include "DuneLand.h"
#include "DuneLights.h"
#include "DuneThreads.h"
#include "DuneWind.h"

#include <algorithm>
#include <cmath>
#include <string>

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
  pair = 0;
  left = 0;
  wait = 0.6f;
  sinceFlash = 10.0f;
  arcAge = 10.0f;
  arcShape = 0.0f;
  light = 0.0f;
  strength = 1.0f;
  lightPosition = glm::vec3(0.0f);
}

void DuneSparks::setPlace(std::shared_ptr<DuneThreads> _threads, std::shared_ptr<DuneLand> _land)
{
  threads = _threads;
  land = _land;
}

void DuneSparks::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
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

void DuneSparks::flash(int _pair, float _strength)
{
  const std::string FROM[4] = { "smith.spark1", "smith.spark3", "smith.spark5", "smith.spark2" };
  const std::string TO[4] = { "smith.spark2", "smith.spark4", "smith.spark1", "smith.spark5" };
  pair = _pair % 4;
  glm::vec3 from = hold.lock()->getPoint(FROM[pair]);
  glm::vec3 to = hold.lock()->getPoint(TO[pair]);
  float size = camera.lock()->getShapeScale();

  //Wires that are too far apart jump into the air instead
  if (glm::length(to - from) > size * 7.0f)
  {
    to = from + (hold.lock()->getDirection(FROM[pair]) + getRandomDirection() * 0.6f) * size * 2.6f;
  }
  arc = { from, to };
  arcAge = 0.0f;
  arcShape = 0.0f;
  sinceFlash = 0.0f;
  strength = _strength;
  light = _strength;
  lightPosition = (from + to) * 0.5f;

  glm::vec3 direction = hold.lock()->getDirection(FROM[pair]);
  int count = 12 + (int)(getRandom() * 20.0f * _strength);
  for (int i = 0; i < count && sparks.size() < 170; i++)
  {
    Spark spark;
    spark.position = glm::mix(from, to, getRandom());
    float speed = 0.5f + 2.3f * getRandom() * getRandom();
    spark.velocity = (direction * 0.7f + getRandomDirection() * 0.95f + glm::vec3(-0.15f, 0.35f, 0.25f)) * speed;
    for (int j = 0; j < 5; j++)
    {
      spark.trail[j] = spark.position;
    }
    spark.age = 0.0f;
    spark.life = 0.7f + 1.5f * getRandom();
    spark.heat = 0.6f + 0.8f * getRandom();
    sparks.push_back(spark);
  }
}

void DuneSparks::plan(float _step)
{
  sinceFlash += _step;
  wait -= _step;
  if (hold.lock()->getSolid(2) < 0.92f || isCalm == true)
  {
    left = 0;
    wait = std::max(wait, 0.35f);
    return;
  }

  //A hand close to the wires draws one out
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  float aspect = cameraContext->getViewport().z / std::max(cameraContext->getViewport().w, 1.0f);
  if (sinceFlash > SHORTEST * 1.6f && glm::length(wind.lock()->getPush()) > 0.35f)
  {
    for (int i = 0; i < 5; i++)
    {
      glm::vec4 screen = cameraContext->getProjection() * cameraContext->getView() * glm::vec4(hold.lock()->getPoint("smith.spark" + std::to_string(i + 1)), 1.0f);
      glm::vec2 apart = (glm::vec2(screen) / std::max(screen.w, 0.01f) - wind.lock()->getPointer()) * glm::vec2(aspect, 1.0f);
      if (glm::length(apart) < 0.13f)
      {
        const int PAIRS[5] = { 0, 3, 1, 1, 2 };
        flash(PAIRS[i], 0.8f);
        return;
      }
    }
  }

  //One to three in a row, and then nothing for a while
  if (wait > 0.0f || sinceFlash < SHORTEST)
  {
    return;
  }
  if (left <= 0)
  {
    left = 1 + (int)(getRandom() * 3.0f);
    pair = (int)(getRandom() * 4.0f);
  }
  flash(pair, 0.55f + 0.6f * getRandom());
  left--;
  wait = SHORTEST + 0.3f * getRandom();
  if (left <= 0)
  {
    wait = 1.7f + 3.2f * getRandom();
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
    spark.velocity.y -= 4.6f * _step;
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
      spark.trail[j] += (before - spark.trail[j]) * (1.0f - std::exp(-_step * 62.0f));
      before = spark.trail[j];
    }
    float heat = (1.0f - spark.age / spark.life) * spark.heat;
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
  lights.lock()->setSpark(1, middle, std::min(warmth * 0.03f, 0.3f));
}

void DuneSparks::drawArc(float _step)
{
  light *= std::exp(-_step * 17.0f);
  arcAge += _step;
  lights.lock()->setSpark(0, lightPosition, light);
  if (arcAge > 0.13f || arc.empty())
  {
    return;
  }

  //It takes another way through the air every few hundredths of a second, but doesn't go dark in between
  arcShape -= _step;
  if (arcShape <= 0.0f)
  {
    arcShape = 0.035f;
    std::vector<glm::vec3> bent = { arc.front(), arc.back() };
    float reach = glm::length(arc.back() - arc.front()) * 0.2f;
    for (int i = 0; i < 4; i++)
    {
      std::vector<glm::vec3> next;
      for (size_t j = 0; j + 1 < bent.size(); j++)
      {
        next.push_back(bent.at(j));
        next.push_back((bent.at(j) + bent.at(j + 1)) * 0.5f + getRandomDirection() * reach * getRandom());
      }
      next.push_back(bent.back());
      bent = next;
      reach *= 0.55f;
    }
    arc = bent;
  }
  float size = camera.lock()->getShapeScale();
  float fade = (1.0f - arcAge / 0.13f) * strength;
  std::vector<float> widths(arc.size(), size * 0.17f);
  std::vector<glm::vec3> colors(arc.size(), glm::vec3(4.4f, 6.2f, 9.0f) * fade);
  threads.lock()->addLine(arc, widths, colors);
  threads.lock()->addSign(arc.front(), size * 1.0f, 0.4f, glm::vec3(1.8f, 2.6f, 4.0f) * fade, 0);
  threads.lock()->addSign(arc.back(), size * 1.0f, 1.0f, glm::vec3(1.8f, 2.6f, 4.0f) * fade, 0);
}

void DuneSparks::drawSparks()
{
  float size = camera.lock()->getShapeScale();
  for (const Spark &spark : sparks)
  {
    //White, then yellow, then red, then gone
    float left = 1.0f - spark.age / spark.life;
    glm::vec3 color = glm::mix(glm::vec3(1.5f, 0.24f, 0.03f), glm::vec3(5.2f, 3.0f, 1.1f), glm::smoothstep(0.25f, 0.8f, left)) * spark.heat * std::sqrt(left);
    std::vector<glm::vec3> points = { spark.position };
    std::vector<glm::vec3> colors = { color };
    std::vector<float> widths = { size * 0.085f };
    for (int j = 0; j < 5; j++)
    {
      float along = (j + 1) / 5.0f;
      points.push_back(spark.trail[j]);
      colors.push_back(color * (1.0f - along) * (1.0f - along));
      widths.push_back(size * 0.085f * (1.0f - 0.7f * along));
    }
    threads.lock()->addLine(points, widths, colors);
  }
}

void DuneSparks::onTick()
{
  float step = camera.lock()->getStep();
  if (step > 0.0f)
  {
    plan(step);
  }
  if (hold.lock()->getSolid(2) < 0.02f)
  {
    left = 0;
  }
  moveSparks(step);
  drawArc(step);
  drawSparks();
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void duneCalm(int _isCalm)
{
  if (!DuneSparks::pageSparks.expired())
  {
    DuneSparks::pageSparks.lock()->setIsCalm(_isCalm != 0);
  }
}
#endif

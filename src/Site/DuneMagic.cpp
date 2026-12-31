#include "DuneMagic.h"
#include "DuneCamera.h"
#include "DuneHold.h"
#include "DuneLights.h"
#include "DuneThreads.h"
#include "DuneWind.h"

#include <algorithm>
#include <cmath>

void DuneMagic::onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLights> _lights)
{
  camera = _camera;
  wind = _wind;
  hold = _hold;
  lights = _lights;
  stir = glm::vec3(0.0f);
  stirSpeed = glm::vec3(0.0f);
  excitement = 0.0f;
}

void DuneMagic::setThreads(std::shared_ptr<DuneThreads> _threads)
{
  threads = _threads;
}

glm::vec3 DuneMagic::getPath(int _thread, float _along)
{
  float time = camera.lock()->getTime();
  int finger = _thread % 5;
  glm::vec3 tip = tips[finger];
  glm::vec3 direction = directions[finger];

  //The fingers that touch nothing let theirs go like smoke
  if (_thread == 3 || _thread == 4)
  {
    float slow = 1.0f - std::exp(-_along * 3.2f);
    glm::vec3 drift = glm::vec3(std::sin(_along * 5.0f + time * 0.5f + _thread), 0.4f * std::sin(_along * 4.0f - time * 0.37f + _thread * 2.0f), std::cos(_along * 4.6f + time * 0.41f));
    return tip + direction * 3.0f * slow + glm::vec3(7.5f - 3.0f * (_thread - 3), 1.6f - 9.5f * (_thread - 3), 2.0f) * _along * _along + drift * 1.3f * _along;
  }

  //First out of the fingertip, then in rings around the temple, or along the top of the rim
  float leave = glm::smoothstep(0.0f, 0.24f, _along);
  float rings = std::max(_along - 0.1f, 0.0f) / 0.9f;
  glm::vec3 out = tip + direction * 2.4f * std::min(_along / 0.2f, 1.0f);
  glm::vec3 around;
  if (_thread < 3)
  {
    float angle = _thread * 2.09f + rings * 6.2831853f * 1.9f - time * 0.42f;
    float radius = 0.95f + 0.35f * rings + 0.2f * std::sin(rings * 8.0f + time * 0.6f + _thread * 2.0f);
    around = glm::vec3(-6.95f + std::cos(angle) * radius, 1.12f + std::sin(angle) * radius * 1.15f, -0.6f - 13.0f * rings);
  }
  else
  {
    float angle = _thread * 2.6f + rings * 6.2831853f * 2.1f - time * 0.5f;
    float radius = 0.62f + 0.3f * std::sin(rings * 6.0f + time * 0.5f);
    float x = -6.7f + 6.2f * rings;
    float lift = 0.9f - 0.16f * (x + 3.4f) * (x + 3.4f);
    around = glm::vec3(x, 1.45f + lift + std::sin(angle) * radius, -0.25f - 0.011f * x * x + std::cos(angle) * radius);
  }
  return glm::mix(out, around, leave);
}

glm::vec3 DuneMagic::getPlace(glm::vec3 _point)
{
  glm::vec3 place = glm::vec3(matrix * glm::vec4(_point, 1.0f));
  glm::vec4 screen = viewProjection * glm::vec4(place, 1.0f);
  glm::vec2 apart = (glm::vec2(screen) / std::max(screen.w, 0.01f) - wind.lock()->getPointer()) * glm::vec2(aspect, 1.0f);
  return place + stir * std::exp(-glm::dot(apart, apart) * 14.0f);
}

void DuneMagic::addThreads(float _light)
{
  const int STEPS = 84;
  float time = camera.lock()->getTime();
  float size = camera.lock()->getShapeScale();
  std::vector<glm::vec3> points(STEPS);
  std::vector<glm::vec3> colors(STEPS);
  std::vector<float> widths(STEPS);
  for (int thread = 0; thread < 7; thread++)
  {
    float length = 0.8f + 0.2f * std::sin(time * 0.33f + thread * 1.9f);
    for (int i = 0; i < STEPS; i++)
    {
      float along = (float)i / (STEPS - 1);
      points.at(i) = getPlace(getPath(thread, along * length));
      float pulse = 0.5f + 0.5f * std::sin(along * 11.0f - time * 1.7f + thread * 1.7f);
      float fade = glm::smoothstep(0.0f, 0.05f, along) * (1.0f - glm::smoothstep(0.45f, 1.0f, along));
      float light = (0.24f + 1.3f * pulse * pulse * pulse * pulse) * fade * _light;
      if (thread == 3 || thread == 4)
      {
        light *= 0.45f;
      }
      colors.at(i) = glm::mix(glm::vec3(0.36f, 0.68f, 1.0f), glm::vec3(0.86f, 0.95f, 1.0f), pulse * 0.6f) * light;
      widths.at(i) = size * (0.2f + 0.2f * pulse) * (1.0f - 0.4f * along);
    }
    threads.lock()->addLine(points, widths, colors);
  }
}

void DuneMagic::addSigns(float _light)
{
  float time = camera.lock()->getTime();
  float size = camera.lock()->getShapeScale();
  for (int i = 0; i < 9; i++)
  {
    //Each lives for a while, travels out along its thread, and comes back as another one
    float age = time * 0.055f + i * 0.6180340f;
    int life = std::floor(age);
    float along = age - life;
    int thread = (i * 3 + life) % 7;
    glm::vec3 away = glm::vec3(std::sin(i * 4.1f + time * 0.23f), std::cos(i * 2.7f + time * 0.19f), std::sin(i * 1.3f)) * (1.2f + 1.6f * along);
    glm::vec3 place = getPlace(getPath(thread, 0.12f + along * 0.7f) + away);
    float fade = glm::smoothstep(0.0f, 0.18f, along) * (1.0f - glm::smoothstep(0.62f, 1.0f, along));
    int sign = 1 + (i * 5 + life * 3) % 8;
    threads.lock()->addSign(place, size * (0.42f + 0.13f * (i % 3)), 0.35f * std::sin(i * 2.0f + time * 0.2f), glm::vec3(0.55f, 0.8f, 1.0f) * (0.5f * fade * _light), sign);
  }
}

void DuneMagic::addStars(float _light)
{
  //Two constellations nobody has seen before, over the back of the hand
  const glm::vec2 STARS[2][6] = {
    { glm::vec2(-2.6f, 0.2f), glm::vec2(-1.3f, 1.1f), glm::vec2(0.1f, 0.5f), glm::vec2(1.2f, 1.5f), glm::vec2(2.4f, 0.7f), glm::vec2(0.5f, -0.9f) },
    { glm::vec2(-1.7f, -0.8f), glm::vec2(-0.6f, 0.5f), glm::vec2(0.9f, 0.7f), glm::vec2(1.8f, -0.4f), glm::vec2(0.4f, -1.2f), glm::vec2(-0.2f, 1.9f) }
  };
  const int LINES[2][10] = { { 0, 1, 1, 2, 2, 3, 3, 4, 2, 5 }, { 0, 1, 1, 2, 2, 3, 3, 4, 1, 5 } };
  const glm::vec3 MIDDLES[2] = { glm::vec3(1.8f, 6.2f, -1.0f), glm::vec3(-2.2f, -6.8f, 0.5f) };
  float time = camera.lock()->getTime();
  float size = camera.lock()->getShapeScale();
  for (int set = 0; set < 2; set++)
  {
    glm::vec3 middle = MIDDLES[set] + glm::vec3(std::sin(time * 0.11f + set * 2.0f), std::sin(time * 0.14f + set) * 0.6f, 0.0f);
    float turn = 0.25f * std::sin(time * 0.07f + set * 3.0f);
    float light = _light * (0.4f + 0.2f * std::sin(time * 0.21f + set * 2.6f));
    glm::vec3 places[6];
    for (int i = 0; i < 6; i++)
    {
      glm::vec2 star = STARS[set][i] * 1.05f;
      places[i] = getPlace(middle + glm::vec3(star.x * std::cos(turn) - star.y * std::sin(turn), star.x * std::sin(turn) + star.y * std::cos(turn), 0.5f * std::sin(i * 2.0f)));
      threads.lock()->addSign(places[i], size * (0.45f + 0.2f * (i % 3)), 0.0f, glm::vec3(0.72f, 0.88f, 1.0f) * light * (1.6f + 0.5f * std::sin(time * 1.1f + i * 1.7f)), 0);
    }
    for (int i = 0; i < 10; i += 2)
    {
      glm::vec3 from = places[LINES[set][i]];
      glm::vec3 to = places[LINES[set][i + 1]];
      std::vector<glm::vec3> points = { glm::mix(from, to, 0.12f), glm::mix(from, to, 0.88f) };
      threads.lock()->addLine(points, { size * 0.07f, size * 0.07f }, { glm::vec3(0.35f, 0.55f, 0.8f) * light * 0.8f, glm::vec3(0.35f, 0.55f, 0.8f) * light * 0.8f });
    }
  }
}

void DuneMagic::onTick()
{
  std::shared_ptr<olivera::Core> core = getCore();
  std::shared_ptr<olivera::CurrentCamera> cameraContext = camera.lock()->getCurrentContext();
  float step = camera.lock()->getStep();
  float time = camera.lock()->getTime();
  viewProjection = cameraContext->getProjection() * cameraContext->getView();
  aspect = (float)core->getScreenWidth() / std::max(core->getScreenHeight(), 1);
  matrix = hold.lock()->getMatrix(1);
  inverse = glm::inverse(matrix);
  float solid = hold.lock()->getSolid(1);

  //Whoever moves a hand through it pulls the light along, and it swings back slowly
  glm::mat4 look = cameraContext->getView();
  glm::vec2 push = wind.lock()->getPush();
  glm::vec3 pull = (glm::vec3(look[0][0], look[1][0], look[2][0]) * push.x * aspect + glm::vec3(look[0][1], look[1][1], look[2][1]) * push.y) * 1.9f;
  stirSpeed += (pull - stir * 7.0f - stirSpeed * 2.6f) * step;
  stir += stirSpeed * step;
  float reach = glm::length(stir);
  if (reach > 0.7f)
  {
    stir *= 0.7f / reach;
  }

  const std::string FINGERS[5] = { "magus.thumb", "magus.index", "magus.middle", "magus.ring", "magus.little" };
  glm::vec4 screen = viewProjection * glm::vec4(hold.lock()->getPoint("magus.index"), 1.0f);
  glm::vec2 apart = (glm::vec2(screen) / std::max(screen.w, 0.01f) - wind.lock()->getPointer()) * glm::vec2(aspect, 1.0f);
  float wanted = std::exp(-glm::dot(apart, apart) * 7.0f) * glm::min(glm::length(push), 1.0f);
  excitement += (wanted - excitement) * (1.0f - std::exp(-2.0f * step));

  float light = solid * solid * (0.92f + 0.08f * std::sin(time * 1.3f)) * (1.0f + 0.8f * excitement);
  for (int i = 0; i < 5; i++)
  {
    glm::vec3 place = hold.lock()->getPoint(FINGERS[i]);
    tips[i] = glm::vec3(inverse * glm::vec4(place, 1.0f));
    directions[i] = glm::normalize(glm::mat3(inverse) * hold.lock()->getDirection(FINGERS[i]));
    if (i < 3)
    {
      lights.lock()->setMagus(i, place + hold.lock()->getDirection(FINGERS[i]) * camera.lock()->getShapeScale() * 0.9f, light * (0.85f + 0.15f * std::sin(time * 1.9f + i * 2.1f)));
    }
  }
  if (light < 0.01f)
  {
    return;
  }
  //The air behind the Frame glows a little, so that something black stands out against it
  threads.lock()->addSign(glm::vec3(matrix * glm::vec4(0.5f, 0.6f, -18.0f, 1.0f)), camera.lock()->getShapeScale() * 27.0f, 0.0f, glm::vec3(0.015f, 0.023f, 0.037f) * solid, 9);
  addThreads(light);
  addSigns(light);
  addStars(light);
}

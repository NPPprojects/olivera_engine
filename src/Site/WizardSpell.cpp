#include "WizardSpell.h"
#include "WizardCamera.h"
#include "WizardCostume.h"
#include "WizardDisplay.h"
#include "WizardLayout.h"
#include "WizardRune.h"

#include <algorithm>
#include <cmath>
#include <string>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

const float WizardSpell::GATHER = 0.5f;
const float WizardSpell::FLIGHT = 1.15f;
const float WizardSpell::BURST = 1.5f;
const float WizardSpell::RECHARGE = 3.0f;
const float WizardSpell::TARGET_DEPTH = -13.4f;

std::weak_ptr<WizardSpell> WizardSpell::pageSpell;

void WizardSpell::onInitialise(std::shared_ptr<WizardCamera> _camera)
{
  core = getCore();
  camera = _camera;
  layout = _camera->getLayout();
  rune = std::make_shared<WizardRune>();
  display = std::make_shared<WizardDisplay>();
  pageSpell = getEntity()->getComponent<WizardSpell>();

  state = READY;
  since = 0.0f;
  time = 0.0f;
  charge = 1.0f;
  hush = 1.0f;
  lifted = 0.0f;
  score = 0;
  version = 0;
  isDrawing = false;
  wasDown = false;
  paper = glm::vec3(231, 230, 222) / 255.0f;
  ink = glm::vec3(19, 18, 15) / 255.0f;
  lightDepth = 0.0f;
  lightReach = 1.0f;
  lightStrength = 0.0f;
  direction = 0.0f;
}

void WizardSpell::tell(Event _event)
{
#ifdef __EMSCRIPTEN__
  EM_ASM({ if (Module['wizardSays']) { Module['wizardSays']($0, $1); } }, (int)_event, score);
#endif
}

void WizardSpell::setState(State _state)
{
  state = _state;
  since = 0.0f;
}

std::vector<glm::vec2> WizardSpell::getDrawn()
{
  std::vector<glm::vec2> drawn;
  for (const std::vector<glm::vec2>& stroke : strokes)
  {
    drawn.insert(drawn.end(), stroke.begin(), stroke.end());
  }
  return drawn;
}

void WizardSpell::press(glm::vec2 _point)
{
  if (state != READY)
  {
    if (state == RECHARGING)
    {
      tell(BUSY);
    }
    return;
  }
  isDrawing = true;
  lifted = 0.0f;
  strokes.push_back({ _point });
}

void WizardSpell::move(glm::vec2 _point)
{
  if (isDrawing == true && glm::distance(strokes.back().back(), _point) > 1.5f)
  {
    strokes.back().push_back(_point);
  }
}

void WizardSpell::lift()
{
  if (isDrawing == false)
  {
    return;
  }
  isDrawing = false;

  //If it isn't a rune yet there may be a second stroke
  if (rune->compare(getDrawn()) >= WizardRune::PASS)
  {
    judge();
  }
  else
  {
    lifted = 0.001f;
  }
}

void WizardSpell::cancel()
{
  if (isDrawing == true)
  {
    isDrawing = false;
    strokes.clear();
  }
}

void WizardSpell::judge()
{
  std::vector<glm::vec2> drawn = getDrawn();
  isDrawing = false;
  lifted = 0.0f;
  if (drawn.size() < 4 || WizardRune::getLength(drawn) < 40.0f)
  {
    strokes.clear();
    setState(READY);
    tell(SMALL);
    return;
  }

  score = rune->compare(drawn);
  if (score >= WizardRune::PASS)
  {
    charge = 0.0f;
    hush = 0.0f;
    setState(GATHERING);
    tell(CASTING);
  }
  else
  {
    setState(FIZZLED);
    tell(SMOKE);
  }
}

void WizardSpell::cast()
{
  if (state != READY)
  {
    if (state == RECHARGING)
    {
      tell(BUSY);
    }
    return;
  }

  isDrawing = false;
  lifted = 0.0f;
  float seed = SDL_GetTicks() % 97;
  traced = WizardRune::spread(getRunePath(), 90);
  for (int i = 0; i < (int)traced.size(); i++)
  {
    traced.at(i) += (glm::vec2(WizardLayout::noise(i * 0.11f, seed), WizardLayout::noise(i * 0.11f, seed + 40.0f)) - 0.5f) * layout->runeRadius * 0.16f;
  }

  strokes.clear();
  if (getIsCalm() == true)
  {
    strokes.push_back(traced);
    judge();
    return;
  }
  strokes.push_back({ traced.at(0) });
  setState(TRACING);
  tell(TRACED);
}

void WizardSpell::onTick()
{
  if (version != camera.lock()->getVersion())
  {
    //What was drawn doesn't fit a picture of another size
    version = camera.lock()->getVersion();
    strokes.clear();
    isDrawing = false;
    lifted = 0.0f;
    if (state == TRACING)
    {
      setState(READY);
    }
  }

  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);
  bool isCalm = getIsCalm();
  time += deltaTime;
  since += deltaTime;

#ifndef __EMSCRIPTEN__
  //Without a page around it, the mouse and the space bar do the same
  int x, y;
  bool isDown = (SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
  if (isDown == true && wasDown == false)
  {
    press(glm::vec2(x, y));
  }
  if (isDown == true)
  {
    move(glm::vec2(x, y));
  }
  if (isDown == false && wasDown == true)
  {
    lift();
  }
  wasDown = isDown;
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_SPACE)
    {
      cast();
    }
  }
#endif

  if (lifted > 0.0f)
  {
    lifted += deltaTime;
    if (lifted > 0.65f)
    {
      judge();
    }
  }

  float gather = GATHER;
  float flight = FLIGHT;
  if (isCalm == true)
  {
    gather = 0.0f;
    flight = 0.0f;
  }

  if (state == TRACING)
  {
    int count = std::min(90.0f, std::ceil(since * 90.0f) + 1.0f);
    strokes.assign(1, std::vector<glm::vec2>(traced.begin(), traced.begin() + count));
    if (count == 90)
    {
      judge();
    }
  }
  else if (state == GATHERING && since > gather)
  {
    strokes.clear();
    setState(FLYING);
  }
  else if (state == FLYING && since > flight)
  {
    setState(RECHARGING);
    camera.lock()->shake(0.10f);
    tell(HIT);
  }
  else if (state == FIZZLED && since > 1.8f)
  {
    strokes.clear();
    setState(READY);
    tell(STARTED);
  }
  else if (state == RECHARGING)
  {
    charge = glm::clamp(since / RECHARGE, 0.0f, 1.0f);
    if (isCalm == true)
    {
      charge = std::floor(charge * 6.0f) / 6.0f;
    }
    if (since >= RECHARGE)
    {
      charge = 1.0f;
      setState(READY);
      tell(AGAIN);
    }
  }

  if (state == READY && hush < 1.0f)
  {
    hush = std::min(1.0f, hush + deltaTime * 4.0f);
    if (isCalm == true)
    {
      hush = 1.0f;
    }
  }

  updateLight();
  updateDisplay();
}

glm::vec2 WizardSpell::getFlight(float _time)
{
  float lift = 74.0f * layout->size;
  if (layout->isTall == true)
  {
    lift = 20.0f;
  }
  glm::vec2 middle = glm::vec2(glm::mix(layout->orb.x, layout->target.x, 0.52f), std::min(layout->orb.y, layout->target.y) - lift);
  return glm::mix(glm::mix(layout->orb, middle, _time), glm::mix(middle, layout->target, _time), _time);
}

void WizardSpell::updateLight()
{
  //The ember glows a little by itself
  float size = layout->size;
  lightPlace = layout->orb;
  lightDepth = WizardCostume::STAFF_DEPTH + 0.80f;
  lightReach = 90.0f * size;
  lightStrength = 0.55f * charge * charge;

  if (state == GATHERING)
  {
    lightStrength = 0.45f + 0.9f * since / GATHER;
    lightReach = (90.0f + since / GATHER * 90.0f) * size;
  }
  if (state == FLYING && getIsCalm() == false)
  {
    float share = std::pow(glm::clamp(since / FLIGHT, 0.0f, 1.0f), 1.15f);
    lightPlace = getFlight(share);
    glm::vec2 ahead = getFlight(share + 0.01f) - getFlight(share - 0.01f);
    direction = std::atan2(ahead.y, ahead.x);
    lightDepth = glm::mix(WizardCostume::STAFF_DEPTH + 0.80f, TARGET_DEPTH, std::pow(share, 2.2f));
    lightReach = 215.0f * size;
    lightStrength = 1.35f;
  }
  if (state == RECHARGING)
  {
    float share = since / BURST;
    if (getIsCalm() == true)
    {
      share = 0.3f;
    }
    if (share < 1.0f)
    {
      lightPlace = layout->target;
      lightDepth = TARGET_DEPTH + 1.2f;
      lightReach = 190.0f * size * glm::mix(1.3f, 1.85f, WizardLayout::smooth(0.0f, 0.3f, share));
      lightStrength = 1.75f * (1.0f - WizardLayout::smooth(0.4f, 1.0f, share));
      if (layout->isTall == true)
      {
        lightReach *= 0.9f;
      }
    }
    if (lightStrength < 0.55f * charge * charge)
    {
      lightPlace = layout->orb;
      lightDepth = WizardCostume::STAFF_DEPTH + 0.80f;
      lightReach = 90.0f * size;
      lightStrength = 0.55f * charge * charge;
    }
  }
}

void WizardSpell::updateDisplay()
{
  display->clear();
  display->drawText("FIREBALL", 4, 4, 1);
  display->drawBox(0, 13, 128, 1);
  std::string percent = std::to_string((int)std::round(charge * 100.0f)) + "%";
  std::string match = std::to_string(score) + "%";
  float beat = std::floor(time * 30.0f);

  if (state == READY && strokes.empty())
  {
    display->drawTextRight(percent, 123, 4);
    display->drawText("READY", 4, 19, 2);
    display->drawText("TRACE THE", 4, 43, 1);
    display->drawText("RUNE", 4, 53, 1);

    std::vector<glm::vec2> small = rune->getPath();
    for (glm::vec2& point : small)
    {
      point = glm::vec2(108.0f, 42.0f) + point * 12.0f;
    }
    small = WizardRune::spread(small, 44);
    int now = 0;
    if (getIsCalm() == false)
    {
      now = std::min((int)std::floor(time * 14.0f) % 56, 43);
    }
    for (int i = 0; i < 44; i += 2)
    {
      display->drawDot(small.at(i).x, small.at(i).y);
    }
    display->drawBox(std::round(small.at(now).x) - 1, std::round(small.at(now).y) - 1, 3, 3);
  }
  else if (state == READY || state == TRACING)
  {
    display->drawText("TRACE", 4, 19, 2);
    display->drawText("LET GO TO", 4, 43, 1);
    display->drawText("CAST", 4, 53, 1);
    for (const std::vector<glm::vec2>& stroke : strokes)
    {
      for (int i = 1; i < (int)stroke.size(); i++)
      {
        glm::vec2 from = glm::max(glm::vec2(108.0f, 42.0f) + (stroke.at(i - 1) - layout->rune) / layout->runeRadius * 12.0f, glm::vec2(70.0f, 16.0f));
        glm::vec2 to = glm::max(glm::vec2(108.0f, 42.0f) + (stroke.at(i) - layout->rune) / layout->runeRadius * 12.0f, glm::vec2(70.0f, 16.0f));
        display->drawLine(from, to);
      }
    }
  }
  else if (state == GATHERING || state == FLYING)
  {
    display->drawTextRight(match, 123, 4);
    display->drawText("CASTING", 4, 19, 2);
    float share = 0.0f;
    if (state == FLYING)
    {
      share = glm::clamp(since / FLIGHT, 0.0f, 1.0f);
    }
    float x = 10.0f + share * 104.0f;
    for (int i = 0; i < 46; i++)
    {
      float behind = WizardLayout::hash(i, beat) * 26.0f * (0.3f + share);
      display->drawDot(x - behind, 50.0f + (WizardLayout::hash(i, beat + 5.0f) - 0.5f) * 11.0f * (1.0f - behind / 34.0f));
    }
    for (int j = -4; j <= 4; j++)
    {
      for (int i = -4; i <= 4; i++)
      {
        if (i * i + j * j < 18)
        {
          display->drawDot(x + i, 50.0f + j);
        }
      }
    }
  }
  else if (state == FIZZLED)
  {
    display->drawTextRight(match, 123, 4);
    display->drawText("FIZZLED", 4, 19, 2);
    display->drawText("NEEDS " + std::to_string(WizardRune::PASS) + "%", 4, 43, 1);
    display->drawText("TRY AGAIN", 4, 53, 1);
    const float puffs[3][3] = { { 104.0f, 52.0f, 5.0f }, { 112.0f, 46.0f, 6.0f }, { 105.0f, 40.0f, 4.0f } };
    for (int i = 0; i < 3; i++)
    {
      for (int k = 0; k < 26; k++)
      {
        display->drawDot(puffs[i][0] + puffs[i][2] * std::cos(k / 26.0f * 6.2831853f), puffs[i][1] + puffs[i][2] * std::sin(k / 26.0f * 6.2831853f));
      }
    }
  }
  else
  {
    display->drawTextRight(percent, 123, 4);
    display->drawText("RECHARGE", 4, 19, 2);
    display->drawBox(4, 44, 120, 1);
    display->drawBox(4, 57, 120, 1);
    display->drawBox(4, 44, 1, 14);
    display->drawBox(123, 44, 1, 14);
    display->drawBox(6, 46, std::round(116.0f * charge), 10);
  }
  display->upload();
}

void WizardSpell::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

glm::vec3 WizardSpell::getPaper()
{
  return paper;
}

glm::vec3 WizardSpell::getInk()
{
  return ink;
}

WizardSpell::State WizardSpell::getState()
{
  return state;
}

float WizardSpell::getSince()
{
  return since;
}

float WizardSpell::getTime()
{
  return time;
}

float WizardSpell::getCharge()
{
  return charge;
}

float WizardSpell::getHush()
{
  return hush;
}

bool WizardSpell::getIsCalm()
{
  return camera.lock()->getIsCalm();
}

std::vector<std::vector<glm::vec2>> WizardSpell::getStrokes()
{
  return strokes;
}

std::vector<glm::vec2> WizardSpell::getRunePath()
{
  std::vector<glm::vec2> path = rune->getPath();
  for (glm::vec2& point : path)
  {
    point = layout->rune + point * layout->runeRadius;
  }
  return path;
}

std::shared_ptr<WizardDisplay> WizardSpell::getDisplay()
{
  return display;
}

glm::vec2 WizardSpell::getLightPlace()
{
  return lightPlace;
}

float WizardSpell::getLightDepth()
{
  return lightDepth;
}

float WizardSpell::getLightReach()
{
  return lightReach;
}

float WizardSpell::getLightStrength()
{
  return lightStrength;
}

float WizardSpell::getDirection()
{
  return direction;
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void wizardCast()
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->cast();
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void wizardPress(float _x, float _y)
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->press(glm::vec2(_x, _y));
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void wizardMove(float _x, float _y)
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->move(glm::vec2(_x, _y));
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void wizardLift()
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->lift();
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void wizardCancel()
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->cancel();
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void wizardColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  if (!WizardSpell::pageSpell.expired())
  {
    WizardSpell::pageSpell.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
  }
}
#endif

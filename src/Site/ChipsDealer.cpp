#include "ChipsDealer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <functional>

float ChipsDealer::random()
{
  seed += 0x6D2B79F5u;
  unsigned int mixed = (seed ^ (seed >> 15)) * (1u | seed);
  mixed = (mixed + (mixed ^ (mixed >> 7)) * (61u | mixed)) ^ mixed;
  return ((mixed ^ (mixed >> 14)) >> 8) / 16777216.0f;
}

float ChipsDealer::random(float _from, float _to)
{
  return _from + random() * (_to - _from);
}

int ChipsDealer::randomWhole(int _from, int _to)
{
  return std::min(_from + (int)(random() * (_to - _from + 1)), _to);
}

void ChipsDealer::start(int _count, unsigned int _seed, ChipsView _view)
{
  count = _count;
  seed = _seed;
  view = _view;
  view.setTurn(glm::vec2(0.0f));
  physics.setTable(view.getTable());
  isFalling = false;
}

bool ChipsDealer::work(float _time)
{
  std::chrono::steady_clock::time_point begin = std::chrono::steady_clock::now();
  while (std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - begin).count() < _time)
  {
    if (tryOut())
    {
      return true;
    }
  }
  return false;
}

bool ChipsDealer::tryOut()
{
  if (isFalling == false)
  {
    //Most bad plans show before anything falls
    if (!plan())
    {
      return false;
    }
    physics.setChips(goals);
    if (isFair(physics))
    {
      physics.setChips(chips);
      isFalling = true;
      steps = 0;
    }
    return false;
  }

  for (int i = 0; i < 4; i++)
  {
    physics.step();
    steps++;
  }
  if (physics.getIsStill() == true)
  {
    isFalling = false;
    return isFair(physics);
  }
  if (steps > 480)
  {
    isFalling = false;
  }
  return false;
}

std::vector<Chip> ChipsDealer::getChips()
{
  return chips;
}

std::vector<Chip> ChipsDealer::getEnd()
{
  return physics.getChips();
}

bool ChipsDealer::plan()
{
  spots.clear();
  chips.clear();
  goals.clear();

  int most = 7;
  int mostStacks = 11;
  if (view.getIsTall() == true)
  {
    most = 5;
    mostStacks = 9;
  }
  int loose = randomWhole(3, most);
  int rest = count - loose;
  int stacks = std::max(3, std::min(mostStacks, (int)std::round(rest / random(5.0f, 9.5f))));
  std::vector<int> high(stacks, 2);
  for (int left = rest - 2 * stacks, tries = 0; left > 0; tries++)
  {
    int i = randomWhole(0, stacks - 1);
    if (high.at(i) < 13)
    {
      high.at(i)++;
      left--;
    }
    else if (tries > 2000)
    {
      return false;
    }
  }

  std::sort(high.begin(), high.end(), std::greater<int>());
  for (int i = 0; i < stacks; i++)
  {
    Spot spot;
    if (!findSpot(true, 1.05f, high.at(i), spot))
    {
      return false;
    }
    spots.push_back(spot);
  }

  //The loose ones slide in first, those that go furthest before the others
  std::vector<Spot> singles;
  std::vector<bool> pairs;
  for (int left = loose; left > 0; left--)
  {
    bool isPair = left > 1 && random() < 0.4f;
    float gap = 1.10f;
    if (isPair == true)
    {
      gap = 1.40f;
    }
    Spot spot;
    if (!findSpot(false, gap, 1, spot))
    {
      return false;
    }
    singles.push_back(spot);
    pairs.push_back(isPair);
    spots.push_back(spot);
    if (isPair == true)
    {
      //The second one lies half on the first
      left--;
      float side = 1.14f;
      if (random() < 0.5f)
      {
        side = -1.14f;
      }
      Spot second;
      second.place = spot.place + glm::vec2(side, 0.32f);
      second.high = 2;
      if (!isInside(second.place, 2))
      {
        return false;
      }
      spots.push_back(second);
      singles.push_back(second);
      pairs.push_back(false);
    }
  }

  float delay = 0.0f;
  for (int i = 0; i < singles.size(); i++)
  {
    if (i > 0 && pairs.at(i - 1) == true)
    {
      //This one falls on the one before it
      Chip chip = addLoose(singles.at(i).place, 1.05f);
      chip.position = glm::vec3(singles.at(i).place.x, 11.0f, singles.at(i).place.y);
      chip.velocity = glm::vec3(0.0f, -20.0f, 0.0f);
      chip.spin = glm::vec3(0.0f);
      chips.push_back(chip);
      float side = 1.0f;
      if (singles.at(i).place.x > singles.at(i - 1).place.x)
      {
        side = -1.0f;
      }
      chip.rotation = glm::angleAxis(side * 0.19f, glm::vec3(0.0f, 0.0f, 1.0f));
      addGoal(chip, glm::vec3(singles.at(i).place.x, ChipsPhysics::HEIGHT * 1.15f, singles.at(i).place.y));
      continue;
    }
    chips.push_back(addLoose(singles.at(i).place, delay));
    addGoal(chips.back(), glm::vec3(singles.at(i).place.x, ChipsPhysics::HEIGHT * 0.5f, singles.at(i).place.y));
    delay += 0.07f;
  }
  for (int i = 0; i < stacks; i++)
  {
    addStack(spots.at(i), 0.75f + i * 0.075f);
  }
  return true;
}

bool ChipsDealer::findSpot(bool _isNear, float _gap, int _high, Spot &_spot)
{
  glm::vec2 table = view.getTable();
  _spot.high = _high;
  for (int i = 0; i < 200; i++)
  {
    if (_isNear == true && !spots.empty() && random() < 0.72f)
    {
      float angle = random(0.0f, 6.2831853f);
      _spot.place = spots.at(randomWhole(0, spots.size() - 1)).place + glm::vec2(std::cos(angle), std::sin(angle)) * 2.0f * random(1.06f, 1.35f);
    }
    else
    {
      _spot.place = glm::vec2(random(-table.x, table.x), random(-table.y, table.y));
    }

    //Tall stacks stand further back
    if (_high > 7 && _spot.place.y > table.y * 0.35f)
    {
      continue;
    }
    if (isInside(_spot.place, _high) && isFree(_spot, _gap) && isOpen(_spot))
    {
      return true;
    }
  }
  return false;
}

bool ChipsDealer::isInside(glm::vec2 _place, int _high)
{
  glm::vec2 half = view.getHalfSize();
  glm::vec3 base = view.project(glm::vec3(_place.x, 0.0f, _place.y));
  glm::vec3 top = view.project(glm::vec3(_place.x, _high * ChipsPhysics::HEIGHT, _place.y));
  return glm::length(_place / (view.getTable() - 1.75f)) < 1.0f && std::abs(base.x) < half.x - 1.30f * base.z && base.y > -half.y + 0.95f * base.z && top.y < half.y - 0.85f * top.z;
}

bool ChipsDealer::isFree(const Spot &_spot, float _gap)
{
  for (int i = 0; i < spots.size(); i++)
  {
    if (glm::length(spots.at(i).place - _spot.place) < 2.0f * _gap)
    {
      return false;
    }
  }
  return true;
}

bool ChipsDealer::isOpen(const Spot &_spot)
{
  //Does the one in front leave enough of the one behind?
  for (int i = 0; i < spots.size(); i++)
  {
    Spot back = spots.at(i);
    Spot front = _spot;
    if (back.place.y > front.place.y)
    {
      std::swap(back, front);
    }
    glm::vec3 backBase = view.project(glm::vec3(back.place.x, 0.0f, back.place.y));
    glm::vec3 backTop = view.project(glm::vec3(back.place.x, back.high * ChipsPhysics::HEIGHT, back.place.y));
    glm::vec3 frontTop = view.project(glm::vec3(front.place.x, front.high * ChipsPhysics::HEIGHT, front.place.y));
    float aside = std::abs(backBase.x - frontTop.x) / backBase.z;
    float rim = frontTop.y + 0.56f * frontTop.z;
    if (aside < 0.75f && rim > backBase.y - 0.50f * backBase.z)
    {
      return false;
    }
    if (aside < 1.42f && rim > backTop.y - 0.12f)
    {
      return false;
    }
  }
  return true;
}

void ChipsDealer::addStack(const Spot &_spot, float _delay)
{
  int kind = randomWhole(0, 2);
  int suit = randomWhole(0, 3);
  float angle = random(0.0f, 6.2831853f);
  glm::vec2 towards = glm::vec2(std::cos(angle), std::sin(angle));
  float lean = random(-1.0f, 1.0f) * 0.022f;
  float bend = random(-1.0f, 1.0f) * 0.0014f;

  //High enough that they come from above the picture
  float start = 3.0f;
  while (view.project(glm::vec3(_spot.place.x, start, _spot.place.y)).y < view.getHalfSize().y + 1.0f)
  {
    start += 0.5f;
  }

  for (int i = 0; i < _spot.high; i++)
  {
    Chip chip;
    glm::vec2 place = _spot.place + towards * (lean * i + bend * i * i) + glm::vec2(random(-0.045f, 0.045f), random(-0.045f, 0.045f));
    chip.position = glm::vec3(place.x, start + i * ChipsPhysics::HEIGHT, place.y);
    chip.rotation = glm::angleAxis(random(0.0f, 6.2831853f), glm::vec3(0.0f, 1.0f, 0.0f));
    chip.velocity = glm::vec3(0.0f, -20.0f, 0.0f);
    chip.delay = _delay + i * 0.038f;
    chip.suit = suit;
    chip.kind = kind;
    if (random() < 0.2f)
    {
      chip.kind = randomWhole(0, 2);
    }
    chips.push_back(chip);
    addGoal(chip, glm::vec3(place.x, (i + 0.5f) * ChipsPhysics::HEIGHT, place.y));
  }
}

void ChipsDealer::addGoal(const Chip &_chip, glm::vec3 _place)
{
  Chip goal = _chip;
  goal.position = _place;
  goal.delay = 0.0f;
  goals.push_back(goal);
}

Chip ChipsDealer::addLoose(glm::vec2 _place, float _delay)
{
  Chip chip;
  chip.delay = _delay;
  chip.kind = randomWhole(0, 2);
  chip.suit = randomWhole(0, 3);
  chip.rotation = glm::angleAxis(random(0.0f, 6.2831853f), glm::vec3(0.0f, 1.0f, 0.0f));

  //Thrown from this side of the table, just hard enough to stop there
  float angle = random(-0.45f, 0.45f);
  glm::vec2 towards = glm::vec2(std::sin(angle), -std::cos(angle));
  float distance = 2.0f;
  while (view.project(glm::vec3(_place.x - towards.x * distance, 0.0f, _place.y - towards.y * distance)).y > -view.getHalfSize().y - 1.2f)
  {
    distance += 0.25f;
  }
  chip.position = glm::vec3(_place.x - towards.x * distance, ChipsPhysics::HEIGHT * 0.5f, _place.y - towards.y * distance);
  float speed = std::sqrt(2.0f * ChipsPhysics::BRAKE * distance);
  chip.velocity = glm::vec3(towards.x, 0.0f, towards.y) * speed;
  chip.spin = glm::vec3(0.0f, random(-9.0f, 9.0f), 0.0f);
  return chip;
}

bool ChipsDealer::isFair(ChipsPhysics &_physics)
{
  glm::vec2 half = view.getHalfSize();
  const std::vector<Chip> &all = _physics.getChips();
  for (int i = 0; i < all.size(); i++)
  {
    glm::vec3 mark;
    glm::vec3 middle = view.project(all[i].position);
    if (std::abs(middle.x) > half.x - 1.08f * middle.z || std::abs(middle.y) > half.y - 0.72f * middle.z || view.findMark(_physics, i, mark) < 0.46f)
    {
      return false;
    }
  }

  //The top of every stack has to show too, that is where its number goes
  std::vector<std::vector<int>> stacks = findStacks(_physics);
  for (int i = 0; i < stacks.size(); i++)
  {
    int top = stacks.at(i).back();
    for (int j = -1; j < 2 && stacks.at(i).size() > 1; j++)
    {
      if (_physics.isHidden(view.getEye(), all[top].position + glm::vec3(j * 0.4f, ChipsPhysics::HEIGHT * 0.5f, 0.0f), top))
      {
        return false;
      }
    }
  }
  return true;
}

std::vector<std::vector<int>> ChipsDealer::findStacks(ChipsPhysics &_physics)
{
  const std::vector<Chip> &all = _physics.getChips();
  std::vector<int> above(all.size(), -1);
  std::vector<bool> isOnTop(all.size(), false);
  for (int i = 0; i < all.size(); i++)
  {
    for (int j = 0; j < all.size(); j++)
    {
      glm::vec3 between = all[j].position - all[i].position;
      float up = std::abs(glm::dot(between, all[i].axis));
      bool isNext = between.y > 0.0f && up > ChipsPhysics::HEIGHT * 0.8f && up < ChipsPhysics::HEIGHT * 1.2f && glm::dot(between, between) - up * up < 0.36f;
      if (isNext == true && above.at(i) < 0 && isOnTop.at(j) == false && std::abs(glm::dot(all[i].axis, all[j].axis)) > 0.995f)
      {
        above.at(i) = j;
        isOnTop.at(j) = true;
      }
    }
  }

  std::vector<std::vector<int>> stacks;
  for (int i = 0; i < all.size(); i++)
  {
    if (isOnTop.at(i) == true)
    {
      continue;
    }
    std::vector<int> stack;
    for (int j = i; j >= 0; j = above.at(j))
    {
      stack.push_back(j);
    }
    stacks.push_back(stack);
  }
  return stacks;
}

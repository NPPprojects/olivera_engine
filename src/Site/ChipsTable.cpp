#include "ChipsTable.h"
#include "ChipsCamera.h"

#include <algorithm>
#include <cmath>

const float ChipsTable::SWEEP = 2.1f;

void ChipsTable::onInitialise(std::shared_ptr<ChipsCamera> _camera)
{
  core = getCore();
  camera = _camera;
  chipCount = 0;
  seed = 0;
  isTall = false;
  isCalm = false;
  isDealing = false;
  isCounting = false;
  isCounted = false;
  isGrabbing = false;
  isTurning = false;
  sweepTime = -1.0f;
  waitTime = 0.0f;
  leftTime = 0.0f;
  grabHeight = 0.0f;
  lastPlace = glm::vec2(0.0f);
}

void ChipsTable::deal(int _count, unsigned int _seed, bool _isCalm)
{
  chipCount = _count;
  seed = _seed;
  isCalm = _isCalm;
  isDealing = true;
  isCounting = false;
  isCounted = false;
  sweepTime = -1.0f;
  release();
  marks.clear();
  physics.setChips(std::vector<Chip>());
  physics.stop();
  camera.lock()->setIsCalm(_isCalm);
  camera.lock()->turnBack();

  ChipsView view = camera.lock()->getView();
  isTall = view.getIsTall();
  dealer.start(chipCount, seed, view);
}

void ChipsTable::count(bool _isCalm)
{
  if (isCounted == true || isCounting == true)
  {
    return;
  }
  isCalm = _isCalm;
  isCounting = true;
  waitTime = 0.0f;
  release();
  camera.lock()->setIsCalm(_isCalm);
  camera.lock()->turnBack();
}

void ChipsTable::onTick()
{
  float deltaTime = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f);

  //A phone that is turned gets another table with as many chips on it
  if (chipCount > 0 && camera.lock()->getView().getIsTall() != isTall)
  {
    bool isDone = isCounted;
    bool isAsked = isCounting;
    bool isCalmDeal = isCalm;
    deal(chipCount, seed, true);
    if (isDone == true || isAsked == true)
    {
      count(isDone == true || isCalmDeal == true);
    }
  }

  if (isDealing == true)
  {
    if (!dealer.work(7.0f))
    {
      return;
    }
    isDealing = false;
    leftTime = 0.0f;
    physics.setTable(camera.lock()->getView().getTable());
    if (isCalm == true)
    {
      physics.setChips(dealer.getEnd());
      physics.stop();
    }
    else
    {
      physics.setChips(dealer.getChips());
    }
  }

  step(deltaTime);

  if (isCounting == false)
  {
    return;
  }

  //Wait until the chips lie still and everybody sits down again
  if (sweepTime < 0.0f)
  {
    waitTime += deltaTime;
    if (waitTime > 3.0f)
    {
      physics.stop();
    }
    if (physics.getIsStill() == false || camera.lock()->getIsStill() == false)
    {
      return;
    }
    findMarks();
    sweepTime = 0.0f;
  }

  sweepTime += deltaTime;
  if (sweepTime >= SWEEP || isCalm == true)
  {
    sweepTime = -1.0f;
    isCounting = false;
    isCounted = true;
  }
}

void ChipsTable::step(float _deltaTime)
{
  leftTime += _deltaTime;
  while (leftTime >= ChipsPhysics::STEP)
  {
    leftTime -= ChipsPhysics::STEP;
    physics.step();
  }
}

void ChipsTable::findMarks()
{
  ChipsView view = camera.lock()->getView();
  marks.assign(physics.getChips().size(), Mark());

  //In seconds after the line sets off. A stack fills from the bottom while the line passes it
  std::vector<std::vector<int>> stacks = ChipsDealer::findStacks(physics);
  for (int i = 0; i < stacks.size(); i++)
  {
    for (int j = 0; j < stacks.at(i).size(); j++)
    {
      int chip = stacks.at(i).at(j);
      view.findMark(physics, chip, marks.at(chip).place);
      glm::vec3 seen = view.project(physics.getChips()[chip].position + physics.getChips()[chip].rotation * marks.at(chip).place);
      float place = seen.x + ((j + 0.5f) / stacks.at(i).size() - 0.5f) * 1.5f;
      float edge = view.getHalfSize().x + 0.35f;
      marks.at(chip).due = glm::clamp((place + edge) / (edge * 2.0f), 0.0f, 1.0f) * SWEEP;
    }
  }
}

bool ChipsTable::isOnChip(glm::vec2 _place)
{
  float distance = 0.0f;
  ChipsView view = camera.lock()->getView();
  return isCounting == false && physics.findChip(view.getEye(), view.getRay(_place), distance) >= 0;
}

bool ChipsTable::press(glm::vec2 _place)
{
  release();
  lastPlace = _place;
  if (isCounting == true || isDealing == true)
  {
    return false;
  }

  float distance = 0.0f;
  ChipsView view = camera.lock()->getView();
  glm::vec3 ray = view.getRay(_place);
  int chip = physics.findChip(view.getEye(), ray, distance);
  if (chip >= 0)
  {
    isGrabbing = true;
    glm::vec3 point = view.getEye() + ray * distance;
    grabHeight = point.y;
    physics.grab(chip, point);
    return true;
  }
  isTurning = true;
  return false;
}

void ChipsTable::drag(glm::vec2 _place)
{
  if (isGrabbing == true)
  {
    ChipsView view = camera.lock()->getView();
    glm::vec3 ray = view.getRay(_place);
    glm::vec3 point = view.getEye() + ray * ((grabHeight - view.getEye().y) / std::min(ray.y, -0.05f));
    physics.drag(point);
  }
  if (isTurning == true)
  {
    glm::vec2 moved = _place - lastPlace;
    camera.lock()->turn(glm::vec2(-moved.x * 0.8f, -moved.y * 0.5f));
  }
  lastPlace = _place;
}

void ChipsTable::release()
{
  isGrabbing = false;
  isTurning = false;
  physics.release();
}

void ChipsTable::knock()
{
  if (isCounting == false && isDealing == false)
  {
    physics.knock(13.0f);
  }
}

bool ChipsTable::getIsStill()
{
  return isDealing == false && isCounting == false && isGrabbing == false && physics.getIsStill() == true && camera.lock()->getIsStill() == true;
}

int ChipsTable::getTotal()
{
  if (isCounted == false)
  {
    return -1;
  }
  return physics.getChips().size();
}

float ChipsTable::getSweepTime()
{
  return sweepTime;
}

bool ChipsTable::getIsCounted()
{
  return isCounted;
}

const std::vector<ChipsTable::Mark>& ChipsTable::getMarks()
{
  return marks;
}

ChipsPhysics& ChipsTable::getPhysics()
{
  return physics;
}

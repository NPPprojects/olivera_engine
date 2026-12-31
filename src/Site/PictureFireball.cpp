#include "PictureFireball.h"
#include "PictureMaths.h"
#include "PicturePage.h"

#include <algorithm>
#include <cmath>
#include <vector>

const double PictureFireball::RADIUS = 0.10;

//Smaller than it looks, so that it only stops where it really touches something
const double PictureFireball::TOUCH = 0.05;

//The viewer, and how picture.frag turns metres into the picture
const double PictureFireball::EYE = 1.28;
const double PictureFireball::DEPTH = 5.0;
const double PictureFireball::WALL_SCALE = 3.6;

//Metres per second, and per second squared
const double PictureFireball::SPEED = 5.6;
const double PictureFireball::FALL = 3.6;

//Collision pushes by a tenth of a metre, so never go further than a part of that at once
const double PictureFireball::STEP = 0.02;

//How long it takes for everything to be as it was, after it burst
const double PictureFireball::LIFE = 3.9;

void PictureFireball::onInitialise(std::shared_ptr<PictureWalk> _walk, std::shared_ptr<PictureRooms> _rooms)
{
  core = getCore();
  transform = getEntity()->getComponent<olivera::Transform>();
  collision = getEntity()->getComponent<olivera::Collision>();
  collision.lock()->setScale(glm::vec3(TOUCH));
  collision.lock()->setIsFixed(true);
  walk = _walk;
  rooms = _rooms;

  phase = NONE;
  isReady = false;
  isThrown = false;
  isCalm = false;
  room = 0;
  age = 0.0;
  pointer = glm::dvec2(0.0);
  place = glm::dvec2(0.0);
  pixels = 0.0;
  start = glm::dvec3(0.0);
  speed = glm::dvec3(0.0);
  pull = glm::dvec3(0.0);
  target = glm::dvec3(0.0);
  sight = glm::dvec2(0.0);
  flightTime = 0.0;
  wayTime = 1.0;
  passed = 0;
  homeRoom = 0;
  homeSight = glm::dvec2(0.0);
  homePlace = glm::dvec2(0.0);
  homeDistance = 1.0;
  gapRadius = 0.0f;
}

/**********************************************************THE PAGE*************************************************************************/

PictureFireball::Stand PictureFireball::getStand()
{
  PictureWalk::State* state = walk.lock()->getState();
  Stand now;
  now.mode = (int)state->mode;
  now.plate = walk.lock()->getPlate();
  if (now.mode == PictureWalk::ROOM)
  {
    now.room = (int)state->room;
  }
  return now;
}

bool PictureFireball::getIsUndisturbed()
{
  PictureWalk::State* state = walk.lock()->getState();
  if (state->iris > 0.0 || state->zoom > 0.0)
  {
    return false;
  }
  return state->mode == PictureWalk::PRINT || (state->mode == PictureWalk::ROOM && state->u == 0.0 && state->ut == 0.0);
}

bool PictureFireball::arm()
{
  if (phase == HELD)
  {
    return true;
  }
  if (!getIsUndisturbed())
  {
    return false;
  }

  //There is only one, so the last one goes out, wherever it is
  end();
  phase = HELD;
  isThrown = false;
  stand = getStand();
  age = 0.0;
  pixels = 0.0;
  passed = 0;
  gapRadius = 0.0f;
  hold(0.0);
  return true;
}

void PictureFireball::aim(glm::dvec2 _page)
{
  glm::dvec4 plate = walk.lock()->getPlate();
  _page = glm::clamp(_page, glm::dvec2(plate.x + 1.0, plate.y + 1.0), glm::dvec2(plate.x + plate.z - 1.0, plate.y + plate.w - 1.0));
  pointer = walk.lock()->toPlate(_page);
}

bool PictureFireball::launch()
{
  if (!getIsArmed())
  {
    return false;
  }
  if (!isReady)
  {
    isThrown = true;
    return true;
  }

  //What you point at can be in another room than the ball. If that hangs in this one, the ball goes through the opening.
  //If it is the other way around, the ball is really in front of that room: just as big, but closer to you
  int pointedRoom;
  sight = getPointed(pointedRoom);
  int deeper = PictureMaths::wrap(pointedRoom - room + (PictureWalk::ROOMS - 1) / 2, PictureWalk::ROOMS) - (PictureWalk::ROOMS - 1) / 2;
  if (deeper == 1)
  {
    sight *= std::exp(-PictureWalk::LS);
  }
  else if (deeper == -1)
  {
    double scale = std::exp(-PictureWalk::LS);
    glm::dvec3 position = glm::dvec3(transform.lock()->getPosition());
    moveTo(getSightPoint(getSight(position) * scale, std::max((DEPTH - position.z) * scale, 0.3)));
    room = pointedRoom;
  }
  else if (deeper != 0)
  {
    //A finger can point far away from the last place, without anything on the way there
    pixels = 0.0;
    hold(0.0);
  }

  homeRoom = room;
  homePlace = place;
  homeSight = getSight(glm::dvec3(transform.lock()->getPosition()));
  homeDistance = DEPTH - transform.lock()->getPosition().z;
  if (isCalm == true)
  {
    appear();
    return true;
  }

  phase = FLYING;
  age = std::max(age, 0.35);
  rooms->enter(room);
  start = glm::dvec3(transform.lock()->getPosition());
  target = findTarget(sight);
  wayTime = glm::clamp(glm::length(target - start) / SPEED, 0.12, 0.90);
  flightTime = 0.0;

  //It falls on the way, so throw it higher. If something is in the way of that, try it straighter, then in other bows
  std::vector<double> falls = { 1.0, 0.6, 0.0, 2.0, 3.0, -1.0 };
  for (double fall : falls)
  {
    throwWith(fall);
    if (getIsWayFree() == true)
    {
      return true;
    }
  }
  throwWith(falls.at(0));
  return true;
}

void PictureFireball::throwWith(double _fall)
{
  pull = glm::dvec3(0.0, -FALL * _fall, 0.0);
  speed = (target - start) / wayTime - pull * wayTime / 2.0;
}

void PictureFireball::end()
{
  if (phase == NONE)
  {
    return;
  }
  phase = NONE;
  rooms->enter(-1);
  walk.lock()->wake(false);
  PicturePage::tell(PicturePage::GONE, room);
}

void PictureFireball::setIsReady(bool _isReady)
{
  isReady = _isReady;
}

void PictureFireball::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

/**********************************************************THE PAGE*************************************************************************/

/**********************************************************SIGHT*************************************************************************/

glm::dvec3 PictureFireball::getSightPoint(glm::dvec2 _w, double _distance)
{
  glm::dvec2 head = walk.lock()->getHead();
  glm::dvec2 point = head + (_w * WALL_SCALE - head) * _distance / DEPTH;
  return glm::dvec3(point.x, point.y + EYE, DEPTH - _distance);
}

glm::dvec2 PictureFireball::getSight(glm::dvec3 _position)
{
  glm::dvec2 head = walk.lock()->getHead();
  double distance = std::max(DEPTH - _position.z, 0.02);
  return (head + (glm::dvec2(_position.x, _position.y - EYE) - head) * DEPTH / distance) / WALL_SCALE;
}

double PictureFireball::getPixels(double _distance, double _roomUnits)
{
  return RADIUS * DEPTH / _distance / WALL_SCALE / _roomUnits * walk.lock()->getPlate().w / 2.0;
}

glm::dvec2 PictureFireball::getPointed(int &_room)
{
  PictureWalk::View view = walk.lock()->getView();
  if (stand.mode == PictureWalk::ROOM)
  {
    //On a tall screen there is more to see than the room you stand in
    _room = stand.room;
    glm::dvec2 w = walk.lock()->locateIn(view, _room, pointer).w;
    return w / std::max(1.0, walk.lock()->rectNorm(w) / 0.995);
  }

  PictureWalk::Place pointed = walk.lock()->locate(view, pointer);
  _room = pointed.room;

  //Something in the room outside can stand in front of this one, see "may stand in front" in picture.frag
  int outside = PictureMaths::wrap(_room - 1, PictureWalk::ROOMS);
  double norm = walk.lock()->rectNorm(pointed.w);
  if (norm > 0.55 || (outside == PictureWalk::JOURNEY && norm > 0.33))
  {
    glm::dvec2 w = pointed.w * std::exp(-PictureWalk::LS);
    if (rooms->findThing(outside, getSightPoint(w, 0.5), getSightPoint(w, DEPTH), 0.0) < 1.0)
    {
      _room = outside;
      return w;
    }
  }
  return pointed.w;
}

/**********************************************************SIGHT*************************************************************************/

/**********************************************************HOLDING*************************************************************************/

void PictureFireball::hold(double _deltaTime)
{
  PictureWalk::View view = walk.lock()->getView();
  int pointedRoom;
  glm::dvec2 w = getPointed(pointedRoom);
  double norm = walk.lock()->rectNorm(w);

  //In front of you, and it follows the pointer a little. In the spiral there is no middle, so there it hangs below the
  //pointer, in the same room
  double distance = 1.6;
  if (stand.mode == PictureWalk::ROOM)
  {
    w = glm::dvec2(w.x * 0.38, -0.34 + w.y * 0.34);
  }
  else
  {
    w.y -= 0.22 * norm;
    w /= std::max(1.0, walk.lock()->rectNorm(w) / 0.92);
    distance = 1.6 / std::max(walk.lock()->rectNorm(w), 0.36);
  }

  //Not inside of the furniture
  double way = rooms->findHit(pointedRoom, getSightPoint(w, 0.3), getSightPoint(w, distance), RADIUS + 0.04);
  distance = std::max(glm::mix(0.3, distance, way), 0.7);

  glm::dvec2 wanted = walk.lock()->findPlace(view, pointedRoom, w, pointer);
  double wantedPixels = getPixels(distance, glm::length(walk.lock()->locateIn(view, pointedRoom, wanted).d));
  if (pixels <= 0.0 || isCalm == true)
  {
    place = wanted;
    pixels = wantedPixels;
  }
  double rate = 1.0 - std::exp(-_deltaTime * 9.0);
  place += (wanted - place) * rate;
  pixels *= std::pow(wantedPixels / pixels, rate);

  //It never hangs quite still
  glm::dvec2 seen = place;
  if (!isCalm)
  {
    double height = walk.lock()->getPlate().w / 2.0;
    seen += glm::dvec2(std::sin(age * 1.7) * 0.05, std::sin(age * 2.6) * 0.09) * pixels / height;
  }

  //In the spiral the ball belongs to the room it hangs in, on its way to the one you point at
  PictureWalk::Place held = walk.lock()->locateIn(view, pointedRoom, seen);
  if (stand.mode == PictureWalk::PRINT)
  {
    held = walk.lock()->locate(view, seen);
  }
  room = held.room;
  distance = getPixels(1.0, glm::length(held.d)) / pixels;
  moveTo(getSightPoint(held.w, glm::clamp(distance, 0.4, DEPTH - 0.1)));
}

void PictureFireball::moveTo(glm::dvec3 _position)
{
  transform.lock()->setPosition(glm::vec3(_position));
}

/**********************************************************HOLDING*************************************************************************/

/**********************************************************FLYING*************************************************************************/

glm::dvec3 PictureFireball::findTarget(glm::dvec2 _w)
{
  //All of the line of sight, down to a little behind the opening in the far wall
  glm::dvec3 from = getSightPoint(_w, 0.3);
  glm::dvec3 to = getSightPoint(_w, DEPTH + 0.02);
  return glm::mix(from, to, rooms->findHit(room, from, to, TOUCH));
}

glm::dvec3 PictureFireball::getWay(double _time)
{
  return start + speed * _time + pull * _time * _time / 2.0;
}

bool PictureFireball::getIsWayFree()
{
  glm::dvec3 last = start;
  for (int i = 1; i <= 24; i++)
  {
    glm::dvec3 next = getWay(wayTime * 0.97 * i / 24.0);
    if (rooms->findHit(room, last, next, TOUCH) < 1.0)
    {
      return false;
    }
    last = next;
  }
  return true;
}

void PictureFireball::fly(double _deltaTime)
{
  double left = _deltaTime;
  while (left > 0.0 && phase == FLYING)
  {
    double fastest = glm::length(speed) + glm::length(pull) * (flightTime + left);
    double step = std::min(left, STEP / fastest);
    left -= step;
    flightTime += step;
    moveTo(getWay(flightTime));

    collision.lock()->setIsFixed(false);
    collision.lock()->onTick();
    collision.lock()->setIsFixed(true);
    glm::dvec3 push = glm::dvec3(collision.lock()->getPush());
    if (push != glm::dvec3(0.0) || flightTime > wayTime + 0.5)
    {
      moveTo(getWay(flightTime));
      burst(push);
      age = left;
    }
    else if (getWay(flightTime).z <= 0.0)
    {
      goThrough();
    }
  }
}

void PictureFireball::goThrough()
{
  //The next room is a third of this one on the screen, and the opening is 1.65 m from the viewer there. On the screen
  //nothing may jump: not where it is, how big it is, nor how fast either of them changes
  double scale = std::exp(-PictureWalk::LS);
  double distance = DEPTH * scale;
  glm::dvec2 head = walk.lock()->getHead();
  glm::dvec3 position = getWay(flightTime);
  glm::dvec3 move = speed + pull * flightTime;
  glm::dvec2 across = glm::dvec2(position.x, position.y - EYE);
  glm::dvec2 onScreen = glm::dvec2(move) + (across - head) * move.z / DEPTH;

  room = PictureMaths::wrap(room + 1, PictureWalk::ROOMS);
  sight /= scale;
  passed++;
  start = getSightPoint(getSight(glm::dvec3(position.x, position.y, 0.0)) / scale, distance);
  speed.z = move.z * scale;
  glm::dvec2 acrossNow = glm::dvec2(start.x, start.y - EYE);
  speed.x = onScreen.x - (acrossNow.x - head.x) * speed.z / distance;
  speed.y = onScreen.y - (acrossNow.y - head.y) * speed.z / distance;
  flightTime = 0.0;
  moveTo(start);
  PicturePage::tell(PicturePage::THROUGH, room);
  if (phase != FLYING)
  {
    return;
  }

  rooms->enter(room);
  target = findTarget(sight);
  wayTime = glm::clamp(glm::length(target - start) / SPEED, 0.12, 0.90);
  pull = 2.0 * (target - start - speed * wayTime) / (wayTime * wayTime);

  if (passed >= PictureWalk::ROOMS)
  {
    comeBack();
  }
}

void PictureFireball::comeBack()
{
  phase = RETURNING;
  flightTime = -0.30;
  room = homeRoom;
  if (stand.mode == PictureWalk::ROOM)
  {
    //Right in front of you
    homePlace = glm::dvec2(0.0);
    homeSight = walk.lock()->locateIn(walk.lock()->getView(), room, homePlace).w;
  }
  place = homePlace;
  moveTo(glm::dvec3(0.0, EYE, DEPTH + 1.0));
}

void PictureFireball::onTick()
{
  if (phase == NONE)
  {
    return;
  }
  Stand now = getStand();
  if (!getIsUndisturbed() || now.mode != stand.mode || now.room != stand.room || now.plate != stand.plate)
  {
    end();
    return;
  }
  if (!walk.lock()->getIsFresh())
  {
    return;
  }

  if (!isReady)
  {
    return;
  }
  if (isThrown == true && phase == HELD && age >= 0.2)
  {
    isThrown = false;
    launch();
    return;
  }

  double deltaTime = std::min(walk.lock()->getFrameTime(), 0.05);
  if (!isCalm)
  {
    walk.lock()->keepTime(deltaTime);
  }
  age += deltaTime;

  if (phase == HELD)
  {
    hold(deltaTime);
    return;
  }
  if (phase == FLYING)
  {
    fly(deltaTime);
  }
  else if (phase == RETURNING)
  {
    //From behind, over your shoulder, and against the glass that everything is written on
    flightTime += deltaTime;
    double t = glm::clamp(flightTime / 0.34, 0.0, 1.0);
    if (flightTime > 0.0)
    {
      glm::dvec3 beside = glm::dvec3(0.34, 0.20, 0.0) * (1.0 - t) * (1.0 - t);
      moveTo(getSightPoint(homeSight, glm::mix(0.10, homeDistance * 0.5, t)) + beside);
    }
    if (t >= 1.0)
    {
      burst(glm::dvec3(0.0));
      age = 0.0;
    }
  }
  else if (phase == BURNING)
  {
    burn(deltaTime);
  }
  if (phase == NONE)
  {
    return;
  }

  //Where that is on the page
  PictureWalk::View view = walk.lock()->getView();
  glm::dvec3 position = glm::dvec3(transform.lock()->getPosition());
  if (position.z < DEPTH - 0.05)
  {
    if (phase != RETURNING)
    {
      place = walk.lock()->findPlace(view, room, getSight(position), place);
    }
    pixels = getPixels(DEPTH - position.z, glm::length(walk.lock()->locateIn(view, room, place).d));
  }

  //Too small to see, so it has gone all the way around
  if (phase == FLYING && passed > 0 && pixels < 1.5)
  {
    comeBack();
  }
}

/**********************************************************FLYING*************************************************************************/

/**********************************************************BURNING*************************************************************************/

void PictureFireball::burst(glm::dvec3 _push)
{
  bool isBack = phase == RETURNING;
  phase = BURNING;
  age = 0.0;

  //On the surface of what it hit, on the side it came from
  glm::dvec3 position = glm::dvec3(transform.lock()->getPosition());
  if (_push != glm::dvec3(0.0))
  {
    position -= glm::normalize(_push) * (TOUCH - 0.02);
    moveTo(position);
  }

  PictureWalk::View view = walk.lock()->getView();
  if (!isBack)
  {
    place = walk.lock()->findPlace(view, room, getSight(position), place);
  }
  pixels = getPixels(DEPTH - position.z, glm::length(walk.lock()->locateIn(view, room, place).d));
  gapRadius = glm::clamp(pixels * 6.5, 30.0, walk.lock()->getPlate().w * 0.36);

  if (isBack == true)
  {
    PicturePage::tell(PicturePage::BACK, room);
  }
  else
  {
    PicturePage::tell(PicturePage::HIT, room);
  }
}

void PictureFireball::burn(double _deltaTime)
{
  if (age >= LIFE)
  {
    end();
  }
}

void PictureFireball::appear()
{
  //Through every opening on this line of sight, to the first thing behind them
  phase = FLYING;
  target = findTarget(sight);
  while (target.z <= 0.0 && passed < PictureWalk::ROOMS)
  {
    room = PictureMaths::wrap(room + 1, PictureWalk::ROOMS);
    sight *= std::exp(PictureWalk::LS);
    target = findTarget(sight);
    passed++;
  }
  place = pointer;
  moveTo(target);
  burst(glm::dvec3(0.0));
}

/**********************************************************BURNING*************************************************************************/

std::vector<PictureRooms::Box> PictureFireball::getBoxes(int _room)
{
  return rooms->getBoxes(_room);
}

PictureFireball::Phase PictureFireball::getPhase()
{
  return phase;
}

bool PictureFireball::getIsArmed()
{
  return phase == HELD && !isThrown;
}

bool PictureFireball::getIsActive()
{
  return phase != NONE;
}

int PictureFireball::getRoom()
{
  if (phase == NONE)
  {
    return -1;
  }
  return room;
}

glm::vec3 PictureFireball::getPosition()
{
  return transform.lock()->getPosition();
}

glm::vec3 PictureFireball::getMove()
{
  if (phase != FLYING)
  {
    return glm::vec3(0.0f);
  }
  return glm::vec3(speed + pull * flightTime);
}

float PictureFireball::getSize()
{
  if (phase == NONE || phase == BURNING)
  {
    return 0.0f;
  }
  if (phase == HELD && !isCalm)
  {
    return RADIUS * PictureMaths::ease(-0.1, 0.35, age);
  }
  return RADIUS;
}

float PictureFireball::getLight()
{
  if (phase == NONE)
  {
    return 0.0f;
  }
  if (phase == RETURNING)
  {
    return PictureMaths::ease(-0.10, 0.10, flightTime);
  }
  if (phase == HELD && !isCalm)
  {
    return PictureMaths::ease(-0.1, 0.35, age);
  }
  if (phase == BURNING && isCalm == true)
  {
    return 1.5f;
  }
  if (phase == BURNING)
  {
    double rise = glm::mix(1.0, 3.0, glm::clamp(age / 0.05, 0.0, 1.0));
    return rise * std::exp(-std::max(age - 0.05, 0.0) * 1.9) * (1.0 - PictureMaths::ease(1.8, LIFE - 0.2, age));
  }
  return 1.0f;
}

float PictureFireball::getBurst()
{
  //A burst is all motion, so without it there is only the light
  if (phase != BURNING || isCalm == true)
  {
    return -1.0f;
  }
  return age;
}

glm::dvec2 PictureFireball::getPlace()
{
  return walk.lock()->toPage(place);
}

float PictureFireball::getGap()
{
  if (phase != BURNING)
  {
    return 0.0f;
  }
  if (isCalm == true)
  {
    return gapRadius;
  }
  double open = 1.0 - std::pow(1.0 - glm::clamp(age / 0.18, 0.0, 1.0), 3.0);
  return gapRadius * open * (1.0 - PictureMaths::ease(0.9, LIFE - 0.1, age));
}

float PictureFireball::getHeat()
{
  if (phase != BURNING)
  {
    return 0.0f;
  }
  if (isCalm == true)
  {
    return 0.6f;
  }
  return std::exp(-age * 0.9) * (1.0 - PictureMaths::ease(2.4, LIFE, age));
}

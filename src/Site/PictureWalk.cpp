#include "PictureWalk.h"
#include "PictureMaths.h"
#include "PicturePage.h"

#include <glm/gtc/constants.hpp>

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

const double PictureWalk::LS = std::log(256.0) / 5.0;
const double PictureWalk::SPIN = PictureWalk::LS / 26.0;

//The picture's edges, the same as in picture.frag
const glm::dvec2 PictureWalk::EDGE_MIN = glm::dvec2(-1.04, -0.70);
const glm::dvec2 PictureWalk::EDGE_MAX = glm::dvec2(0.96, 0.62);

const double PictureWalk::BETA = PictureWalk::LS * PictureWalk::ROOMS / (2.0 * glm::pi<double>());
const double PictureWalk::PHI = 0.58;

//The big monitor, the same as in picture.frag: x from the middle of the room, y from the floor, z from the far wall
const glm::dvec3 PictureWalk::MONITOR = glm::dvec3(-1.32, 1.47, 1.05);
const glm::dvec2 PictureWalk::MONITOR_SIZE = glm::dvec2(0.68, 0.425);
const double PictureWalk::MONITOR_ANGLE = 0.30;
const double PictureWalk::FLOOR = -1.28;
const double PictureWalk::EYE_DISTANCE = 5.0;
const double PictureWalk::WALL_SCALE = 3.6;

//Where your head is in front of it. From here it has almost the proportions of the desktop, and its middle is at eye level.
//Further to the left the picture on the wall would cover its right edge, see "may stand in front" in picture.frag
const glm::dvec2 PictureWalk::MONITOR_HEAD = glm::dvec2(-0.45, 0.19);
const double PictureWalk::ZOOM_SECONDS = 1.2;
const double PictureWalk::THING_SECONDS = 1.1;

void PictureWalk::onInitialise()
{
  core = getCore();
  window = glm::dvec2(1.0);
  plate = glm::dvec4(0.0, 0.0, 1.0, 1.0);
  isCalm = false;
  isWeak = false;
  isMoving = false;
  isTimeRunning = false;
  isFresh = false;
  hasSlept = true;
  hasWoken = true;
  lastTime = 0.0;
  frameTime = 0.0;
  goal = GOAL_MONITOR;
  nextGoal = GOAL_NONE;
  highlighted = 0;
  highlightNow = 0.0;
  highlightWanted = 0.0;

#ifndef __EMSCRIPTEN__
  state.iris = 0.0;
  show(PRINT, 0);
#endif
}

void PictureWalk::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
}

double PictureWalk::getTime()
{
#ifdef __EMSCRIPTEN__
  //When this frame began, which is steadier than the time it is now. The page may know it even better
  return EM_ASM_DOUBLE({ return Module['frameTime'] ?? document.timeline.currentTime ?? performance.now(); }) / 1000.0;
#else
  return (double)SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency();
#endif
}

#ifndef __EMSCRIPTEN__
void PictureWalk::followWindow()
{
  glm::dvec2 size = glm::dvec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight());
  if (size != window)
  {
    window = size;
    plate = glm::dvec4(18.0, 18.0, size.x - 36.0, size.y - 36.0);
    wake(false);
  }

  std::shared_ptr<olivera::Mouse> mouse = core.lock()->getMouse();
  if (mouse->getMouseState() == true)
  {
    look(glm::clamp(mouse->getXCoordinate() / size.x, 0.0, 1.0) * 2.0 - 1.0, 1.0 - glm::clamp(mouse->getYCoordinate() / size.y, 0.0, 1.0) * 2.0);
  }
  push(mouse->takeScroll() * -60.0);
}
#endif

void PictureWalk::onTick()
{
  isFresh = false;
#ifndef __EMSCRIPTEN__
  followWindow();
#endif
  if (state.mode == OFF)
  {
    return;
  }

  double now = getTime();
  if (hasSlept == true)
  {
    lastTime = now - 1.0 / 60.0;
    hasSlept = false;
  }

#ifdef __EMSCRIPTEN__
  //The same moment as before, so there is nothing to do
  if (now <= lastTime)
  {
    return;
  }
#else
  //60 a second is plenty. The page sees to that itself, see engine.js there
  if (now - lastTime < 1.0 / 75.0)
  {
    return;
  }
#endif

  frameTime = now - lastTime;
  lastTime = now;
  isFresh = true;
  step(std::min(frameTime, 0.05));
}

PictureWalk::State* PictureWalk::getState()
{
  return &state;
}

void PictureWalk::setLayout(glm::dvec2 _window, glm::dvec4 _plate)
{
  window = _window;
  plate = _plate;
}

void PictureWalk::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

void PictureWalk::setIsWeak(bool _isWeak)
{
  isWeak = _isWeak;
}

void PictureWalk::setHasSlept(bool _hasSlept)
{
  hasSlept = _hasSlept;
}

void PictureWalk::wake(bool _hasSlept)
{
  hasWoken = true;
  if (_hasSlept == true)
  {
    hasSlept = true;
  }
}

/**********************************************************VIEWS*************************************************************************/

double PictureWalk::rectNorm(glm::dvec2 _w)
{
  return std::max(std::max(_w.x / EDGE_MAX.x, _w.x / EDGE_MIN.x), std::max(_w.y / EDGE_MAX.y, _w.y / EDGE_MIN.y));
}

double PictureWalk::getAspect()
{
  return plate.z / plate.w;
}

bool PictureWalk::getIsTall()
{
  return getAspect() < 1.15;
}

double PictureWalk::getReach()
{
  //How much of the plate the loop should fill
  return std::min(1.0, getAspect() * 0.74);
}

double PictureWalk::getHoleRadius()
{
  return glm::clamp(0.118 * plate.w / 2.0, 46.0, 78.0) / (plate.w / 2.0);
}

double PictureWalk::getFullHole()
{
  double x = std::max(plate.x + plate.z / 2.0, window.x - plate.x - plate.z / 2.0);
  double y = std::max(plate.y + plate.w / 2.0, window.y - plate.y - plate.w / 2.0);
  return 1.25 * std::hypot(x, y) / (plate.w / 2.0);
}

double PictureWalk::getIrisZoom()
{
  return PictureMaths::ease(0.0, 1.0, state.iris) * std::log(getFullHole() / getHoleRadius());
}

double PictureWalk::getCloseness()
{
  double closeness = PictureMaths::ease(0.0, 1.0, state.zoom);
  if (state.mode == DIVE)
  {
    //Turn away from the monitor while rising out of the room
    closeness *= PictureMaths::ease(0.0, 1.0, currentDive.t);
  }
  return closeness;
}

glm::dvec2 PictureWalk::getHead()
{
  return glm::mix(glm::dvec2(state.camX, state.camY), getGoalHead(), getCloseness());
}

PictureWalk::View PictureWalk::getTwistedView(bool _isPlain)
{
  double s = std::log(getReach());
  if (!_isPlain)
  {
    s += getIrisZoom();
  }

  View view;
  view.al = glm::dvec2(1.0, -BETA);
  view.pa = glm::dvec2(0.6, -0.5);
  view.wa = PictureMaths::exponential(glm::dvec2(state.tau - s, PHI + BETA * s) + PictureMaths::multiply(view.al, PictureMaths::logarithm(view.pa)));
  view.dc = PictureMaths::divide(PictureMaths::multiply(view.al, view.wa), view.pa);

  double level = std::floor(-std::log(rectNorm(view.wa)) / LS);
  double scale = std::exp(level * LS);
  view.wa *= scale;
  view.dc *= scale;
  view.base = PictureMaths::wrap((int)level, ROOMS);
  view.pass = glm::dvec2(1.0);
  return view;
}

PictureWalk::View PictureWalk::getPlainView(glm::dvec2 _size)
{
  glm::dvec4 realPlate = plate;
  plate = glm::dvec4(0.0, 0.0, _size);
  View view = getTwistedView(true);
  plate = realPlate;
  return view;
}

glm::dvec2 PictureWalk::project(glm::dvec3 _point, glm::dvec2 _head)
{
  return (_head + (glm::dvec2(_point.x, _point.y + FLOOR) - _head) * EYE_DISTANCE / (EYE_DISTANCE - _point.z)) / WALL_SCALE;
}

glm::dvec2 PictureWalk::getGoalHead()
{
  if (goal == GOAL_MONITOR)
  {
    return MONITOR_HEAD;
  }
  return PictureThings::getHead(goal);
}

void PictureWalk::getGoalFit(double _furthest, double &_scale, glm::dvec2 &_center)
{
  if (goal == GOAL_MONITOR)
  {
    //In the middle, as big as it fits
    glm::dvec2 topLeft = projectMonitor(-1.0, 1.0, MONITOR_HEAD);
    glm::dvec2 bottomLeft = projectMonitor(-1.0, -1.0, MONITOR_HEAD);
    glm::dvec2 bottomRight = projectMonitor(1.0, -1.0, MONITOR_HEAD);
    glm::dvec2 half = (glm::dvec2(bottomRight.x, topLeft.y) - bottomLeft) / 2.0;
    _scale = std::max(half.x / getAspect(), half.y) / 0.93;
    _center = bottomLeft + half;
    return;
  }

  //As big as it fits next to its film
  glm::dvec2 low = glm::dvec2(1e9);
  glm::dvec2 high = glm::dvec2(-1e9);
  for (glm::dvec3 corner : PictureThings::getShownCorners(goal, getAspect()))
  {
    glm::dvec2 w = project(corner, getGoalHead());
    low = glm::min(low, w);
    high = glm::max(high, w);
  }
  PictureThings::Area rest = PictureThings::getRest(goal, getAspect());
  glm::dvec2 size = (high - low) / (rest.high - rest.low);
  _scale = std::max(size.x, size.y);

  //Always closer than you were, also where the picture is much wider than high
  _scale = std::min(_scale, _furthest * 0.8);
  _center = (low + high) / 2.0 - (rest.low + rest.high) / 2.0 * _scale;

  //But don't look past the edge of the room, if there is enough of it
  glm::dvec2 half = glm::dvec2(getAspect(), 1.0) * _scale;
  for (int i = 0; i < 2; i++)
  {
    if (half[i] * 2.0 < EDGE_MAX[i] - EDGE_MIN[i])
    {
      _center[i] = glm::clamp(_center[i], EDGE_MIN[i] + half[i], EDGE_MAX[i] - half[i]);
    }
  }
}

glm::dvec2 PictureWalk::projectMonitor(double _x, double _y, glm::dvec2 _head)
{
  //x and y go from -1 to 1 over the monitor
  double u = _x * MONITOR_SIZE.x;
  glm::dvec2 corner = glm::dvec2(MONITOR.x + u * std::cos(MONITOR_ANGLE), MONITOR.y + _y * MONITOR_SIZE.y + FLOOR);
  double z = MONITOR.z - u * std::sin(MONITOR_ANGLE);
  return (_head + (corner - _head) * EYE_DISTANCE / (EYE_DISTANCE - z)) / WALL_SCALE;
}

void PictureWalk::getFit(double &_scale, glm::dvec2 &_center, double &_pass)
{
  //Straight on. Wide screens are filled by the room, tall ones show it hanging on the last room's wall
  double aspect = getAspect();
  glm::dvec2 size = EDGE_MAX - EDGE_MIN;
  _center = (EDGE_MAX + EDGE_MIN) / 2.0;
  _scale = std::min(size.x / (2.0 * aspect), size.y / 2.0);
  _pass = 0.0;
  if (getIsTall() == true)
  {
    _scale = size.x / (2.0 * aspect) * 0.86;
    _center.y -= 0.42 * _scale;
    _pass = 1.0;
  }

  double closeness = PictureMaths::ease(0.0, 1.0, state.zoom);
  if (closeness <= 0.0)
  {
    return;
  }

  double scale;
  glm::dvec2 middle;
  getGoalFit(_scale, scale, middle);

  //Closer by the same factor every moment, straight towards it
  double current = std::exp(glm::mix(std::log(_scale), std::log(scale), closeness));
  double way = closeness;
  if (std::abs(_scale - scale) > 1e-6)
  {
    way = (_scale - current) / (_scale - scale);
  }
  _center = glm::mix(_center, middle, way);
  _scale = current;
  _pass *= 1.0 - closeness;
}

PictureWalk::View PictureWalk::getStraightView(int _room, double _u)
{
  double scale, pass;
  glm::dvec2 center;
  getFit(scale, center, pass);

  double k = std::exp(-LS * _u);
  View view;
  view.wa = glm::dvec2(0.5, -0.4);
  view.pa = (view.wa / k - center) / scale;
  view.dc = glm::dvec2(scale * k, 0.0);
  view.al = glm::dvec2(1.0, 0.0);
  view.base = _room;
  view.pass = glm::dvec2(pass, 1.0 - (1.0 - pass) * PictureMaths::ease(0.25, 0.85, _u));
  return view;
}

PictureWalk::Place PictureWalk::locate(View _view, glm::dvec2 _p)
{
  glm::dvec2 q = glm::dvec2(1.0, 0.0) + PictureMaths::multiply(_p - _view.pa, PictureMaths::divide(_view.dc, PictureMaths::multiply(_view.al, _view.wa)));
  glm::dvec2 l = PictureMaths::logarithm(q);
  glm::dvec2 w = PictureMaths::multiply(_view.wa, PictureMaths::exponential(PictureMaths::multiply(_view.al, l)));
  double level = std::floor(-std::log(std::max(rectNorm(w), 1e-9)) / LS);
  double scale = std::exp(level * LS);

  Place place;
  place.level = (int)level;
  place.room = PictureMaths::wrap(_view.base + (int)level, ROOMS);
  place.w = w * scale;
  place.d = PictureMaths::multiply(_view.dc, PictureMaths::exponential(PictureMaths::multiply(_view.al - glm::dvec2(1.0, 0.0), l))) * scale;
  return place;
}

PictureWalk::Place PictureWalk::locateIn(View _view, int _room, glm::dvec2 _p)
{
  Place place = locate(_view, _p);
  int deeper = PictureMaths::wrap(place.room - _room + (ROOMS - 1) / 2, ROOMS) - (ROOMS - 1) / 2;
  if (_view.al.y == 0.0)
  {
    //Straight on every room is there only once, and the middle is many rooms away
    deeper = place.level - PictureMaths::wrap(_room - _view.base, ROOMS);
  }
  double scale = std::exp(-LS * deeper);
  place.room = _room;
  place.w *= scale;
  place.d *= scale;
  return place;
}

glm::dvec2 PictureWalk::findPlace(View _view, int _room, glm::dvec2 _w, glm::dvec2 _close)
{
  for (int i = 0; i < 12; i++)
  {
    Place place = locateIn(_view, _room, _close);
    glm::dvec2 step = PictureMaths::divide(_w - place.w, place.d);
    double furthest = 0.25 * glm::length(_close) + 0.02;
    if (_view.al.y == 0.0)
    {
      furthest = 1e9;
    }
    _close += step * std::min(1.0, furthest / std::max(glm::length(step), 1e-12));
    if (glm::length(step) < 1e-7)
    {
      break;
    }
  }
  return _close;
}

PictureWalk::Dive PictureWalk::planDive(glm::dvec2 _p)
{
  //From the twisted view into a room. Close in on the spot until the middle of the
  //twist is off screen, let the twist go while nobody can see its seam, pull back
  Place place = locate(getTwistedView(false), _p);
  double scale, pass;
  glm::dvec2 center;
  getFit(scale, center, pass);

  Dive dive;
  dive.room = place.room;
  dive.wa = place.w;
  dive.p0 = _p;
  dive.p1 = (place.w - center) / scale;
  dive.l0 = PictureMaths::logarithm(place.d);
  dive.l1 = std::log(scale);
  dive.pass = pass;
  double reach = std::hypot(getAspect(), 1.0) + std::max(glm::length(_p), glm::length(dive.p1)) + 0.15;
  dive.lm = std::min(std::min(dive.l0.x, dive.l1), std::log(glm::length(place.w) / reach)) - 0.08;
  return dive;
}

PictureWalk::Dive PictureWalk::getDive()
{
  return currentDive;
}

PictureWalk::View PictureWalk::getDivingView(Dive _dive, double _t)
{
  double k = PictureMaths::ease(0.355, 0.575, _t);
  double l = _dive.l0.x + (_dive.lm - _dive.l0.x) * PictureMaths::ease(0.0, 0.47, _t) + (_dive.l1 - _dive.lm) * PictureMaths::ease(0.47, 1.0, _t);

  View view;
  view.wa = _dive.wa;
  view.pa = glm::mix(_dive.p0, _dive.p1, PictureMaths::ease(0.05, 0.95, _t));
  view.al = glm::dvec2(1.0, -BETA * (1.0 - k));
  view.dc = PictureMaths::exponential(glm::dvec2(l, _dive.l0.y * (1.0 - PictureMaths::ease(0.0, 0.6, _t))));
  view.base = _dive.room;
  view.pass = glm::dvec2(glm::mix(1.0, _dive.pass, PictureMaths::ease(0.45, 0.85, _t)), 1.0);
  return view;
}

glm::dvec3 PictureWalk::getDivingHole(Dive _dive, double _t)
{
  if (_t >= 0.45)
  {
    return glm::dvec3(0.0);
  }
  View view = getDivingView(_dive, _t);
  double l = _dive.l0.x + (_dive.lm - _dive.l0.x) * PictureMaths::ease(0.0, 0.47, _t);
  glm::dvec2 center = view.pa - PictureMaths::divide(PictureMaths::multiply(view.al, view.wa), view.dc);
  return glm::dvec3(center, getHoleRadius() * std::exp(_dive.l0.x - l));
}

PictureWalk::View PictureWalk::getView()
{
  if (state.mode == DIVE)
  {
    return getDivingView(currentDive, currentDive.t);
  }
  if (state.mode == ROOM)
  {
    return getStraightView((int)state.room, state.u);
  }
  return getTwistedView(false);
}

glm::dvec3 PictureWalk::getHole()
{
  if (state.mode == DIVE)
  {
    return getDivingHole(currentDive, currentDive.t);
  }
  if (state.mode == ROOM)
  {
    return glm::dvec3(0.0, 0.0, getFullHole() * PictureMaths::ease(0.0, 1.0, state.iris));
  }
  return glm::dvec3(0.0, 0.0, getHoleRadius() * (1.0 + 0.16 * state.swell) * std::exp(getIrisZoom()));
}

glm::dvec4 PictureWalk::getPlate()
{
  return plate;
}

glm::dvec2 PictureWalk::getWindow()
{
  return window;
}

glm::dvec2 PictureWalk::toPlate(glm::dvec2 _page)
{
  return glm::dvec2(_page.x - plate.x - plate.z / 2.0, plate.y + plate.w / 2.0 - _page.y) / (plate.w / 2.0);
}

glm::dvec2 PictureWalk::toPage(glm::dvec2 _p)
{
  return glm::dvec2(plate.x + plate.z / 2.0 + _p.x * plate.w / 2.0, plate.y + plate.w / 2.0 - _p.y * plate.w / 2.0);
}

bool PictureWalk::getIsAtMonitor(int _depth)
{
  return getIsStandingIn(CONTROL - _depth);
}

bool PictureWalk::getIsStandingIn(int _room)
{
  return state.mode == ROOM && state.u == 0.0 && state.ut == 0.0 && (int)state.room == PictureMaths::wrap(_room, ROOMS);
}

bool PictureWalk::getIsAtFlame(int _depth)
{
  if (isCalm == true || isWeak == true || (_depth > 0 && state.zoom > 0.0))
  {
    return false;
  }
  return getIsStandingIn(JOURNEY - _depth);
}

glm::dvec2 PictureWalk::getPagePoint(View _view, glm::dvec2 _w)
{
  //Only for a straight view
  return toPage(_view.pa + (_w - _view.wa) / _view.dc.x);
}

std::vector<glm::dvec2> PictureWalk::getPictureOnWall()
{
  View view = getView();
  double scale = std::exp(-LS);
  return { getPagePoint(view, EDGE_MIN * scale), getPagePoint(view, EDGE_MAX * scale) };
}

std::vector<glm::dvec2> PictureWalk::getMonitor(int _depth)
{
  View view = getView();
  glm::dvec2 head = getHead();
  double scale = std::exp(-LS * _depth);
  std::vector<glm::dvec2> corners;
  for (int i = 0; i < 4; i++)
  {
    double x = -1.0;
    double y = -1.0;
    if (i == 1 || i == 2)
    {
      x = 1.0;
    }
    if (i < 2)
    {
      y = 1.0;
    }
    glm::dvec2 w = projectMonitor(x, y, head) * scale;
    corners.push_back(getPagePoint(view, w));
  }
  return corners;
}

bool PictureWalk::getIsAtThings()
{
  return getIsStandingIn(PictureThings::ROOM);
}

int PictureWalk::findThing(glm::dvec2 _page)
{
  if (!getIsAtThings() || _page.x < plate.x || _page.y < plate.y || _page.x > plate.x + plate.z || _page.y > plate.y + plate.w)
  {
    return -1;
  }
  glm::dvec2 w = locateIn(getView(), PictureThings::ROOM, toPlate(_page)).w;
  if (rectNorm(w) > 1.0)
  {
    //On a tall screen that is the room outside
    return -1;
  }

  //From your eye along the line of sight, to the far wall
  glm::dvec2 head = getHead();
  glm::dvec3 from = glm::dvec3(head.x, head.y - FLOOR, EYE_DISTANCE);
  glm::dvec3 way = glm::dvec3(w * WALL_SCALE - head, -EYE_DISTANCE);
  int found = -1;
  double nearest = 1.0;
  for (int i = 0; i < PictureThings::COUNT; i++)
  {
    glm::dvec3 middle = (PictureThings::getMiddle(i) - from) / way;
    glm::dvec3 half = glm::abs(PictureThings::getHalf(i) / way);
    double enters = std::max(std::max(middle.x - half.x, middle.y - half.y), middle.z - half.z);
    double leaves = std::min(std::min(middle.x + half.x, middle.y + half.y), middle.z + half.z);
    if (enters <= leaves && enters < nearest)
    {
      nearest = enters;
      found = i;
    }
  }
  return found;
}

glm::dvec4 PictureWalk::getThing(int _name)
{
  View view = getView();
  glm::dvec2 low = glm::dvec2(1e9);
  glm::dvec2 high = glm::dvec2(-1e9);
  for (glm::dvec3 corner : PictureThings::getCorners(_name))
  {
    glm::dvec2 page = getPagePoint(view, glm::clamp(project(corner, getHead()), EDGE_MIN, EDGE_MAX));
    low = glm::min(low, page);
    high = glm::max(high, page);
  }
  glm::dvec2 start = glm::dvec2(plate.x, plate.y);
  glm::dvec2 end = start + glm::dvec2(plate.z, plate.w);
  low = glm::clamp(low, start, end);
  high = glm::clamp(high, start, end);
  return glm::dvec4(low, high - low);
}

glm::dvec4 PictureWalk::getFilm(int _name)
{
  PictureThings::Area film = PictureThings::getFilm(_name, getAspect());
  glm::dvec2 topLeft = toPage(glm::dvec2(film.low.x, film.high.y));
  return glm::dvec4(topLeft, toPage(glm::dvec2(film.high.x, film.low.y)) - topLeft);
}

int PictureWalk::getHighlighted()
{
  return highlighted;
}

double PictureWalk::getHighlight()
{
  if (!getIsAtThings())
  {
    return 0.0;
  }
  return highlightNow * (1.0 - getCloseness());
}

int PictureWalk::at(glm::dvec2 _page, Place &_place)
{
  if (_page.x < plate.x || _page.y < plate.y || _page.x > plate.x + plate.z || _page.y > plate.y + plate.w)
  {
    return 0;
  }

  glm::dvec2 p = toPlate(_page);
  glm::dvec3 hole = getHole();
  if (hole.z > 0.0 && glm::length(p - glm::dvec2(hole)) < hole.z * 1.12)
  {
    return 1;
  }

  _place = locate(getView(), p);
  //Far in the picture hangs the room you stand in again, so the number of the room doesn't tell
  if (state.mode == ROOM && rectNorm(_place.w) <= 1.0 && _place.level != 0)
  {
    return 3;
  }
  return 2;
}

std::vector<glm::dvec3> PictureWalk::findSpots(const std::vector<glm::dvec3> &_previous, const unsigned char* _mask, int _columns, int _rows)
{
  View view = getTwistedView(false);
  double hole = getHoleRadius() * 1.7;
  double width = plate.z / _columns;
  double height = plate.w / _rows;

  std::vector<int> rooms(_columns * _rows, -1);
  for (int i = 0; i < _columns * _rows; i++)
  {
    glm::dvec2 p = toPlate(glm::dvec2(plate.x + (i % _columns + 0.5) * width, plate.y + (i / _columns + 0.5) * height));
    if (!_mask[i] && glm::length(p) >= hole)
    {
      rooms.at(i) = locate(view, p).room;
    }
  }

  //How far every cell is from the edge of its room. The border makes a cell outside count as another room
  int stride = _columns + 2;
  std::vector<glm::dvec3> spots;
  for (int room = 0; room < ROOMS; room++)
  {
    std::vector<int> distance(stride * (_rows + 2), 0);
    for (int y = 0; y < _rows; y++)
    {
      for (int x = 0; x < _columns; x++)
      {
        int k = (y + 1) * stride + x + 1;
        if (rooms.at(y * _columns + x) == room)
        {
          distance.at(k) = 1 + std::min(std::min(distance.at(k - 1), distance.at(k - stride)), std::min(distance.at(k - stride - 1), distance.at(k - stride + 1)));
        }
      }
    }
    for (int y = _rows - 1; y >= 0; y--)
    {
      for (int x = _columns - 1; x >= 0; x--)
      {
        int k = (y + 1) * stride + x + 1;
        if (distance.at(k) > 0)
        {
          distance.at(k) = std::min(distance.at(k), 1 + std::min(std::min(distance.at(k + 1), distance.at(k + stride)), std::min(distance.at(k + stride + 1), distance.at(k + stride - 1))));
        }
      }
    }

    //A little further from the edge isn't worth moving for
    double best = -1.0;
    glm::dvec3 spot = glm::dvec3(0.0);
    for (int y = 0; y < _rows; y++)
    {
      for (int x = 0; x < _columns; x++)
      {
        int k = (y + 1) * stride + x + 1;
        if (distance.at(k) == 0)
        {
          continue;
        }
        glm::dvec2 page = glm::dvec2(plate.x + (x + 0.5) * width, plate.y + (y + 0.5) * height);
        double score = distance.at(k);
        if (_previous.at(room).z > 0.0)
        {
          score -= glm::length(page - glm::dvec2(_previous.at(room))) / width * 0.10;
        }
        if (score > best)
        {
          best = score;
          spot = glm::dvec3(page, 1.0);
        }
      }
    }
    if (best <= 0.0)
    {
      spot.z = 0.0;
    }
    spots.push_back(spot);
  }
  return spots;
}

/**********************************************************VIEWS*************************************************************************/

/**********************************************************TIME*************************************************************************/

double PictureWalk::approach(double _stop, double _from, double _to, double _rate, double _deltaTime)
{
  if (std::abs(_to - _from) < _stop)
  {
    return _to;
  }
  isMoving = true;
  return _from + (_to - _from) * (1.0 - std::exp(-_deltaTime * _rate));
}

bool PictureWalk::stepJob(Job &_job, double &_value, double _deltaTime)
{
  if (!_job.isRunning)
  {
    return false;
  }
  isMoving = true;
  _job.t = std::min(1.0, _job.t + _deltaTime / _job.seconds);
  _value = glm::mix(_job.from, _job.to, _job.t);
  if (_job.t < 1.0)
  {
    return false;
  }
  _job.isRunning = false;
  return true;
}

void PictureWalk::step(double _deltaTime)
{
  isMoving = false;
  isTimeRunning = false;
  state.camX = approach(4e-4, state.camX, state.camTX, 5.0, _deltaTime);
  state.camY = approach(4e-4, state.camY, state.camTY, 5.0, _deltaTime);
  if (getCloseness() >= 1.0)
  {
    //In front of the monitor your head stays where it is
    isMoving = false;
  }
  state.hoverA = approach(4e-3, state.hoverA, state.hoverT, 9.0, _deltaTime);
  state.swell = approach(4e-3, state.swell, state.swellT, 10.0, _deltaTime);
  highlightNow = approach(4e-3, highlightNow, highlightWanted, 10.0, _deltaTime);

  if (state.mode == PRINT)
  {
    stepPrint(_deltaTime);
  }
  else if (state.mode == DIVE)
  {
    stepDive(_deltaTime);
  }
  else if (state.mode == ROOM)
  {
    stepRoom(_deltaTime);
  }

  if (stepJob(irisJob, state.iris, _deltaTime) == true)
  {
    PicturePage::tell(PicturePage::IRIS, 0);
  }
  if (stepJob(zoomJob, state.zoom, _deltaTime) == true)
  {
    if (nextGoal != GOAL_NONE)
    {
      goal = nextGoal;
      nextGoal = GOAL_NONE;
      startZoom(1.0);
    }
    else
    {
      PicturePage::tell(PicturePage::ZOOM, 0);
    }
  }
}

void PictureWalk::passTime(double _seconds)
{
  state.time += _seconds;
  isTimeRunning = isTimeRunning || _seconds > 0.0;
}

void PictureWalk::stepPrint(double _deltaTime)
{
  double wanted = state.drift;
  if (isCalm == true || isWeak == true)
  {
    wanted = 0.0;
  }
  state.driftNow += (wanted - state.driftNow) * (1.0 - std::exp(-_deltaTime * 2.5));
  state.vt *= std::exp(-_deltaTime * 3.2);
  double speed = state.vt - state.driftNow * SPIN;
  state.tau += speed * _deltaTime;
  if (std::abs(speed) > 2e-4)
  {
    isMoving = true;
    passTime(_deltaTime * state.driftNow);
  }
}

void PictureWalk::stepDive(double _deltaTime)
{
  isMoving = true;
  if (!isCalm)
  {
    passTime(_deltaTime);
  }
  double seconds = currentDive.seconds;
  if (isCalm == true)
  {
    seconds = 0.01;
  }
  currentDive.t = glm::clamp(currentDive.t + currentDive.direction * _deltaTime / seconds, 0.0, 1.0);

  if (currentDive.direction > 0.0 && currentDive.t >= 1.0)
  {
    state.mode = ROOM;
    state.room = currentDive.room;
    state.u = 0.0;
    state.ut = 0.0;
    PicturePage::tell(PicturePage::ROOM, currentDive.room);
  }
  else if (currentDive.direction < 0.0 && currentDive.t <= 0.0)
  {
    state.mode = PRINT;
    state.driftNow = 0.0;
    state.zoom = 0.0;
    PicturePage::tell(PicturePage::PRINT, 0);
  }
}

void PictureWalk::stepRoom(double _deltaTime)
{
  double before = state.u;
  double rate = 4.2;
  if (std::abs(state.ut - state.u) > 1.4)
  {
    rate = 2.1;
  }
  if (isCalm == true)
  {
    rate = 60.0;
  }
  state.u = approach(6e-4, state.u, state.ut, rate, _deltaTime);
  if (getIsAtFlame(0) || getIsAtFlame(1) || (state.u != state.ut && !isCalm))
  {
    passTime(_deltaTime);
  }

  while (state.u >= 0.9995)
  {
    state.u -= 1.0;
    state.ut -= 1.0;
    state.room = PictureMaths::wrap((int)state.room + 1, ROOMS);
    if (std::abs(state.u) < 6e-4)
    {
      state.u = 0.0;
    }
  }
  while (state.u < -1e-9)
  {
    state.u += 1.0;
    state.ut += 1.0;
    state.room = PictureMaths::wrap((int)state.room - 1, ROOMS);
  }

  if (before != state.u && state.u == state.ut && state.ut == std::floor(state.ut))
  {
    PicturePage::tell(PicturePage::ROOM, (int)state.room);
  }
}

/**********************************************************TIME*************************************************************************/

/**********************************************************MOVING*************************************************************************/

void PictureWalk::show(int _mode, int _room)
{
  state.mode = _mode;
  state.room = _room;
  state.u = 0.0;
  state.ut = 0.0;
  state.zoom = 0.0;
  zoomJob.isRunning = false;
  nextGoal = GOAL_NONE;
}

void PictureWalk::look(double _x, double _y)
{
  state.camTX = _x * 0.20;
  state.camTY = _y * 0.09;
}

void PictureWalk::hover(int _room, double _amount)
{
  state.hoverT = 0.0;
  if (_room >= 0)
  {
    state.hover = _room;
    state.hoverT = _amount;
  }
}

void PictureWalk::highlight(int _name)
{
  highlightWanted = 0.0;
  if (_name >= 0)
  {
    if (_name != highlighted)
    {
      highlighted = _name;
      highlightNow = 0.0;
    }
    highlightWanted = 1.0;
  }
}

int PictureWalk::dive(glm::dvec2 _p)
{
  currentDive = planDive(_p);
  state.mode = DIVE;
  state.hoverT = 0.0;
  return currentDive.room;
}

void PictureWalk::rise(glm::dvec2 _p)
{
  //The point is where this room shows in the twisted view
  zoomJob.isRunning = false;
  nextGoal = GOAL_NONE;
  Dive dive = planDive(_p);
  if (dive.room != (int)state.room || state.u != 0.0)
  {
    state.mode = PRINT;
    state.zoom = 0.0;
    PicturePage::tell(PicturePage::PRINT, 0);
    return;
  }
  currentDive = dive;
  currentDive.t = 1.0;
  currentDive.direction = -1.0;
  currentDive.seconds = 1.9;
  state.mode = DIVE;
}

void PictureWalk::walk(double _rooms)
{
  state.ut = std::floor(state.ut + 0.5) + _rooms;
  if (state.zoom > 0.0)
  {
    moveZoom(0.0);
  }
}

void PictureWalk::push(double _distance)
{
  if (state.mode == PRINT)
  {
    state.vt = glm::clamp(state.vt - _distance * 0.0032, -2.6, 2.6);
  }
  else if (state.mode == ROOM && state.zoom == 0.0)
  {
    state.ut += _distance / 620.0;
  }
}

void PictureWalk::rest(double _direction)
{
  if (state.mode != ROOM || state.ut == std::floor(state.ut))
  {
    return;
  }
  if (_direction > 0.0)
  {
    state.ut = std::ceil(state.ut - 0.14);
  }
  else if (_direction < 0.0)
  {
    state.ut = std::floor(state.ut + 0.14);
  }
  else
  {
    state.ut = std::floor(state.ut + 0.5);
  }
}

void PictureWalk::moveIris(double _to, double _seconds)
{
  irisJob.isRunning = true;
  irisJob.from = state.iris;
  irisJob.to = _to;
  irisJob.t = 0.0;
  irisJob.seconds = _seconds;
  if (isCalm == true)
  {
    irisJob.seconds = 0.01;
  }
}

bool PictureWalk::moveZoom(double _to)
{
  if (_to > 0.0)
  {
    return goTo(GOAL_MONITOR, _to);
  }
  return goTo(goal, _to);
}

bool PictureWalk::moveToThing(int _name, double _to)
{
  if (_to > 0.0)
  {
    return goTo(_name, _to);
  }
  return goTo(goal, _to);
}

bool PictureWalk::goTo(int _goal, double _to)
{
  zoomJob.isRunning = false;
  nextGoal = GOAL_NONE;
  int goalRoom = CONTROL;
  if (_goal != GOAL_MONITOR)
  {
    goalRoom = PictureThings::getRoom(_goal);
  }
  if (state.mode != ROOM || (_goal == goal && _to == state.zoom) || (_to == 0.0 && state.zoom == 0.0) || (_to > 0.0 && (int)state.room != goalRoom))
  {
    return false;
  }
  if (_to > 0.0)
  {
    state.ut = 0.0;
  }

  if (_goal != goal && state.zoom > 0.0)
  {
    //From one thing to another by way of the room
    nextGoal = _goal;
    startZoom(0.0);
    return true;
  }
  goal = _goal;
  startZoom(_to);
  return true;
}

void PictureWalk::startZoom(double _to)
{
  zoomJob.isRunning = true;
  zoomJob.from = state.zoom;
  zoomJob.to = _to;
  zoomJob.t = 0.0;
  zoomJob.seconds = THING_SECONDS * std::abs(_to - state.zoom);
  if (goal == GOAL_MONITOR)
  {
    zoomJob.seconds = ZOOM_SECONDS * std::abs(_to - state.zoom);
  }
  if (isCalm == true)
  {
    zoomJob.seconds = 0.01;
  }
}

void PictureWalk::turn(double _deltaTime)
{
  if (!isCalm)
  {
    state.tau -= _deltaTime * SPIN;
  }
  passTime(_deltaTime);
}

void PictureWalk::keepTime(double _deltaTime)
{
  if (state.mode == PRINT)
  {
    passTime(_deltaTime * (1.0 - state.driftNow));
  }
  else if (!isTimeRunning)
  {
    passTime(_deltaTime);
  }
}

/**********************************************************MOVING*************************************************************************/

bool PictureWalk::getIsFresh()
{
  return isFresh;
}

bool PictureWalk::getIsTimeRunning()
{
  return isTimeRunning;
}

bool PictureWalk::getIsMoving()
{
  return isMoving;
}

bool PictureWalk::takeHasWoken()
{
  bool hadWoken = hasWoken;
  hasWoken = false;
  return hadWoken;
}

double PictureWalk::getFrameTime()
{
  return frameTime;
}
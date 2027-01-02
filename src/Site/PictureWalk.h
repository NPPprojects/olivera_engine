#ifndef PICTUREWALK_H
#define PICTUREWALK_H

#include "PictureOrder.h"
#include "PictureThings.h"

#include <olivera/olivera.h>

#include <vector>

//Where you are in the picture, and how you move through it.
//
//Every view, twisted or straight, is one conformal map, described at an anchor:
//  w(p) = wa * (1 + (p - pa) * dc / (al * wa)) ^ al
//p is a point on screen, w a point in room base. al = 1 is a straight room.
//al = 1 - i * BETA is Print Gallery: one lap makes everything 256 times bigger. Here a lap is all the
//rooms, each about a third of the last, so it is 3 ^ ROOMS.
class PictureWalk : public olivera::Component
{

public:
  enum Mode
  {
    OFF,
    PRINT,
    DIVE,
    ROOM
  };

  //The page reads and writes these where they are, print.js has their names in the same order
  struct State
  {
    double mode = OFF;
    double tau = -2.1;
    double vt = 0.0;
    double drift = 1.0;
    double driftNow = 0.0;
    double room = 0.0;
    double u = 0.0;
    double ut = 0.0;
    double camX = 0.0;
    double camY = 0.0;
    double camTX = 0.0;
    double camTY = 0.0;
    double hover = -1.0;
    double hoverA = 0.0;
    double hoverT = 0.0;
    double iris = 1.0;
    double swell = 0.0;
    double swellT = 0.0;
    double time = 0.0;
    double zoom = 0.0;
  };

  struct View
  {
    glm::dvec2 wa = glm::dvec2(0.0);
    glm::dvec2 pa = glm::dvec2(0.0);
    glm::dvec2 dc = glm::dvec2(0.0);
    glm::dvec2 al = glm::dvec2(0.0);
    glm::dvec2 pass = glm::dvec2(0.0);
    int base = 0;
  };

  //Which room is at a point, where in it, and room units per screen unit there. The level counts how many rooms deeper
  //than the one of the view that is
  struct Place
  {
    glm::dvec2 w = glm::dvec2(0.0);
    glm::dvec2 d = glm::dvec2(0.0);
    int room = 0;
    int level = 0;
  };

  struct Dive
  {
    glm::dvec2 wa = glm::dvec2(0.0);
    glm::dvec2 p0 = glm::dvec2(0.0);
    glm::dvec2 p1 = glm::dvec2(0.0);
    glm::dvec2 l0 = glm::dvec2(0.0);
    double l1 = 0.0;
    double lm = 0.0;
    double pass = 0.0;
    int room = 0;

    double t = 0.0;
    double direction = 1.0;
    double seconds = 2.1;
  };

  void onInitialise();

  void onStart();

  void onTick();

  //The page

  State* getState();

  void setLayout(glm::dvec2 _window, glm::dvec4 _plate);

  void setIsCalm(bool _isCalm);

  void setIsWeak(bool _isWeak);

  void wake(bool _hasSlept);

  //Nothing was drawn for a while, so the next step isn't as long as it was
  void setHasSlept(bool _hasSlept);

  //Moving

  void show(int _mode, int _room);

  void look(double _x, double _y);

  void hover(int _room, double _amount);

  int dive(glm::dvec2 _p);

  void rise(glm::dvec2 _p);

  void walk(double _rooms);

  void push(double _distance);

  void rest(double _direction);

  void moveIris(double _to, double _seconds);

  //Up to the big monitor of the control room, or back from wherever you walked up to. Returns false if you are there
  //already, or can't go
  bool moveZoom(double _to);

  //The same for one of PictureThings in the gym
  bool moveToThing(int _name, double _to);

  //Point at one of them, or at none with -1
  void highlight(int _name);

  void turn(double _deltaTime);

  //Time goes on for something that burns, also where it usually stands still
  void keepTime(double _deltaTime);

  //Looking

  glm::dvec4 getPlate();

  //The size of the page
  glm::dvec2 getWindow();

  bool getIsTall();

  View getView();

  View getTwistedView(bool _isPlain);

  //The same on a plate of another size, with nothing in the middle
  View getPlainView(glm::dvec2 _size);

  View getStraightView(int _room, double _u);

  View getDivingView(Dive _dive, double _t);

  glm::dvec3 getHole();

  //The hole during a dive, with a radius of 0 when there is none
  glm::dvec3 getDivingHole(Dive _dive, double _t);

  glm::dvec2 getHead();

  Dive planDive(glm::dvec2 _p);

  Dive getDive();

  Place locate(View _view, glm::dvec2 _p);

  //The same, but measured in this room, also where the point is in one before or after it
  Place locateIn(View _view, int _room, glm::dvec2 _p);

  //The other way around: where a place in a room is on the plate. In the spiral it can be there more than once, this
  //is the one that you get to from a point close by
  glm::dvec2 findPlace(View _view, int _room, glm::dvec2 _w, glm::dvec2 _close);

  double rectNorm(glm::dvec2 _w);

  double getHoleRadius();

  glm::dvec2 toPlate(glm::dvec2 _page);

  glm::dvec2 toPage(glm::dvec2 _p);

  //Corners of the big monitor on the page, from the top left and clockwise. The rooms are counted from the one you
  //stand in: 0 for the control room itself, 1 when it hangs on the wall in front of you
  std::vector<glm::dvec2> getMonitor(int _depth);

  //The monitor is where you can see it, and you stand still
  bool getIsAtMonitor(int _depth);

  //You stand in the gym, where its things are
  bool getIsAtThings();

  //Which of them is under this point of the page, the nearest first, or -1
  int findThing(glm::dvec2 _page);

  //On the page: left, top, width and height of one of them, as far as it's in the picture
  glm::dvec4 getThing(int _name);

  //And where its film goes once you're there, wherever you are now
  glm::dvec4 getFilm(int _name);

  //Which one is pointed at, and how much, from 0 to 1
  int getHighlighted();

  double getHighlight();

  //The same for the whole picture on the wall
  std::vector<glm::dvec2> getPictureOnWall();

  //You stand where the flame of the Journey room burns: in the room itself, or in front of it
  bool getIsAtFlame(int _depth);

  //What a point is part of: 0 margin, 1 hole, 2 the room, 3 the picture on its wall
  int at(glm::dvec2 _page, Place &_place);

  //The roomiest spot of every room, for its name tag. The mask says where a tag can't go
  std::vector<glm::dvec3> findSpots(const std::vector<glm::dvec3> &_previous, const unsigned char* _mask, int _columns, int _rows);

  //A step that is long enough to draw, and what happened in it
  bool getIsFresh();

  bool getIsMoving();

  //What moves by itself has moved since the last frame, so nothing is caught in the middle of it
  bool getIsTimeRunning();

  //Something changed since the last time this was asked, so draw everything again
  bool takeHasWoken();

  double getFrameTime();

  static const int ROOMS = PictureOrder::COUNT;
  static const int CONTROL = PictureOrder::CONTROL;
  static const int JOURNEY = PictureOrder::JOURNEY;
  static const double LS;
  static const double SPIN;

private:
  //Something that goes from one value to another in a fixed time
  struct Job
  {
    bool isRunning = false;
    double from = 0.0;
    double to = 0.0;
    double t = 0.0;
    double seconds = 1.0;
  };

  double getTime();

#ifndef __EMSCRIPTEN__
  //Without a page around it: the picture fills the window, the mouse looks around and scrolling turns it
  void followWindow();
#endif

  double getAspect();

  double getReach();

  double getFullHole();

  double getIrisZoom();

  //How far you have walked up to the monitor or a thing, from 0 to 1
  double getCloseness();

  //Where you look at it from, how big it gets, and what is in the middle of the picture then. Furthest is how the whole
  //room fits
  glm::dvec2 getGoalHead();

  void getGoalFit(double _furthest, double &_scale, glm::dvec2 &_center);

  bool goTo(int _goal, double _to);

  void startZoom(double _to);

  //A point of the room in the picture, seen from there
  glm::dvec2 project(glm::dvec3 _point, glm::dvec2 _head);

  //How a whole room fits on the plate: room units per screen unit, and what is in the middle
  void getFit(double &_scale, glm::dvec2 &_center, double &_pass);

  bool getIsStandingIn(int _room);

  glm::dvec2 getPagePoint(View _view, glm::dvec2 _w);

  glm::dvec2 projectMonitor(double _x, double _y, glm::dvec2 _head);

  double approach(double _stop, double _from, double _to, double _rate, double _deltaTime);

  bool stepJob(Job &_job, double &_value, double _deltaTime);

  void step(double _deltaTime);

  void stepPrint(double _deltaTime);

  void passTime(double _seconds);

  void stepDive(double _deltaTime);

  void stepRoom(double _deltaTime);

  //What they are is in PictureWalk.cpp
  static const glm::dvec2 EDGE_MIN;
  static const glm::dvec2 EDGE_MAX;
  static const double BETA;
  static const double PHI;
  static const glm::dvec3 MONITOR;
  static const glm::dvec2 MONITOR_SIZE;
  static const double MONITOR_ANGLE;
  static const double FLOOR;
  static const double EYE_DISTANCE;
  static const double WALL_SCALE;
  static const glm::dvec2 MONITOR_HEAD;
  static const double ZOOM_SECONDS;
  static const double THING_SECONDS;

  std::weak_ptr<olivera::Core> core;

  State state;
  Dive currentDive;
  Job irisJob;
  Job zoomJob;

  //What the zoom goes to: the monitor, or a thing. And what comes after it, if you go from one thing to another
  static const int GOAL_MONITOR = -1;
  static const int GOAL_NONE = -2;
  int goal;
  int nextGoal;

  int highlighted;
  double highlightNow;
  double highlightWanted;

  glm::dvec2 window;
  glm::dvec4 plate;

  bool isCalm;
  bool isWeak;
  bool isMoving;
  bool isTimeRunning;
  bool isFresh;
  bool hasSlept;
  bool hasWoken;
  double lastTime;
  double frameTime;
};

#endif

#ifndef PICTUREFIREBALL_H
#define PICTUREFIREBALL_H

#include "PictureRooms.h"
#include "PictureWalk.h"

#include <memory>

//A ball of fire that you hold, throw at what you point at, and that bursts on the first thing it touches.
//Its entity has a Transform and a Collision, and so does everything in PictureRooms
class PictureFireball : public olivera::Component
{

public:
  enum Phase
  {
    NONE,
    HELD,
    FLYING,
    RETURNING,
    BURNING
  };

  void onInitialise(std::shared_ptr<PictureWalk> _walk, std::shared_ptr<PictureRooms> _rooms);

  void onTick();

  //The page

  //A ball in your hand. Returns false where it can't be, or while the last one still burns
  bool arm();

  void aim(glm::dvec2 _page);

  //Returns false if there is none
  bool launch();

  //Without a burst, and without its light and gap. The page hears about it
  void end();

  //Until its shader is there nobody can see it, so it waits: it doesn't grow yet, and a throw starts later
  void setIsReady(bool _isReady);

  void setIsCalm(bool _isCalm);

  std::vector<PictureRooms::Box> getBoxes(int _room);

  Phase getPhase();

  bool getIsActive();

  //In your hand, and not on its way out of it
  bool getIsArmed();

  //What picture.frag wants to know

  int getRoom();

  glm::vec3 getPosition();

  glm::vec3 getMove();

  float getSize();

  float getLight();

  float getBurst();

  //The gap in the text: where on the page, how big in its pixels, and how hot

  glm::dvec2 getPlace();

  float getGap();

  float getHeat();

private:
  //Where the picture was when you took the ball. If that changes, it's gone
  struct Stand
  {
    int mode = 0;
    int room = 0;
    glm::dvec4 plate = glm::dvec4(0.0);
  };

  Stand getStand();

  bool getIsUndisturbed();

  //The point on this line of sight, so far in front of the viewer
  glm::dvec3 getSightPoint(glm::dvec2 _w, double _distance);

  glm::dvec2 getSight(glm::dvec3 _position);

  //Pixels of the page for the ball, if it were so far away
  double getPixels(double _distance, double _roomUnits);

  //What the pointer points at, in the room where the ball is
  glm::dvec2 getPointed(int &_room);

  void hold(double _deltaTime);

  //Where to on this line of sight, and how long that takes
  glm::dvec3 findTarget(glm::dvec2 _w);

  void startFlight();

  void throwWith(double _fall);

  bool getIsWayFree();

  glm::dvec3 getWay(double _time);

  void fly(double _deltaTime);

  void goThrough();

  void comeBack();

  void burst(glm::dvec3 _push);

  void burn(double _deltaTime);

  //Without motion: only what it lights where it would have hit
  void appear();

  void moveTo(glm::dvec3 _position);

  static const double RADIUS;
  static const double TOUCH;
  static const double EYE;
  static const double DEPTH;
  static const double WALL_SCALE;
  static const double SPEED;
  static const double FALL;
  static const double STEP;
  static const double LIFE;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::Transform> transform;
  std::weak_ptr<olivera::Collision> collision;
  std::weak_ptr<PictureWalk> walk;
  std::shared_ptr<PictureRooms> rooms;

  Phase phase;
  Stand stand;
  bool isReady;
  bool isThrown;
  bool isCalm;
  int room;
  double age;

  //On the plate, as toPlate gives it
  glm::dvec2 pointer;
  glm::dvec2 place;
  double pixels;

  //The way it flies: from here, so fast, and pulled this way
  glm::dvec3 start;
  glm::dvec3 speed;
  glm::dvec3 pull;
  glm::dvec3 target;
  glm::dvec2 sight;
  double flightTime;
  double wayTime;
  int passed;

  //Where you held it
  int homeRoom;
  glm::dvec2 homeSight;
  glm::dvec2 homePlace;
  double homeDistance;

  float gapRadius;
};

#endif

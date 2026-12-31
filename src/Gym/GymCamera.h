#include <olivera/olivera.h>

class GymLamp;

class GymCamera : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<GymLamp> _lamp);

  void onStart();

  void onTick();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  std::shared_ptr<olivera::CurrentCamera> getTextContext();

  //Distance from which the picture on the wall looks exactly like the room does from the start
  static const float DISTANCE;

  //Size of the picture compared to the opening it shows, a fifth step makes 256
  static const float SCALE;

  //Somebody across the room only watches: the scene walks around by itself, unless they asked for less motion
  static bool isWatched;
  static bool isCalm;

private:
  //Where somebody stands and looks, yaw to the left and pitch up
  struct Pose
  {
    glm::vec2 place;
    glm::vec2 heading;
  };

  struct KeyHeld
  {
    bool forward = false;
    bool backward = false;
    bool left = false;
    bool right = false;
  };

  void readKeys();

  void walk(float _deltaTime);

  void moveTo(float _progress, float _deltaTime);

  //Between which walls or things there is room for a visitor at that distance from the far wall
  glm::vec2 findGap(float _distance);

  bool isBlocked(glm::vec2 _place);

  float getSideShare(float _progress);

  void walkSideways(float _deltaTime);

  void look(float _deltaTime);

  void watch(float _deltaTime);

  void startWatching();

  void stopWatching();

  Pose getWatchPose(float _time);

  glm::vec2 getHeading();

  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;
  std::shared_ptr<olivera::CurrentCamera> textContext;
  std::weak_ptr<olivera::Transform> transform;
  std::weak_ptr<GymLamp> lamp;
  std::vector<std::weak_ptr<olivera::Collision>> things;

  KeyHeld keys;

  float progress;
  float target;
  float side;
  float sideTarget;
  float restTime;
  float lookAmount;
  float yaw;
  float pitch;

  //Where the visitor is between the side walls, which isn't always where they want to be
  float across;

  //What is left of the way the walk by itself looked
  glm::vec2 heading;

  //Stays anywhere after the walk by itself, until somebody walks on
  bool isHeld;
  bool isMouseOld;
  glm::ivec2 lastMouse;

  bool isWatching;
  float watchTime;
  float watchShare;
  Pose watchStart;
};

#include <olivera/olivera.h>

class GymLamp;

class GymCamera : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<GymLamp> _lamp);

  void onStart();

  void onTick();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  std::shared_ptr<olivera::CurrentCamera> getTerminalContext();

  //Distance from which the picture on the wall looks exactly like the room does from the start
  static const float DISTANCE;

  //Size of the picture compared to the opening it shows, a fifth step makes 256
  static const float SCALE;

private:
  struct KeyHeld
  {
    bool forward = false;
    bool backward = false;
    bool left = false;
    bool right = false;
  };

  void readKeys();

  void walk(float _deltaTime);

  void walkSideways(float _deltaTime);

  void look(float _deltaTime);

  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;
  std::shared_ptr<olivera::CurrentCamera> terminalContext;
  std::weak_ptr<olivera::Transform> transform;
  std::weak_ptr<GymLamp> lamp;

  KeyHeld keys;

  float progress;
  float target;
  float side;
  float sideTarget;
  float restTime;
  float lookAmount;
  float yaw;
  float pitch;
};

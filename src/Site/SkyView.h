#include <olivera/olivera.h>

#include <cstdint>

class SkyView : public olivera::Component
{

public:
  void onInitialise();

  void onStart();

  void onTick();

  //What the page around the canvas does to the sky
  void hold(float _x, float _y, float _time);

  void drag(float _x, float _y, float _time);

  void release(float _time);

  void letGoOfKeys();

  void turnSky();

  void wake();

  void setLight(float _light);

  void setIsCalm(bool _isCalm);

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  //Azimuth from the north and altitude, as a direction: x is east, y is north and z is up
  static glm::vec3 getDirection(float _azimuth, float _altitude);

  //The same direction in the world that OpenGL draws: x is east, y is up and z is south
  static glm::vec3 toWorld(glm::vec3 _direction);

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  //Rows are the way right, up and forward
  glm::mat3 getFrame();

  //Rows are the way to the middle of the galaxy, along the Milky Way and to its north
  glm::mat3 getGalaxy();

  glm::vec3 getPaper();

  glm::vec3 getInk();

  //All of these are in pixels of the page
  glm::vec2 getSize();

  glm::vec2 getCenter();

  glm::vec2 getSpot();

  glm::vec2 getArrow();

  float getFocalLength();

  float getStrip();

  float getRadius();

  float getYaw();

  float getCoreAzimuth();

  float getApart();

  float getClosed();

  float getLight();

  //Magnitude of the faintest star that shows
  float getLimit();

  float getMilk();

  //How bright the air is at the horizon, how many degrees that reaches up, and how bright it is above that
  glm::vec3 getAir();

  bool getIsLocked();

  bool getIsTouched();

  //Goes up when the galaxy has turned
  int getTurns();

  //Tells the page what happened, it has the words for it
  void tell(int _event, float _first, float _second, float _third);

  static std::weak_ptr<SkyView> pageView;

private:
  struct KeyHeld
  {
    bool left = false;
    bool right = false;
    bool up = false;
    bool down = false;
  };

  void readKeys();

  void placeCore(float _azimuth, float _altitude, float _tilt);

  void measure();

  void move(float _deltaTime);

  void aim();

  void lock(float _deltaTime);

  void updateCamera();

  float getStep(const float* _values);

  const float LOW = glm::radians(-4.0f);
  const float HIGH = glm::radians(72.0f);

  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  KeyHeld keys;

  glm::vec3 paper;
  glm::vec3 ink;

  glm::vec2 size;
  float focalLength;
  float strip;

  float yaw;
  float pitch;
  glm::vec2 speed;

  bool isHeld;
  glm::vec2 lastPosition;
  float lastTime;

  float coreAzimuth;
  float coreAltitude;
  glm::mat3 galaxy;
  int turns;
  uint32_t seed;

  float apart;
  glm::vec2 arrow;
  glm::vec2 corePosition;
  glm::vec2 spot;
  float closed;
  bool isLocked;

  float light;
  float lightTarget;

  float clock;
  float movedTime;
  bool isMoved;
  bool isTouched;
  bool isCalm;
  bool isAsleep;
  int stillFrames;
};

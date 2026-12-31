#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

class DuneHold;

class DuneLand;

class DuneLights;

class DuneThreads;

class DuneWind;

//Short arcs between the smith's loose wires, and what falls out of them
class DuneSparks : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLights> _lights);

  void setPlace(std::shared_ptr<DuneThreads> _threads, std::shared_ptr<DuneLand> _land);

  void onTick();

  //For people who asked for less motion
  void setIsCalm(bool _isCalm);

  static std::weak_ptr<DuneSparks> pageSparks;

private:
  struct Spark
  {
    glm::vec3 position;
    glm::vec3 velocity;
    glm::vec3 trail[5];
    float age;
    float life;
    float heat;
  };

  float getRandom();

  glm::vec3 getRandomDirection();

  void flash(int _pair, float _strength);

  void plan(float _step);

  void moveSparks(float _step);

  void drawArc(float _step);

  void drawSparks();

  const float SHORTEST = 0.36f; //!< Seconds between two flashes, which makes fewer than three a second

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneHold> hold;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneThreads> threads;
  std::weak_ptr<DuneLand> land;

  std::vector<Spark> sparks;
  std::vector<glm::vec3> arc;
  unsigned int seed;
  bool isCalm;
  int pair;
  int left;
  float wait;
  float sinceFlash;
  float arcAge;
  float arcShape;
  float light;
  float strength;
  glm::vec3 lightPosition;
};

#include <olivera/olivera.h>

#include <vector>

class DuneArcs;

class DuneCamera;

class DuneHold;

class DuneLand;

class DuneLights;

class DuneWind;

//Lightning at the bare ends of the smith's cables, and the sparks that fall out of it
class DuneSparks : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLights> _lights);

  void setPlace(std::shared_ptr<DuneArcs> _arcs, std::shared_ptr<DuneLand> _land);

  void onTick();

  //For people who asked for less motion
  void setIsCalm(bool _isCalm);

  //One bit for every end that crackles right now
  int getBurning();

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

  //One jagged line, in the smith's own centimetres
  struct Bolt
  {
    std::vector<glm::vec3> points;
    float width;
    float light;
  };

  //What a bare end is doing. Each has its own rhythm
  struct Burst
  {
    std::vector<Bolt> bolts;
    glm::vec3 place = glm::vec3(0.0f);
    float wait = 0.0f;
    float since = 10.0f;
    float left = 0.0f;
    float shapeLeft = 0.0f;
    float shapeTime = 0.05f;
    float strength = 1.0f;
    float flicker = 1.0f;
    float light = 0.0f;
    int partner = -1;
  };

  float getRandom();

  glm::vec3 getRandomDirection();

  void addBolt(Burst &_burst, glm::vec3 _from, glm::vec3 _to, float _width, float _light, int _forks);

  void start(int _end);

  void shape(int _end);

  void plan(float _step);

  void moveSparks(float _step);

  void drawBolts(float _step);

  void drawSparks();

  const float SHORTEST = 0.5f; //!< Seconds between two bursts of the same end, which makes fewer than three a second

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneHold> hold;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneArcs> arcs;
  std::weak_ptr<DuneLand> land;

  std::vector<Spark> sparks;
  Burst bursts[5];
  unsigned int seed;
  bool isCalm;
  float quiet;
};

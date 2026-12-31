#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

class DuneHold;

class DuneLights;

class DuneThreads;

class DuneWind;

//Threads of light from the magus' fingertips, that wind around the temple and fade
class DuneMagic : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLights> _lights);

  void setThreads(std::shared_ptr<DuneThreads> _threads);

  void onTick();

private:
  glm::vec3 getPath(int _thread, float _along);

  //Where a place in the hand's own centimetres is now, moved by whoever stirs the air there
  glm::vec3 getPlace(glm::vec3 _point);

  void addThreads(float _light);

  void addSigns(float _light);

  void addStars(float _light);

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneHold> hold;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneThreads> threads;

  glm::mat4 matrix;
  glm::mat4 inverse;
  glm::mat4 viewProjection;
  glm::vec3 tips[5];
  glm::vec3 directions[5];
  glm::vec3 stir;
  glm::vec3 stirSpeed;
  float aspect;
  float excitement;
};

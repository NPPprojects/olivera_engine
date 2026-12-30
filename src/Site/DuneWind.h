#include <olivera/olivera.h>

class DuneCamera;

class DuneWind : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera);

  void onTick();

  //A hand that passes over the picture. Both go from -1 to 1, and the push is per second
  void blow(glm::vec2 _position, glm::vec2 _push);

  //A clap of the hands, that throws the sand away from there
  void burst(glm::vec2 _position);

  //-1 against the wind, 1 along with it, 0 when the key is let go
  void setKey(float _direction);

  glm::vec3 getWind();

  glm::vec2 getPointer();

  glm::vec2 getPush();

  float getBurst();

  static std::weak_ptr<DuneWind> pageWind;

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<DuneCamera> camera;

  glm::vec2 pointer;
  glm::vec2 push;

  float burstForce;
  float keyDirection;
  float pageDirection;
  float extra;
  float strength;
};

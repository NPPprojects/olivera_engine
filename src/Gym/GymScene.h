#include <olivera/olivera.h>

class GymScene : public olivera::Scene
{

public:
  void sceneSetup();

private:
  //What a visitor can't walk through
  void addThings();

  //Heights are from the floor, like in assets/gym/make_gym.py
  void addThing(glm::vec3 _middle, glm::vec3 _halfSize);

  std::weak_ptr<olivera::Core> core;
};

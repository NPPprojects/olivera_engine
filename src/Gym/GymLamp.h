#include <olivera/olivera.h>

class GymLamp : public olivera::Component
{

public:
  void onInitialise();

  void onTick();

  bool getIsCarried();

  float getAmbient();

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::Transform> transform;

  bool isCarried;
  float ambient;
};

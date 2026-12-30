#include <olivera/olivera.h>

#include "ChipsView.h"

class ChipsCamera : public olivera::Component
{

public:
  void onInitialise();

  void onStart();

  void onTick();

  ChipsView getView();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  //Walk around the table, and rise from the chair
  void turn(glm::vec2 _amount);

  void turnBack();

  void setIsCalm(bool _isCalm);

  bool getIsStill();

private:
  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  ChipsView view;
  glm::vec2 current;
  glm::vec2 target;
  bool isCalm;
};

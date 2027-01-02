#include <olivera/olivera.h>

class WizardLayout;

//Looks through the picture like through a window. When it moves, the things in the window's plane stay where
//they are: the screen and the rune. Everything behind them shifts
class WizardCamera : public olivera::Component
{

public:
  void onInitialise();

  void onStart();

  void onTick();

  //Fits the canvas and the layout to the page
  void fit();

  std::shared_ptr<WizardLayout> getLayout();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  glm::vec3 getPosition();

  //Goes up by one when the picture gets another size, and everything has to be made again
  int getVersion();

  //For people who asked for less motion
  void setIsCalm(bool _isCalm);

  bool getIsCalm();

  void shake(float _amount);

private:
  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;
  std::shared_ptr<WizardLayout> layout;

  glm::vec2 offset;
  glm::vec3 position;
  float shaking;
  float time;
  int version;
  bool isCalm;
};

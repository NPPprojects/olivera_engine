#include <olivera/olivera.h>

class DividerInputManager : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<olivera::TextScreen> _textScreen);

  void onTick();

  //The page around the canvas has a handle to drag, and moves the divider through this
  static std::weak_ptr<olivera::TextScreen> pageScreen;

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::TextScreen> textScreen;

  void drift(float _deltaTime);

  float direction;
  bool isDrifting;
  float driftTime;
};

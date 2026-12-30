#include <olivera/olivera.h>

#include <map>

class ModelCamera;

class ModelEngraving;

//Turns the model with the mouse, with one or two fingers, and with the keyboard
class ModelInputManager : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<ModelCamera> _camera, std::shared_ptr<ModelEngraving> _engraving);

  void press(int _finger, glm::vec2 _position);

  void move(int _finger, glm::vec2 _position, double _time);

  void release(int _finger, double _time, bool _isCancelled);

  bool pressKey(std::string _key);

  std::shared_ptr<ModelCamera> getCamera();

  std::shared_ptr<ModelEngraving> getEngraving();

  //The one that the page talks to
  static std::weak_ptr<ModelInputManager> pageInput;

private:
  static int hearEvent(void* _inputManager, SDL_Event* _event);

  std::weak_ptr<ModelCamera> camera;
  std::weak_ptr<ModelEngraving> engraving;

  std::map<int, glm::vec2> fingers;
  float moved;
  double lastMove; // in seconds, like all times here
  double lastTap;
  glm::vec2 lastPosition;
  glm::vec2 lastTapPosition;
};

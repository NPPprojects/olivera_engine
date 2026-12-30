#include <olivera/olivera.h>

class ChipsCamera;
class ChipsRenderer;
class ChipsTable;

class ChipsInput : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<ChipsCamera> _camera, std::shared_ptr<ChipsTable> _table, std::shared_ptr<ChipsRenderer> _renderer);

  void onTick();

  //The page around the canvas has the words and the buttons, and reaches the scene through these
  static std::weak_ptr<ChipsCamera> pageCamera;
  static std::weak_ptr<ChipsTable> pageTable;
  static std::weak_ptr<ChipsRenderer> pageRenderer;

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<ChipsCamera> camera;
  std::weak_ptr<ChipsTable> table;

  bool isPressed;
  unsigned int seed;
};

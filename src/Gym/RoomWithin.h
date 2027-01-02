#include <olivera/olivera.h>

class RoomWithin : public olivera::Component
{

public:
  void onInitialise(std::string _model, std::string _shader, std::string _outlineShader, std::shared_ptr<olivera::Entity> _light);

  void onTick();

  void onDisplay();

private:
  void drawRoom(float _size);

  void drawOutlines(float _size);

  //How many times the room hangs inside itself before it is too small to see
  const int DEPTH = 5;

  //The text screen draws first if it shows, then the picture
  bool isText;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::CurrentCamera> cameraContext;
  std::weak_ptr<olivera::Model> model;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::ShaderProgram> outlineShader;
  std::weak_ptr<olivera::Entity> light;
};

#include <olivera/olivera.h>

class Terminal : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<olivera::CurrentCamera> _camera, std::string _shader, std::string _characters);

  void onTick();

  //Where the picture ends and the terminal starts, from 0 to 1
  float getDivider();

  void setDivider(float _divider);

  static std::weak_ptr<Terminal> current;

private:
  std::weak_ptr<olivera::Core> core;
  std::shared_ptr<olivera::CurrentCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::Texture> characters;

  float divider;
  float direction;
};

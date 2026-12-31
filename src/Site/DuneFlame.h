#include <olivera/olivera.h>

class DuneCamera;

class DuneLights;

class DuneWind;

class DuneFlame : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneLights> _lights);

  void onTick();

  void onDisplay();

  //Where the light comes from, it dances along with the flame
  glm::vec3 getLightPosition();

  float getLight();

private:
  std::weak_ptr<olivera::Transform> transform;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::VertexArray> mesh;
  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneLights> lights;

  float lean;
  float leanSpeed;
  float light;
};

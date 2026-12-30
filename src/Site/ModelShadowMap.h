#include <olivera/olivera.h>

//How far the model reaches towards a light that is far away
class ModelShadowMap
{

public:
  ModelShadowMap(int _resolution);

  void start(glm::vec3 _toLight, float _reach);

  void finish();

  void bind(int _unit, unsigned int _sampler);

  glm::mat4 getLightView();

  static unsigned int createSampler(bool _isCompared);

private:
  unsigned int FBO;
  unsigned int depthTexture;
  int resolution;
  glm::mat4 lightView;
};

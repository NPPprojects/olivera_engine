#include <olivera/olivera.h>

class ModelCamera;

class ModelShadowMap;

class ModelShape;

//Draws the model as an engraving: a hatched surface, its shadow on the ground, and the edges on top
class ModelEngraving : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<ModelShape> _shape, std::shared_ptr<ModelCamera> _camera);

  void onTick();

  void onShadowDisplay();

  void onDisplay();

  void wake();

  void setIsWire(bool _isWire);

  bool getIsWire();

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  std::shared_ptr<ModelShape> getShape();

private:
  void setUniforms(std::shared_ptr<olivera::ShaderProgram> _shader);

  void drawSurface();

  void drawGround();

  void drawEdges();

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<ModelShape> shape;
  std::weak_ptr<ModelCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> surfaceShader;
  std::weak_ptr<olivera::ShaderProgram> groundShader;
  std::weak_ptr<olivera::ShaderProgram> edgeShader;
  std::weak_ptr<olivera::ShaderProgram> depthShader;

  std::shared_ptr<ModelShadowMap> sunMap;
  std::shared_ptr<ModelShadowMap> skyMap;
  unsigned int comparedSampler;
  unsigned int plainSampler;
  unsigned int groundVAO;

  glm::vec3 toSun;
  glm::vec3 paper;
  glm::vec3 ink;
  bool isWire;
  bool isSkyDrawn;

  glm::mat4 lastPicture;
  int stillFrames;
  bool isSleeping;
};

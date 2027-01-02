#include <olivera/olivera.h>

#include <glm/glm.hpp>

class WizardCamera;

class WizardCostume;

class WizardLand;

class WizardLayout;

class WizardMesh;

class WizardShape;

class WizardSpell;

//The sky, the land and the costume, engraved. Two lights with shadows: the moon, and the magic
class WizardWorld : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<WizardCamera> _camera, std::shared_ptr<WizardSpell> _spell);

  void onTick();

  //The land, the costume and their meshes, one of them at a time. True after the last
  bool build();

  void onShadowDisplay();

  void onDisplay();

private:
  void makeMoonMap();

  void drawMoonMap();

  void drawMagicMap();

  void drawSky();

  void setCamera(std::shared_ptr<olivera::ShaderProgram> _shader);

  const int MOON_RESOLUTION = 2048;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<WizardCamera> camera;
  std::weak_ptr<WizardSpell> spell;
  std::weak_ptr<olivera::ShaderProgram> engravingShader;
  std::weak_ptr<olivera::ShaderProgram> outlineShader;
  std::weak_ptr<olivera::ShaderProgram> skyShader;
  std::weak_ptr<olivera::ShaderProgram> moonShader;
  std::weak_ptr<olivera::ShaderProgram> depthShader;
  std::weak_ptr<olivera::VertexArray> square;

  std::shared_ptr<WizardLayout> layout;
  std::shared_ptr<WizardCostume> costume;
  std::shared_ptr<WizardLand> land;

  //The hills and the grass, and everything that gets an outline
  std::shared_ptr<WizardMesh> landMesh;
  std::shared_ptr<WizardMesh> thingsMesh;
  std::shared_ptr<WizardShape> landShape;
  std::shared_ptr<WizardShape> thingsShape;
  int part;

  int version;
  bool isMoonMapOld;
  bool isMagicMapOld;

  glm::vec3 moonDirection;
  glm::mat4 moonMatrix;
  float moonLight;
  glm::vec3 magicPosition;
  glm::vec3 drawnMagicPosition;

  GLuint FBO;
  GLuint moonMap;
};

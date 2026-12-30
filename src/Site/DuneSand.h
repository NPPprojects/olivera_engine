#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

class DuneFlame;

class DuneLand;

class DuneWind;

class DuneSand : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneFlame> _flame, std::shared_ptr<DuneLand> _land);

  void onTick();

  void onDisplay();

  //Put every grain where it was going to, for a picture that stands still
  void settle();

  static std::weak_ptr<DuneSand> pageSand;

private:
  void buildGrains();

  void addGrain(glm::vec3 _home, glm::vec3 _normal, float _tint, float _kind);

  float getRandom();

  void moveGrains();

  glm::mat4 getShape();

  const int GLASSES = 28000;
  const int HAND = 22000;
  const int LOOSE = 24000;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneFlame> flame;
  std::weak_ptr<DuneLand> land;
  std::weak_ptr<olivera::ShaderProgram> moveShader;
  std::weak_ptr<olivera::ShaderProgram> sandShader;

  //Position and velocity are in two buffers, one is read while the other is written
  std::vector<float> moving;
  std::vector<float> fixed;
  GLuint VAO[2];
  GLuint VBO[2];
  GLuint fixedVBO;
  int current;
  int count;

  unsigned int seed;
  bool isSettling;
  float cycle;
  float glassesGather;
  float handsGather;
};

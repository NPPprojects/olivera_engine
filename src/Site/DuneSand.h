#include <olivera/olivera.h>

#include "DuneGeometry.h"

#include <vector>

class DuneCamera;

class DuneExposure;

class DuneHold;

class DuneLand;

class DuneLights;

class DuneWind;

class DuneSand : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneWind> _wind, std::shared_ptr<DuneHold> _hold, std::shared_ptr<DuneLand> _land);

  void setLights(std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure);

  void onTick();

  void onDisplay();

  //Put every grain where it was going to, for a picture that stands still
  void settle();

  //A hand has arrived, and its grains learn where they belong
  void setHome(int _number);

  static std::weak_ptr<DuneSand> pageSand;

private:
  void linkAgain();

  //More grains, as many as there is time for. True after the last
  bool addGrains();

  void buildGrains();

  void addGrain(glm::vec3 _home, glm::vec3 _normal, float _tint, float _kind);

  float getRandom();

  void moveGrains();

  void setPlaces(std::shared_ptr<olivera::ShaderProgram> _shader);

  const int FRAME = 30000;
  const int HAND = 26000;
  const int LOOSE = 24000;
  const int FIXED = 10; //!< Numbers of a grain that stay the same

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneWind> wind;
  std::weak_ptr<DuneHold> hold;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneExposure> exposure;
  std::weak_ptr<DuneLand> land;
  std::weak_ptr<olivera::ShaderProgram> moveShader;
  std::weak_ptr<olivera::ShaderProgram> sandShader;

  //Position and velocity are in two buffers, one is read while the other is written
  std::vector<float> moving;
  std::vector<float> fixed;
  std::vector<DuneGeometry::Grain> homes;
  GLuint VAO[2];
  GLuint VBO[2];
  GLuint fixedVBO;
  int current;
  int firstGrain[3];
  int count;

  unsigned int seed;
  bool isSettling;
  bool hasPlaces;
  glm::mat4 before[3];
};

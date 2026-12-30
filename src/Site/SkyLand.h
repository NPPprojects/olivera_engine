#include <olivera/olivera.h>

#include <cstdint>

class SkyView;

class SkyLand : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<SkyView> _view, std::string _landShader, std::string _lineShader);

  void onDisplay();

private:
  //What the land shader draws on a surface
  enum Surface
  {
    HILL,
    FIELD,
    PLAIN,
    WINDOW
  };

  //Heights of the two ridges above the horizon, the same as in sky.land.frag
  float getFarRidge(float _azimuth);

  float getNearRidge(float _azimuth);

  //A point of the near ground, that many metres away
  glm::vec3 getGround(float _azimuth, float _distance);

  void createHills();

  void createTrees();

  void createTree(float _azimuth, float _foot, float _height, float _distance, int _tiers);

  void createVillage();

  void createHouse(glm::vec3 _position, float _turn, glm::vec3 _size, float _roof);

  void createFence();

  void createBeam(glm::vec3 _from, glm::vec3 _to, glm::vec3 _side, glm::vec3 _up, bool _hasEnds);

  void createBuffers();

  void addTriangle(glm::vec3 _first, glm::vec3 _second, glm::vec3 _third, int _surface, float _value);

  void addQuad(glm::vec3 _first, glm::vec3 _second, glm::vec3 _third, glm::vec3 _fourth, int _surface, float _value);

  //A side of -1 or 1 only shows while the light comes from there
  void addLine(glm::vec3 _from, glm::vec3 _to, float _width, float _side);

  void setUniforms(std::shared_ptr<olivera::ShaderProgram> _shader);

  const float NEAR_RIDGE = 60.0f;
  const float FAR_RIDGE = 900.0f;
  const float EYE = 1.7f;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<SkyView> view;
  std::weak_ptr<olivera::ShaderProgram> landShader;
  std::weak_ptr<olivera::ShaderProgram> lineShader;

  std::vector<float> landData;
  std::vector<float> lineData;
  int landCount;
  int lineCount;

  GLuint landVAO;
  GLuint landVBO;
  GLuint lineVAO;
  GLuint lineVBO;

  uint32_t seed;
};

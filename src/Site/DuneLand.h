#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

class DuneFlame;

class DuneLand : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneFlame> _flame);

  void onDisplay();

  float getHeight(float _x, float _z);

  //The heights around the flame, for the grains that land there
  GLuint getHeightMap();

  static const float MAPSIZE;

  static const glm::vec3 PAGECOLOR;

private:
  float getRandom(int _x, int _z);

  float getNoise(float _x, float _z);

  //One wave of sand: a long way up with the wind, and a steep fall behind the crest
  float getWave(float _position);

  float getMoonlight(glm::vec3 _position);

  void buildMesh();

  void buildHeightMap();

  void drawSky();

  void drawLand();

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneFlame> flame;
  std::weak_ptr<olivera::ShaderProgram> skyShader;
  std::weak_ptr<olivera::ShaderProgram> landShader;
  std::weak_ptr<olivera::VertexArray> square;
  std::weak_ptr<olivera::Core> core;

  glm::vec3 moon;

  GLuint VAO;
  GLuint VBO;
  GLuint EBO;
  GLuint heightMap;
  int indexCount;
};

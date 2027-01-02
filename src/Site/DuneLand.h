#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

class DuneExposure;

class DuneHold;

class DuneLights;

class DuneLand : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure);

  void onDisplay();

  float getHeight(float _x, float _z);

  //One of the hands may come up out of the sand
  void setHold(std::shared_ptr<DuneHold> _hold);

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

  //More rows of the land, as many as there is time for. True after the last
  bool addRows();

  void buildMesh();

  //The same for the heights around the flame
  bool addHeights();

  void buildHeightMap();

  //Where the smith's arm goes into the sand: x, z, how thick it is there, and how much of it has come
  glm::vec4 getFoot();

  void drawSky();

  void drawLand();

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneExposure> exposure;
  std::weak_ptr<DuneHold> hold;
  std::weak_ptr<olivera::ShaderProgram> skyShader;
  std::weak_ptr<olivera::ShaderProgram> landShader;
  std::weak_ptr<olivera::VertexArray> square;
  std::weak_ptr<olivera::Core> core;

  GLuint VAO;
  GLuint VBO;
  GLuint EBO;
  GLuint heightMap;
  int indexCount;

  static const int COLUMNS = 300;
  static const int ROWS = 340;
  static const int MAPWIDTH = 256;
  int row;
  std::vector<float> vertices;
  std::vector<float> heights;
};

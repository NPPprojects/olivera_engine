#include <olivera/olivera.h>
#include "SkyNoise.h"

class SkyView;

class SkyDome : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<SkyView> _view, std::string _domeShader, std::string _starShader, std::string _mesh);

  void onTick();

  void onDisplay();

private:
  struct Star
  {
    glm::vec3 position;
    float magnitude;
  };

  //A few more rows of the Milky Way, true after the last
  bool createGalaxy();

  void createClouds();

  void createStars();

  int createTexture(int _width, int _height, std::vector<unsigned char> &_data);

  void drawSky();

  void drawStars();

  //How many stars you can see above the ground, and how many there would be in the darkest place
  void countStars();

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<SkyView> view;
  std::weak_ptr<olivera::ShaderProgram> domeShader;
  std::weak_ptr<olivera::ShaderProgram> starShader;
  std::weak_ptr<olivera::VertexArray> mesh;

  std::vector<Star> stars;

  SkyNoise noise;
  std::vector<unsigned char> galaxy;
  int row;

  GLuint VAO;
  GLuint VBO;
  int galaxyTexture;
  int cloudTexture;

  float countedLight;
  int countedTurns;
};

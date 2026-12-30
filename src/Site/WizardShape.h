#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <vector>

class WizardMesh;

//Builds a mesh out of soft surfaces. The lines of the engraving run along them, so every vertex knows how far it is along and around
class WizardShape
{

public:
  enum Material
  {
    CLOTH = 0,
    LINING = 1,
    SKIN = 2,
    WOOD = 3,
    METAL = 4,
    DEVICE = 5,
    STONE = 6,
    LAND = 7,
    FIR = 8,
    INK = 9,
    ROCK = 10
  };

  //What the next surfaces are made of, and how light that is
  void setMaterial(Material _material, float _lightness);

  //Turns the lines, they run around a tube if false and along it if true
  void setIsAlong(bool _isAlong);

  //Rows of points. A closed one goes round, and is seen from outside or from inside
  void addGrid(const std::vector<glm::vec3>& _points, int _columns, bool _isClosed, bool _isInside);

  //For the shader to draw on: a hem, bricks. One for each point of the grid that comes next
  void setPattern(const std::vector<glm::vec2>& _pattern);

  //Darkens the grid that comes next, one for each of its points
  void setShade(const std::vector<float>& _shade);

  void addTube(const std::vector<glm::vec3>& _line, const std::vector<float>& _radius, int _columns);

  void addTriangle(glm::vec3 _a, glm::vec3 _b, glm::vec3 _c);

  void addBox(glm::vec3 _low, glm::vec3 _high);

  void addBall(glm::vec3 _center, glm::vec3 _radius, float _rough, float _seed);

  //A soft line through the points
  static std::vector<glm::vec3> curve(const std::vector<glm::vec3>& _points, int _steps);

  std::shared_ptr<WizardMesh> build();

private:
  std::vector<olivera::Vertex> vertices;
  std::vector<unsigned int> indices;

  std::vector<glm::vec2> pattern;
  std::vector<float> shade;

  Material material = CLOTH;
  float lightness = 1.0f;
  bool isAlong = false;
};

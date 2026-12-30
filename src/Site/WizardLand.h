#include <glm/glm.hpp>

#include <memory>
#include <vector>

class WizardLayout;

class WizardShape;

//Hills, a ruined tower, firs, grass and stones
class WizardLand
{

public:
  //Things that get an outline go in the second shape
  void build(std::shared_ptr<WizardLayout> _layout, std::shared_ptr<WizardShape> _land, std::shared_ptr<WizardShape> _things);

private:
  float getHeight(float _x, float _z);

  void addHills();

  void addTower();

  void addFirs(float _from, float _to, int _count, float _size);

  void addGrass();

  std::shared_ptr<WizardLayout> layout;
  std::shared_ptr<WizardShape> land;
  std::shared_ptr<WizardShape> things;
};

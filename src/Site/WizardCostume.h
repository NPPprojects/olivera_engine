#include <glm/glm.hpp>

#include <memory>
#include <vector>

class WizardLayout;

class WizardShape;

//The one who wears it, seen from behind the shoulder, with the staff and the little screen on it. Nobody in particular
class WizardCostume
{

public:
  void build(std::shared_ptr<WizardLayout> _layout, std::shared_ptr<WizardShape> _shape);

  //How far behind the window the staff stands
  static const float STAFF_DEPTH;

private:
  void addHood();

  void addMantle();

  void addRobe();

  void addSleeve();

  void addHand();

  void addStaff();

  void addScreen();

  //Rings around an upright line, with folds that get deeper on the way down
  void addSkirt(const std::vector<glm::vec4>& _rings, float _folds, float _depth, float _hem, float _seed);

  std::shared_ptr<WizardLayout> layout;
  std::shared_ptr<WizardShape> shape;

  glm::vec3 hand;
  glm::vec3 body;
  glm::vec3 front;
  glm::vec3 side;
};

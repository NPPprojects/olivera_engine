#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <string>
#include <vector>

class WizardCamera;

class WizardInk;

class WizardLayout;

class WizardSpell;

//Everything that is drawn with a brush: stars, the ember, the rune, fire and smoke
class WizardFire : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<WizardCamera> _camera, std::shared_ptr<WizardSpell> _spell, std::string _shader);

  void onDisplay();

private:
  void drawStars();

  void drawEmber(glm::vec2 _center, float _radius, float _charge, float _time);

  void drawGuide();

  void drawStrokes();

  void drawFireball(glm::vec2 _center, float _direction, float _radius, float _time);

  void drawBurst(glm::vec2 _center, float _radius, float _time);

  void drawFizzle(glm::vec2 _center, float _radius, float _time);

  //One flame: paper inside, ink round it, a few strokes along it
  void drawTongue(glm::vec2 _from, float _direction, float _length, float _width, float _curl, float _wave);

  //One of the flames of the ball
  void drawLick(glm::vec2 _center, float _angle, float _radius, float _length, float _width, float _lean, int _index, float _time);

  //A ragged star of flames. The tips lean by that much, times what they are away from _back if there is one
  void drawFlare(glm::vec2 _center, float _radius, int _count, float _deep, float _lean, float _back, float _seed, bool _isBare);

  //One curl of smoke. It goes by losing line, there's no grey to fade to
  void drawPuff(glm::vec2 _center, float _radius, float _angle, float _left, float _side);

  std::vector<glm::vec2> trail(glm::vec2 _from, float _direction, float _length, float _curl, float _wave, int _steps);

  std::vector<glm::vec2> spiral(glm::vec2 _center, float _radius, float _angle, float _turns, int _steps);

  void finish(bool _isInFront);

  std::weak_ptr<WizardCamera> camera;
  std::weak_ptr<WizardSpell> spell;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::shared_ptr<WizardLayout> layout;
  std::shared_ptr<WizardInk> ink;
};

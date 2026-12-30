#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <memory>
#include <vector>

class WizardCamera;

class WizardDisplay;

class WizardLayout;

class WizardRune;

//What happens: somebody draws the rune, the staff casts or fizzles, and recharges
class WizardSpell : public olivera::Component
{

public:
  enum State
  {
    READY = 0,
    TRACING = 1,
    GATHERING = 2,
    FLYING = 3,
    RECHARGING = 4,
    FIZZLED = 5
  };

  //What the page puts into words
  enum Event
  {
    STARTED = 0,
    SMALL = 1,
    TRACED = 2,
    CASTING = 3,
    SMOKE = 4,
    HIT = 5,
    AGAIN = 6,
    BUSY = 7
  };

  void onInitialise(std::shared_ptr<WizardCamera> _camera);

  void onTick();

  //The staff draws the rune by itself, a little by hand, and the same recogniser judges it
  void cast();

  //The pointer, in pixels of the page
  void press(glm::vec2 _point);

  void move(glm::vec2 _point);

  void lift();

  void cancel();

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  glm::vec3 getPaper();

  glm::vec3 getInk();

  State getState();

  //Seconds since the state changed
  float getSince();

  float getTime();

  float getCharge();

  //How far the sky clears around the rune, 0 to 1
  float getHush();

  bool getIsCalm();

  std::vector<std::vector<glm::vec2>> getStrokes();

  std::vector<glm::vec2> getRunePath();

  std::shared_ptr<WizardDisplay> getDisplay();

  //The light of the magic: where it is in the picture and how deep in the world, how far it reaches, and how strong it is
  glm::vec2 getLightPlace();

  float getLightDepth();

  float getLightReach();

  float getLightStrength();

  //Which way the fireball flies
  float getDirection();

  static const float GATHER;
  static const float FLIGHT;
  static const float BURST;
  static const float RECHARGE;

  //How deep in the world it hits
  static const float TARGET_DEPTH;

  //The page tells it things through this
  static std::weak_ptr<WizardSpell> pageSpell;

private:
  void setState(State _state);

  void tell(Event _event);

  void judge();

  void updateLight();

  void updateDisplay();

  glm::vec2 getFlight(float _time);

  std::vector<glm::vec2> getDrawn();

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<WizardCamera> camera;
  std::shared_ptr<WizardLayout> layout;
  std::shared_ptr<WizardRune> rune;
  std::shared_ptr<WizardDisplay> display;

  State state;
  float since;
  float time;
  float charge;
  float hush;
  float lifted;
  int score;
  int version;
  bool isDrawing;
  bool wasDown;

  std::vector<std::vector<glm::vec2>> strokes;
  std::vector<glm::vec2> traced;

  glm::vec3 paper;
  glm::vec3 ink;

  glm::vec2 lightPlace;
  float lightDepth;
  float lightReach;
  float lightStrength;
  float direction;
};

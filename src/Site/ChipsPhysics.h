#ifndef SITE_CHIPSPHYSICS_H
#define SITE_CHIPSPHYSICS_H

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include <vector>

//One chip. Its radius is 1, and everything else is measured in that
struct Chip
{
  glm::vec3 position = glm::vec3(0.0f);
  glm::quat rotation = glm::quat(1.0f, 0.0f, 0.0f, 0.0f);
  glm::vec3 velocity = glm::vec3(0.0f);
  glm::vec3 spin = glm::vec3(0.0f);

  //Where its upper face looks
  glm::vec3 axis = glm::vec3(0.0f, 1.0f, 0.0f);

  //Seconds until somebody lets go of it
  float delay = 0.0f;

  //The rail holds a chip once it has come over it
  bool isInside = false;

  int kind = 0;
  int suit = 0;

  //How far it moved and turned since the contacts were found
  glm::vec3 moved = glm::vec3(0.0f);
  glm::vec3 turned = glm::vec3(0.0f);
};

//Round, flat and heavy bodies on a table. The same start always gives the same end
class ChipsPhysics
{

public:
  void setTable(glm::vec2 _size);

  void setChips(std::vector<Chip> _chips);

  //Everything stops where it is
  void stop();

  const std::vector<Chip>& getChips();

  void step();

  bool getIsStill();

  //The chip that a ray hits first, or -1
  int findChip(glm::vec3 _from, glm::vec3 _direction, float &_distance);

  //Whether another chip is in the way between two points
  bool isHidden(glm::vec3 _from, glm::vec3 _to, int _chip);

  void grab(int _chip, glm::vec3 _point);

  void drag(glm::vec3 _point);

  void release();

  void knock(float _strength);

  static const float HEIGHT;
  static const float STEP;

  //How fast the cloth stops a chip that slides
  static const float BRAKE;

private:
  //A place where a chip touches the table, the rail or another chip
  struct Contact
  {
    int key;
    int first;
    int second;
    glm::vec3 normal;
    glm::vec3 side;
    glm::vec3 across;
    glm::vec3 firstArm;
    glm::vec3 secondArm;
    float separation;
    float normalMass;
    float sideMass;
    float acrossMass;
    float push = 0.0f;
    float sidePush = 0.0f;
    float acrossPush = 0.0f;
    float hit = 0.0f;
  };

  void findContacts();

  void touchTable(int _chip);

  void touchRail(int _chip);

  void touchChips(int _first, int _second);

  void touchSamples(int _first, int _second, int _key, float _margin);

  void addContact(int _key, int _first, int _second, glm::vec3 _point, glm::vec3 _normal, float _separation);

  void keepPushes();

  void solve(float _time, bool _isSoft);

  void bounce();

  void push(Contact &_contact, glm::vec3 _amount);

  void pull(float _time);

  void move(float _time);

  void fallAsleep();

  glm::vec3 turnEasily(const Chip &_chip, glm::vec3 _amount);

  float getMass(const Contact &_contact, glm::vec3 _direction);

  glm::vec3 getSlip(const Contact &_contact);

  bool isHit(const Chip &_chip, glm::vec3 _from, glm::vec3 _direction, float &_distance);

  static const int SAMPLES = 8;
  static const int SUBSTEPS = 4;
  static const float GRAVITY;
  static const float FALL;

  //Friction on the cloth, and between two chips
  static const float CLOTH;
  static const float CLAY;

  //How easily a chip turns over, and turns like a wheel
  static const float FLIP;
  static const float WHEEL;

  std::vector<Chip> chips;
  std::vector<Contact> contacts;
  std::vector<Contact> lastContacts;

  glm::vec2 table = glm::vec2(10.0f);
  float restTime = 0.0f;
  bool isStill = true;

  int grabbed = -1;
  glm::vec3 grabArm = glm::vec3(0.0f);
  glm::vec3 grabTarget = glm::vec3(0.0f);
};

#endif

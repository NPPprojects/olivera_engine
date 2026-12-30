#include <olivera/olivera.h>

#include "ChipsDealer.h"

class ChipsCamera;

class ChipsTable : public olivera::Component
{

public:
  //A little sign that a chip has been counted
  struct Mark
  {
    glm::vec3 place;
    float due = 0.0f;
  };

  void onInitialise(std::shared_ptr<ChipsCamera> _camera);

  void onTick();

  void deal(int _count, unsigned int _seed, bool _isCalm);

  void count(bool _isCalm);

  //A finger or the mouse, from -1 to 1. True if there is a chip under it
  bool press(glm::vec2 _place);

  bool isOnChip(glm::vec2 _place);

  void drag(glm::vec2 _place);

  void release();

  void knock();

  bool getIsStill();

  //How many chips are on the table, or -1 as long as nobody has counted them
  int getTotal();

  //Seconds since the line set off, or less than 0 without a line
  float getSweepTime();

  bool getIsCounted();

  const std::vector<Mark>& getMarks();

  ChipsPhysics& getPhysics();

  static const float SWEEP;

private:
  void findMarks();

  void step(float _deltaTime);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<ChipsCamera> camera;

  ChipsDealer dealer;
  ChipsPhysics physics;
  std::vector<Mark> marks;

  int chipCount;
  unsigned int seed;
  bool isTall;
  bool isCalm;
  bool isDealing;
  bool isCounting;
  bool isCounted;
  bool isGrabbing;
  bool isTurning;
  float sweepTime;
  float waitTime;
  float leftTime;
  float grabHeight;
  glm::vec2 lastPlace;
};

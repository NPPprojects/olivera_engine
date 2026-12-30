#ifndef SITE_CHIPSDEALER_H
#define SITE_CHIPSDEALER_H

#include "ChipsPhysics.h"
#include "ChipsView.h"

#include <vector>

//Decides where the chips go, and tries it out until a piece of every one of them shows
class ChipsDealer
{

public:
  void start(int _count, unsigned int _seed, ChipsView _view);

  //Looks for a good table for about that many milliseconds, so that a page doesn't freeze. True once there is one
  bool work(float _time);

  //The chips in the air, right before they fall
  std::vector<Chip> getChips();

  //The same chips, once they lie still
  std::vector<Chip> getEnd();

  //The chips of every stack, from the bottom up. One that lies alone is a stack too
  static std::vector<std::vector<int>> findStacks(ChipsPhysics &_physics);

private:
  struct Spot
  {
    glm::vec2 place;
    int high;
  };

  float random();

  float random(float _from, float _to);

  int randomWhole(int _from, int _to);

  bool plan();

  bool findSpot(bool _isNear, float _gap, int _high, Spot &_spot);

  bool isInside(glm::vec2 _place, int _high);

  bool isFree(const Spot &_spot, float _gap);

  bool isOpen(const Spot &_spot);

  void addStack(const Spot &_spot, float _delay);

  void addGoal(const Chip &_chip, glm::vec3 _place);

  Chip addLoose(glm::vec2 _place, float _delay);

  bool isFair(ChipsPhysics &_physics);

  bool tryOut();

  int count = 0;
  int steps = 0;
  bool isFalling = false;
  ChipsPhysics physics;
  unsigned int seed = 0;
  ChipsView view;
  std::vector<Spot> spots;
  std::vector<Chip> chips;

  //Where every chip should end up
  std::vector<Chip> goals;
};

#endif

#include <olivera/olivera.h>

//The same numbers as random(seed) on the page, so a maze can be made again from its seed
class MazeRandom
{

public:
  MazeRandom(unsigned int _seed);

  double next();

  //A whole number from 0 up to, but not including, the limit
  int nextBelow(double _limit);

private:
  unsigned int state;
};

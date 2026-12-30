#include "MazeRandom.h"

MazeRandom::MazeRandom(unsigned int _seed)
{
  state = _seed;
}

double MazeRandom::next()
{
  state += 0x6D2B79F5u;
  unsigned int mixed = (state ^ (state >> 15)) * (1u | state);
  mixed = (mixed + (mixed ^ (mixed >> 7)) * (61u | mixed)) ^ mixed;
  return (mixed ^ (mixed >> 14)) / 4294967296.0;
}

int MazeRandom::nextBelow(double _limit)
{
  return (int)(next() * _limit);
}

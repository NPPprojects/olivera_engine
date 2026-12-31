#include "DuneGeometry.h"

//Plain shapes with the right sizes, for as long as the real models aren't there
class DuneStandIn
{

public:
  static DuneGeometry getFrame();

  //-1 for the magus on the left, 1 for the smith on the right
  static DuneGeometry getHand(int _side);

private:
  static void addLens(DuneGeometry &_geometry, float _side);
};

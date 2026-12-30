#include <glm/glm.hpp>

#include <vector>

class DuneShape
{

public:
  struct Grain
  {
    glm::vec3 position;
    glm::vec3 normal;
  };

  DuneShape(unsigned int _seed);

  //A bent tube that gets thinner or thicker on its way
  void addTube(std::vector<glm::vec3> _points, std::vector<float> _radius);

  //Grains lie on the outside of all tubes together, never inside one of them
  std::vector<Grain> getGrains(int _count);

  float getRandom();

  //Both are drawn around the bridge of the nose, 2.9 wide without the hands
  static DuneShape drawGlasses();

  //-1 for the hand on the left, 1 for the one on the right
  static DuneShape drawHand(float _side);

private:
  struct Piece
  {
    glm::vec3 from;
    glm::vec3 to;
    float fromRadius;
    float toRadius;
    int tube;
  };

  float getDistance(Piece _piece, glm::vec3 _point);

  std::vector<Piece> pieces;
  unsigned int seed;
  int tubeCount;
};

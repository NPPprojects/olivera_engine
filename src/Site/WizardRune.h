#include <glm/glm.hpp>

#include <vector>

//The rune, and how well a drawing matches it
class WizardRune
{

public:
  WizardRune();

  //0 to 100
  int compare(std::vector<glm::vec2> _drawn);

  //Once round the circle, then straight up through it. The circle has size 1
  std::vector<glm::vec2> getPath();

  //The same path as that many points at equal distances
  static std::vector<glm::vec2> spread(const std::vector<glm::vec2>& _points, int _count);

  static float getLength(const std::vector<glm::vec2>& _points);

  //How well a drawing has to match for the staff to cast
  static const int PASS;

private:
  //Moved to the middle and scaled to size 1
  std::vector<glm::vec2> fit(const std::vector<glm::vec2>& _points, float& _length);

  static const int COUNT = 64;

  std::vector<glm::vec2> path;

  //Round the circle either way
  std::vector<std::vector<glm::vec2>> runes;
  std::vector<float> lengths;
};

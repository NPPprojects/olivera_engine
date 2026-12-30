#include <glm/glm.hpp>

//Complex numbers, x is the real part and y the imaginary one. Always in doubles, one lap makes everything 2352 times bigger
class PictureMaths
{

public:
  static glm::dvec2 multiply(glm::dvec2 _a, glm::dvec2 _b);

  static glm::dvec2 divide(glm::dvec2 _a, glm::dvec2 _b);

  static glm::dvec2 logarithm(glm::dvec2 _z);

  static glm::dvec2 exponential(glm::dvec2 _z);

  //From 0 to 1 while the value goes from start to end, slow at both
  static double ease(double _start, double _end, double _value);

  static int wrap(int _value, int _count);
};

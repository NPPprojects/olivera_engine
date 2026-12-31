#include <glm/glm.hpp>

#include <vector>

struct DuneGeometry;

//Something that can say how far any point is from its surface, less than zero inside
class DuneForm
{

public:
  virtual ~DuneForm() {}

  virtual float getDistance(glm::vec3 _point) = 0;

  virtual int getMaterial(glm::vec3 _point) = 0;
};

//Smooth skin around a form, with its real normals
class DuneClay
{

public:
  static void addSkin(DuneGeometry &_geometry, DuneForm &_form, glm::vec3 _low, glm::vec3 _high, float _cell, bool _isMirrored = false);

private:
  static glm::vec3 getSlope(DuneForm &_form, glm::vec3 _point, float _reach);
};

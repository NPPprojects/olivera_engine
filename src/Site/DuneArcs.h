#ifndef DUNE_ARCS_H
#define DUNE_ARCS_H

#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

//Draws everything that is only light: lightning, sparks, and haze
class DuneArcs : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera);

  void onDisplay();

  //Colors can be brighter than white. The middle of a line is white where its heat is 1, and has its own color at 0
  void addLine(const std::vector<glm::vec3> &_points, const std::vector<float> &_widths, const std::vector<glm::vec3> &_colors, float _heat);

  //Haze is wide and even, anything else is bright in its middle
  void addGlow(glm::vec3 _position, float _size, glm::vec3 _color, bool _isHaze);

private:
  void addCorner(glm::vec3 _position, glm::vec2 _place, glm::vec3 _color, float _kind);

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::vector<float> corners;
  GLuint VAO;
  GLuint VBO;
};

#endif

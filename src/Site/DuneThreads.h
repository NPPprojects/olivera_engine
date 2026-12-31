#ifndef DUNE_THREADS_H
#define DUNE_THREADS_H

#include <olivera/olivera.h>

#include <vector>

class DuneCamera;

//Draws everything that is only light: thin lines, and small signs
class DuneThreads : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneCamera> _camera);

  void onDisplay();

  //Colors can be brighter than white
  void addLine(const std::vector<glm::vec3> &_points, const std::vector<float> &_widths, const std::vector<glm::vec3> &_colors);

  //0 is a star, 1 to 8 are signs that mean nothing, 9 is haze
  void addSign(glm::vec3 _position, float _size, float _angle, glm::vec3 _color, int _sign);

private:
  void addCorner(glm::vec3 _position, glm::vec2 _place, glm::vec3 _color, float _kind);

  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::vector<float> corners;
  GLuint VAO;
  GLuint VBO;
};

#endif

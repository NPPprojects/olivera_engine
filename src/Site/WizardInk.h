#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <vector>

class WizardLayout;

//Draws with a brush, in pixels of the page. What it draws stands in the world at some depth, facing the camera
class WizardInk
{

public:
  WizardInk(std::shared_ptr<WizardLayout> _layout);

  void clear();

  void setDepth(float _z);

  //Further from this point in that direction it's that much closer, for each pixel
  void setSlope(glm::vec2 _from, glm::vec2 _direction, float _slope);

  void setIsPaper(bool _isPaper);

  //Filled, every point has to be visible from the first
  void drawFan(const std::vector<glm::vec2>& _points);

  void drawStrip(const std::vector<glm::vec2>& _left, const std::vector<glm::vec2>& _right);

  void drawLine(const std::vector<glm::vec2>& _points, float _width);

  void drawLoop(std::vector<glm::vec2> _points, float _width);

  //Thin at the start and the end
  void drawBrush(const std::vector<glm::vec2>& _points, float _width);

  void drawDisc(glm::vec2 _center, float _radius);

  void drawArc(glm::vec2 _center, float _radius, float _from, float _to, float _width);

  //Sends it to the graphics card and draws all of it, with the shader that is in use
  void draw();

  static std::vector<glm::vec2> arc(glm::vec2 _center, float _radius, float _from, float _to);

  static glm::vec2 turn(float _angle);

  static glm::vec2 getSide(const std::vector<glm::vec2>& _points, int _index);

private:
  void addPoint(glm::vec2 _point);

  std::shared_ptr<WizardLayout> layout;
  std::vector<glm::vec4> vertices;

  float depth;
  glm::vec2 from;
  glm::vec2 direction;
  float slope;
  float shade;

  GLuint VAO;
  GLuint VBO;
};

#include <olivera/olivera.h>

#include <glm/glm.hpp>

//Where everything is in the picture. Measured in pixels of the page from the top left, like the page does it,
//and in units of the world, where the picture is a window at z = 0 that the camera looks through
class WizardLayout
{

public:
  void setSize(float _width, float _height);

  //From the page to the window at z = 0
  glm::vec3 toWorld(glm::vec2 _pixels);

  //The point at that depth which is seen there from the middle of the picture
  glm::vec3 toDepth(glm::vec2 _pixels, float _z);

  glm::vec2 toPixels(glm::vec3 _world, glm::vec3 _eye);

  static float smooth(float _from, float _to, float _value);

  static float hash(float _i, float _j);

  static float noise(float _x, float _y);

  //Distance from the camera to the window
  static const float DISTANCE;

  //How far away the tower is
  static const float TOWER_DEPTH;

  float width = 0.0f;
  float height = 0.0f;
  bool isTall = false;

  //Pixels in one unit of the world, and how big the drawing is
  float unit = 100.0f;
  float size = 1.0f;

  glm::vec3 eye;
  glm::vec2 hand;
  glm::vec2 orb;
  glm::vec2 rune;
  float runeRadius = 70.0f;
  glm::vec2 screen;
  glm::vec2 frame;
  glm::vec2 frameSize;
  glm::vec2 tower;
  float towerSize = 1.0f;
  glm::vec2 target;
  float burstRadius = 158.0f;
  glm::vec2 moon;
  float moonRadius = 34.0f;
  float horizon = 0.0f;
};

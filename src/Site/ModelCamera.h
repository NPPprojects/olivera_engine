#include <olivera/olivera.h>

class ModelShape;

//Walks around the model, as close as it can get while it turns
class ModelCamera : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<ModelShape> _shape);

  void onStart();

  void onTick();

  void turn(float _yaw, float _pitch);

  void zoomBy(float _times);

  void goHome();

  void stop();

  void hold();

  void setSpeed(glm::vec2 _speed);

  glm::vec2 getSpeed();

  void setIsCalm(bool _isCalm);

  bool getIsCalm();

  void setIsHeld(bool _isHeld);

  float getZoom();

  float getPitch();

  float getPageWidth();

  //Size of a pixel at a distance of 1
  float getPixelSize();

  glm::vec3 getFront();

  glm::vec3 getRight();

  glm::vec3 getUp();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

private:
  void move(float _deltaTime);

  void place();

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::Transform> transform;
  std::weak_ptr<ModelShape> shape;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  float yaw;
  float pitch;
  float zoom;
  glm::vec2 speed;

  bool isTouched;
  bool isHeld;
  bool isGoingHome;
  bool isCalm;
};

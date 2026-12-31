#ifndef DUNE_CAMERA_H
#define DUNE_CAMERA_H

#include <olivera/olivera.h>

class DuneCamera : public olivera::Component
{

public:
  void onInitialise();

  void onStart();

  void onTick();

  //0 is the glasses over the dunes, 1 the two hands that hold them, 2 the flame from nearby
  void setView(float _view, bool _isNow);

  void setIsPlaying(bool _isPlaying);

  bool getIsPlaying();

  float getView();

  //Seconds since the start and since the last frame, both stand still while the scene doesn't play
  float getTime();

  float getStep();

  glm::vec3 getPosition();

  glm::vec3 getShapePosition();

  //World units in a centimetre of the Frame and the hands
  float getShapeScale();

  float getShapeRoll();

  float getShapeYaw();

  //How many times more of the sky shows than this lens would see
  float getSpread();

  float getFlameScale();

  //How much the foot of the picture goes over into the color of the page
  float getFade();

  std::shared_ptr<olivera::CurrentCamera> getCurrentContext();

  //The page moves the camera through this
  static std::weak_ptr<DuneCamera> pageCamera;

private:
  struct View
  {
    glm::vec3 position;
    glm::vec3 target;
    float angle;
    glm::vec3 shapePosition;
    float shapeScale;
    float shapeRoll;
    float shapeYaw;
    float spread;
    float flameScale;
    float fade;
  };

  View getWideView(int _number);

  View getTallView(int _number);

  View mixViews(View _from, View _to, float _amount);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::Transform> transform;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  View current;

  bool isPlaying;
  float view;
  float targetView;
  float time;
  float step;
};

#endif

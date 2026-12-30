#ifndef SNEEZECAMERA_H
#define SNEEZECAMERA_H

#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <vector>

class SneezeSound;

//Looks at the sound without perspective, so that a moment is as far to the right in the front as in the back.
//The sound is cut into rows that stand above each other. Sizes are in pixels of the page
class SneezeCamera : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<SneezeSound> _sound);

  void onStart();

  void onTick();

  glm::mat4 getProjection();

  glm::mat4 getView(int _row);

  glm::vec2 project(int _row, float _time, float _height, float _depth);

  int getRowCount();

  int getLineCount();

  float getRowLength();

  float getWidth();

  float getDepth();

  float getPeak();

  float getLaneSpace();

  float getLane(int _lane);

  float getPixelRatio();

  bool getIsSmall();

  bool getIsStill();

  float* getLabels();

private:
  void readInput(float _deltaTime);

  void turnBack(float _deltaTime);

  void placeLabels();

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<SneezeSound> sound;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  glm::vec2 pageSize;
  float pixelRatio;
  float turn;
  float tilt;
  int mouseX;
  int mouseY;
  bool isHeld;
  bool isLaidOut;

  std::vector<float> labels;
};

#endif

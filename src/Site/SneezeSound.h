#ifndef SNEEZESOUND_H
#define SNEEZESOUND_H

#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <vector>

//What there is to draw: the sound, how much of it has been heard, and what was marked in it
class SneezeSound : public olivera::Component
{

public:
  enum State
  {
    WAITING,
    PLAYING,
    DONE,
    EXAMPLE
  };

  enum Lane
  {
    SNEEZE,
    YOU,
    DETECTOR
  };

  struct Mark
  {
    int lane;
    float start;
    float length;
    bool isRight;
  };

  void onInitialise();

  void onTick();

  void hear(const float* _power, int _frameCount, int _binCount, float _binWidth, float _frameLength, float _firstFrame);

  void setState(int _state);

  void setTime(float _time);

  void addMark(int _lane, float _start, float _length, bool _isRight);

  void clearMarks();

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  void setIsCalm(bool _isCalm);

  std::vector<float> getLoudness(int _lineCount, int _smoothing);

  int getState();

  float getTime();

  float getReveal();

  float getFrameLength();

  float getFirstFrame();

  int getFrameCount();

  int getVersion();

  std::vector<Mark> getMarks();

  glm::vec3 getPaper();

  glm::vec3 getInk();

  bool getIsCalm();

  bool getIsStill();

  //Seconds in the whole sound
  static const float LENGTH;

private:
  std::weak_ptr<olivera::Core> core;

  std::vector<float> power;
  std::vector<Mark> marks;

  int frameCount;
  int binCount;
  int version;
  int state;
  float binWidth;
  float frameLength;
  float firstFrame;
  float time;
  float reveal;
  glm::vec3 paper;
  glm::vec3 ink;
  bool isCalm;
};

#endif

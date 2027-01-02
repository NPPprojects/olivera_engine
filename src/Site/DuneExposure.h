#ifndef DUNE_EXPOSURE_H
#define DUNE_EXPOSURE_H

#include <olivera/olivera.h>

//Catches the whole scene with all its light, and develops it like film: glow, tones and grain.
//Draws fewer pixels by itself when the graphics chip can't keep up
class DuneExposure : public olivera::Component
{

public:
  void onInitialise();

  //Whether the chip can draw light brighter than white. Its answer waits for everything it still has to do, so ask late
  void findFormat();

  void onTick();

  //Everything drawn from here on is caught
  void onDisplay();

  void develop(float _time);

  int getHeight();

  //2 is everything, 0 the least
  int getDetail();

  int getShadowPause();

  //Too slow even with the least
  bool getIsHopeless();

  float getFrameTime();

  int getLevel();

  void setLevel(int _level);

  static std::weak_ptr<DuneExposure> pageExposure;

private:
  struct Buffer
  {
    GLuint FBO = 0;
    GLuint texture = 0;
    int width = 0;
    int height = 0;
  };

  void measure();

  void resize();

  void createBuffer(Buffer &_buffer, int _width, int _height);

  void drawSquare();

  static const int GLOWS = 5;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::ShaderProgram> glowShader;
  std::weak_ptr<olivera::ShaderProgram> developShader;
  std::weak_ptr<olivera::VertexArray> square;

  Buffer picture;
  Buffer glows[GLOWS];
  GLuint sampleFBO;
  GLuint sampleBuffer;
  GLuint depthBuffer;
  GLenum format;
  int samples;

  int level;
  int tries;
  int frames;
  int pauses;
  int quiet;
  bool isFixed;
  bool isHopeless;
  float total;
  float average;
};

class DuneDevelop : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneExposure> _exposure, std::shared_ptr<class DuneCamera> _camera);

  void onDisplay();

private:
  std::weak_ptr<DuneExposure> exposure;
  std::weak_ptr<class DuneCamera> camera;
};

#endif

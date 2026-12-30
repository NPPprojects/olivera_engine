#ifndef PICTUREPAINTER_H
#define PICTUREPAINTER_H

#include "PictureWalk.h"

#include <memory>
#include <string>
#include <vector>

class PictureBuffer;
class PictureText;

//Draws what PictureWalk sees. Coarser on a slow machine while it moves, and smoother once it stands still
class PicturePainter : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<PictureWalk> _walk);

  //The camera that turns into text draws plain tones, the engraved lines are too fine for it
  void setText(std::shared_ptr<PictureText> _text, std::shared_ptr<olivera::CurrentCamera> _camera);

  void onTick();

  void onDisplay();

#ifdef __EMSCRIPTEN__
  //Compiling takes seconds on some machines, and loadShaders keeps the page waiting for it. So compile the same thing in
  //the background first: the browser remembers it, and is quick the second time. Returns true once it's done
  bool prepareShaders();
#endif

  //Compile the shader. Returns false if this machine can't
  bool loadShaders();

  //Shadows on the walls never change, so draw them once
  void bake();

  //One small picture of a room, so the first real one is quick
  void warm(int _room);

  //The whole loop as plain brightness, for the terminal
  unsigned char* getTones(int _width, int _height);

  //The page has another picture of the desktop. Returns true if it needs a frame to show it
  bool changeDesk();

  float getQuality();

  float getScale();

private:
  struct Sheet
  {
    glm::vec4 plate = glm::vec4(0.0f);
    glm::vec2 jitter = glm::vec2(0.0f);
    float pixelRatio = 1.0f;
    float line = 3.3f;
    bool isTone = false;
  };

  void draw(PictureWalk::View _view, glm::dvec3 _hole, Sheet _sheet);

  void drawSquare();

  Sheet getSheet(float _quality);

  void drawTones(int _width, int _height, PictureWalk::View _view);

  void drawText();

  void drawMoving(float _quality);

  //Average a few slightly shifted pictures, one more every time
  void drawStill();

  void addStill(int _shift, float _weight);

  //Draw only this part of the page, and say how much of it that is
  double setScissor(std::vector<glm::dvec2> _corners);

  //Only the monitor again, the rest of the picture is still right
  void drawMonitor();

  //The flame goes on while you stand still. Blending it into the picture keeps the lines smooth
  void drawFlame();

  //You stand still in the control room or next to it
  bool getIsAtMonitor();

  bool getSeesMonitor();

  void uploadDesk();

  void tune(double _frameTime);

#ifdef __EMSCRIPTEN__
  void compileInBackground(std::string _path, GLenum _type);
#endif

  //How coarse the picture can get, step by step
  static const std::vector<float> COARSE;

  const int TILE = 448;
  const int PASSES = 14;
  const int MONITOR_PASSES = 8;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<PictureWalk> walk;
  std::weak_ptr<PictureText> text;
  std::weak_ptr<olivera::CurrentCamera> textContext;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::ShaderProgram> copyShader;
  std::weak_ptr<olivera::VertexArray> mesh;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  std::shared_ptr<PictureBuffer> shadows;
  std::shared_ptr<PictureBuffer> moving;
  std::shared_ptr<PictureBuffer> still;
  std::shared_ptr<PictureBuffer> tones;
  std::weak_ptr<PictureBuffer> shown;
  std::vector<unsigned char> tonePixels;

  GLuint preparedProgram;

  GLuint deskTexture;
  bool hasDesk;
  bool isDeskOld;
  bool isMonitorOld;
  int flameFrames;

  int stillFrames;
  int passes;
  float scale;

  //A slower machine gets a coarser picture while it moves
  std::vector<double> recent;
  int level;
  int blame;
  int good;
  int climbs;
  double test;
  bool isWeak;
};

#endif

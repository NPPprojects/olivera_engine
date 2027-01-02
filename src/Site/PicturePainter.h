#ifndef PICTUREPAINTER_H
#define PICTUREPAINTER_H

#include "PictureWalk.h"

#include <memory>
#include <string>
#include <vector>

class PictureBuffer;
class PictureFireball;
class PictureText;

//Draws what PictureWalk sees. Coarser on a slow machine while it moves, and smoother once it stands still
class PicturePainter : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<PictureWalk> _walk);

  //The camera that turns into text draws plain tones, the engraved lines are too fine for it
  void setText(std::shared_ptr<PictureText> _text, std::shared_ptr<olivera::CurrentCamera> _camera);

  void setFireball(std::shared_ptr<PictureFireball> _fireball);

  void onTick();

  void onDisplay();

#ifdef __EMSCRIPTEN__
  //Compiling takes seconds on some machines, and would keep the page waiting. So do it in the background, and loadShaders
  //takes what comes out of it. Returns true once it's done
  bool prepareShaders();

  //The same for the one with the fireball in it, which is only needed once somebody has found that
  bool prepareBall();
#endif

  //Compile the shader. Returns false if this machine can't
  bool loadShaders();

  //Everything the ball needs, drawn once where nobody sees it, so that the first throw is as smooth as the next one
  bool loadBall();

  bool getHasBall();

  //Shadows on the walls never change, so draw them once
  void bake();

  //One small picture of a room, so the first real one is quick
  void warm(int _room);

  //The whole loop as plain brightness, for the terminal. While it is turning this can be the one before
  unsigned char* getTones(int _width, int _height, bool _isTurning);

  //The page has another picture of the desktop. Returns true if it needs a frame to show it
  bool changeDesk();

  //The page has the drawn hands of the Journey room. Load them in eight parts, one in each frame, because all of them
  //together would hold it up
  void loadHandPart(int _part);

  //Then let them take the place of the plain ones.
  //The box is what they show, left, bottom, width and height, and the lens is the right one's middle and half its size
  //Returns true if they can be seen from here, then the picture has to be drawn again
  bool loadHands(glm::vec4 _box, glm::vec4 _lens);

  void setIsCalm(bool _isCalm);

  //The monitor on the right shows the engine at work. The page's canvas or picture is in its pictureEngine. Always takes it,
  //and draws everything again if it is the first one and can be seen from here
  void showEngine();

  //The page's canvas has changed. Only takes it while you stand in the control room. Returns true if it needs a frame
  bool changeEngine();

  //Its corners on the page, from the top left and clockwise. The depth is counted as in PictureWalk::getMonitor
  std::vector<glm::dvec2> getEngine(int _depth);

  //How much this machine can draw in one frame, which the page finds out: how sharp the picture is while it moves, in how
  //many frames the light of the flame goes around it, and whether even the least is too much
  void setEffort(float _quality, int _flameParts, bool _isWeak);

  //1 when the picture is as sharp as the page while it moves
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

  void drawWith(std::shared_ptr<olivera::ShaderProgram> _program, PictureWalk::View _view, glm::dvec3 _hole, Sheet _sheet);

  //The flame and the lightning, over the finished picture. That is an average of many, and they would leave ghosts in it
  void drawLive(Sheet _sheet);

  void loadLive();

  //When each of the smith's bare wires sparks
  void planBolts();

  //The parts of the window where something of that can be, as x, y, width and height in pixels from the bottom left
  std::vector<glm::ivec4> findLive();

  //The same shader with a word defined, as a file. Without a ball it costs less, and draws the same as long as there is none
  std::string writeShader(std::string _name, std::string _word);

  void drawSquare();

  Sheet getSheet(float _quality);

  void drawTones(int _width, int _height, PictureWalk::View _view);

  void startTones(int _width, int _height, PictureWalk::View _view);

  //Everything that has to be there before the picture opens
  void prepareSheets();

  //What was compiled in the background, if that worked
  std::shared_ptr<olivera::ShaderProgram> takePrepared(GLuint _program);

  void drawText();

  void drawMoving(float _quality);

  //With a ball. If all of it is text, only what shows through the gap
  void drawBall();

  //Average a few slightly shifted pictures, one more every time. On a slow chip one of them takes longer than a frame,
  //and the page moves on top of it. So each gets a few frames, one part after the other
  void drawStill();

  void beginStill();

  //How many parts, so that one is as much to draw as a frame while you move
  int getParts();

  void addStill(int _shift, float _weight);

  //Draw only this part of the page, and return which pixels that is: left, bottom, width and height
  glm::ivec4 setScissor(std::vector<glm::dvec2> _corners, std::shared_ptr<PictureBuffer> _buffer, double _pixelRatio);

  //Only the monitor again, the rest of the picture is still right
  void drawMonitor();

  //The same for the engine's
  void drawEngine();

  void drawScreen(std::vector<glm::dvec2> _corners, int _most);

  //The light of the flame goes on while you stand still. Blending it into the picture keeps the lines smooth
  void drawFlame();

  //You stand still in the control room or next to it
  bool getIsAtMonitor();

  bool getSeesMonitor();

  void uploadDesk();

  void uploadEngine();

#ifdef __EMSCRIPTEN__
  bool compileInBackground(GLuint &_program, std::string _path);

  void addShader(GLuint _program, std::string _path, GLenum _type);
#endif

  static const float BALL_QUALITY;

  //How long the plain hands take to turn into the drawn ones, in seconds
  const float HANDS_SECONDS = 0.7f;

  //How long the picture takes to follow the light of the flame
  const float FLAME_SECONDS = 0.15f;

  //Every round is shifted a little. If the last one counted for nearly everything, fine lines would tremble
  const float MOST_WEIGHT = 0.5f;

  //How finely findLive looks
  const int LIVE_COLUMNS = 40;
  const int LIVE_ROWS = 25;

  const int TILE = 448;
  const int PASSES = 14;
  const int MONITOR_PASSES = 8;

  //It changes with every frame, nobody sees the difference
  const int ENGINE_PASSES = 4;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<PictureWalk> walk;
  std::weak_ptr<PictureText> text;
  std::weak_ptr<PictureFireball> fireball;
  std::weak_ptr<olivera::CurrentCamera> textContext;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::ShaderProgram> ballShader;
  std::weak_ptr<olivera::ShaderProgram> liveShader;
  std::shared_ptr<olivera::ShaderProgram> ownShader;
  std::shared_ptr<olivera::ShaderProgram> ownBall;
  std::shared_ptr<olivera::ShaderProgram> ownLive;
  std::weak_ptr<olivera::ShaderProgram> copyShader;
  std::weak_ptr<olivera::VertexArray> mesh;
  std::shared_ptr<olivera::CurrentCamera> cameraContext;

  std::shared_ptr<PictureBuffer> shadows;
  std::shared_ptr<PictureBuffer> moving;
  std::shared_ptr<PictureBuffer> still;
  std::shared_ptr<PictureBuffer> tones;
  std::shared_ptr<PictureBuffer> characters;
  std::weak_ptr<PictureBuffer> shown;
  std::vector<unsigned char> tonePixels;
  GLuint toneBuffer;
  size_t toneBytes;
  GLsync toneFence;
  double toneTime;
  int toneWidth;

  GLuint preparedProgram;
  GLuint preparedBall;
  GLuint preparedLive;
  bool hasLive;

  //Two for each wire, because sparks still fall when the next ones start: which shapes, seconds since it began, how long it lasts
  static const int WIRES = 6;
  glm::vec3 bolts[WIRES * 2];
  bool hasBall;

  //Lines, form, depth and kind, see picture.frag
  GLuint handTextures[4];
  float hands;
  glm::vec4 handsBox;
  glm::vec4 lens;
  bool isCalm;

  GLuint deskTexture;
  bool hasDesk;
  bool isDeskOld;
  bool isMonitorOld;

  GLuint engineTexture;
  bool hasEngine;
  bool isEngineOld;
  int flameFrames;
  bool isUnderText;

  int stillFrames;
  int passes;
  int stillPart;
  int stillParts;
  float scale;

  float movingQuality;
  int flameParts;
  bool isWeak;
};

#endif

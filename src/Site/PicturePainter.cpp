#include "PicturePainter.h"
#include "PictureBuffer.h"
#include "PictureFireball.h"
#include "PictureMaths.h"
#include "PicturePage.h"
#include "PictureText.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

const std::vector<float> PicturePainter::COARSE = { 1.0f, 0.84f, 0.70f, 0.58f, 0.48f, 0.40f };

//The ball's light has shadows that move, and those cost half as much again
const float PicturePainter::BALL_QUALITY = 0.84f;

void PicturePainter::onInitialise(std::shared_ptr<PictureWalk> _walk)
{
  core = getCore();
  walk = _walk;
  mesh = core.lock()->getResources()->load<olivera::VertexArray>("PostProcessingSquare");
  cameraContext = std::make_shared<olivera::CurrentCamera>();
  core.lock()->getCameraList()->addCamera(cameraContext);

  shadows = std::make_shared<PictureBuffer>(false);
  moving = std::make_shared<PictureBuffer>(false);
  still = std::make_shared<PictureBuffer>(true);
  tones = std::make_shared<PictureBuffer>(false);

  preparedProgram = 0;
  preparedBall = 0;
  preparedLive = 0;
  hasLive = false;
  hasBall = false;

  //One pixel, until there is a desktop
  unsigned char pixel[4] = { 0, 0, 0, 255 };
  glGenTextures(1, &deskTexture);
  glBindTexture(GL_TEXTURE_2D, deskTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);
  glGenTextures(4, handTextures);
  for (int i = 0; i < 4; i++)
  {
    glBindTexture(GL_TEXTURE_2D, handTextures[i]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
  hands = 0.0f;
  handsBox = glm::vec4(0.0f, 0.0f, 1.0f, 1.0f);
  lens = glm::vec4(0.2f, 1.0f, 0.1f, 0.1f);
  isCalm = false;
  glGenTextures(1, &engineTexture);
  glBindTexture(GL_TEXTURE_2D, engineTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);
  hasEngine = false;
  isEngineOld = false;
  hasDesk = false;
  isDeskOld = false;
  isMonitorOld = false;
  flameFrames = 0;
  isUnderText = false;

  stillFrames = 0;
  passes = 0;
  scale = 1.0f;
  level = 0;
  blame = 0;
  good = 0;
  climbs = 0;
  test = 0.0;
  isWeak = false;
}

void PicturePainter::setText(std::shared_ptr<PictureText> _text, std::shared_ptr<olivera::CurrentCamera> _camera)
{
  text = _text;
  textContext = _camera;
}

void PicturePainter::setFireball(std::shared_ptr<PictureFireball> _fireball)
{
  fireball = _fireball;
}

std::string PicturePainter::writeShader(std::string _name, std::string _word)
{
  //The engine loads shaders from files, so make one: the same, with a line after the first
  std::string start = "/tmp/" + _name;
  if (const char* folder = std::getenv("TEMP"))
  {
    //Windows has another place for it
    start = std::string(folder) + "/" + _name;
  }
  std::ifstream file("../resources/shaders/VertFragFiles/picture.frag");
  std::ofstream shader(start + ".frag");
  std::string line;
  std::getline(file, line);
  shader << line << "\n#define " << _word << "\n" << file.rdbuf();

  std::ofstream list(start + "Shader.txt");
  list << "../resources/shaders/VertFragFiles/framebufferScreen.vert\n" << start << ".frag\n";
  return start;
}

#ifdef __EMSCRIPTEN__
void PicturePainter::addShader(GLuint _program, std::string _path, GLenum _type)
{
  //The browser only recognises it if every letter is the same as in ShaderProgram
  std::ifstream file(_path);
  std::string line;
  std::getline(file, line);
  std::string code = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp samplerCube;\n";
  while (!file.eof())
  {
    std::getline(file, line);
    code += line + "\n";
  }

  GLuint compiled = glCreateShader(_type);
  const char* text = code.c_str();
  glShaderSource(compiled, 1, &text, NULL);
  glCompileShader(compiled);
  glAttachShader(_program, compiled);
  glDeleteShader(compiled);
}

bool PicturePainter::compileInBackground(GLuint &_program, std::string _path)
{
  if (_program == 0)
  {
    _program = glCreateProgram();
    addShader(_program, "../resources/shaders/VertFragFiles/framebufferScreen.vert", GL_VERTEX_SHADER);
    addShader(_program, _path, GL_FRAGMENT_SHADER);
    glLinkProgram(_program);
  }

  //GL_COMPLETION_STATUS_KHR, print.js only asks if the browser has it
  GLint isCompleted = 0;
  glGetProgramiv(_program, 0x91B1, &isCompleted);
  return isCompleted;
}

bool PicturePainter::prepareShaders()
{
  if (preparedProgram == 0)
  {
    writeShader("pictureNoBall", "NO_BALL");
    writeShader("pictureLive", "LIVE");
  }
  bool isDone = compileInBackground(preparedProgram, "/tmp/pictureNoBall.frag");

  //The picture doesn't wait for this one, see onTick
  compileInBackground(preparedLive, "/tmp/pictureLive.frag");
  return isDone;
}

bool PicturePainter::prepareBall()
{
  return compileInBackground(preparedBall, "../resources/shaders/VertFragFiles/picture.frag");
}
#endif

bool PicturePainter::loadShaders()
{
  shader = core.lock()->getResources()->create<olivera::ShaderProgram>(std::string("pictureNoBallShader"), writeShader("pictureNoBall", "NO_BALL") + "Shader.txt");
  if (preparedLive == 0)
  {
    loadLive();
  }
  copyShader = core.lock()->getResources()->create<olivera::ShaderProgram>(std::string("pictureCopyShader"), std::string("../resources/shaders/pictureCopyShader.txt"));

  GLint isLinked = 0;
  glGetProgramiv(shader.lock()->getID(), GL_LINK_STATUS, &isLinked);
  GLint isCopyLinked = 0;
  glGetProgramiv(copyShader.lock()->getID(), GL_LINK_STATUS, &isCopyLinked);
  if (preparedProgram != 0)
  {
    glDeleteProgram(preparedProgram);
  }
  return isLinked && isCopyLinked;
}

void PicturePainter::loadLive()
{
  liveShader = core.lock()->getResources()->create<olivera::ShaderProgram>(std::string("pictureLiveShader"), writeShader("pictureLive", "LIVE") + "Shader.txt");
  GLint isLinked = 0;
  glGetProgramiv(liveShader.lock()->getID(), GL_LINK_STATUS, &isLinked);
  hasLive = isLinked;

  //Until now the flame was a part of the picture
  passes = 0;
}

bool PicturePainter::loadBall()
{
  if (!ballShader.expired())
  {
    return hasBall;
  }
  ballShader = core.lock()->getResources()->create<olivera::ShaderProgram>(std::string("pictureShader"), std::string("../resources/shaders/pictureShader.txt"));
  GLint isLinked = 0;
  glGetProgramiv(ballShader.lock()->getID(), GL_LINK_STATUS, &isLinked);
  hasBall = isLinked;
  if (preparedBall != 0)
  {
    glDeleteProgram(preparedBall);
  }
  if (!hasBall)
  {
    return false;
  }

  //The first use of a program on each kind of sheet takes a while. The text's own is cleared before it is drawn again
  Sheet sheet;
  sheet.plate = glm::vec4(48.0f, 30.0f, 48.0f, 30.0f);
  tones->resize(96, 60);
  for (int i = 0; i < 2; i++)
  {
    sheet.isTone = i == 1;
    tones->bind();
    if (i == 1)
    {
      glBindFramebuffer(GL_FRAMEBUFFER, textContext.lock()->getFrameBuffer()->getFBO());
      glViewport(0, 0, 8, 8);
    }
    drawWith(ballShader.lock(), walk.lock()->getStraightView(1, 0.0), glm::dvec3(0.0), sheet);
  }
  glFlush();
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return true;
}

bool PicturePainter::getHasBall()
{
  return hasBall;
}

/**********************************************************DRAWING*************************************************************************/

void PicturePainter::drawSquare()
{
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(mesh.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, mesh.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glUseProgram(0);
}

void PicturePainter::draw(PictureWalk::View _view, glm::dvec3 _hole, Sheet _sheet)
{
  if (hasBall == true && fireball.lock()->getIsActive() == true)
  {
    drawWith(ballShader.lock(), _view, _hole, _sheet);
  }
  else
  {
    drawWith(shader.lock(), _view, _hole, _sheet);
  }
}

void PicturePainter::drawWith(std::shared_ptr<olivera::ShaderProgram> _program, PictureWalk::View _view, glm::dvec3 _hole, Sheet _sheet)
{
  PictureWalk::State* state = walk.lock()->getState();
  glm::vec2 hover = glm::vec2(-1.0f, state->hoverA);
  if (state->hoverA > 0.01)
  {
    hover.x = state->hover;
  }

  const char* HAND_NAMES[4] = { "uLines", "uForm", "uDepth", "uKind" };
  for (int i = 0; i < 4; i++)
  {
    glActiveTexture(GL_TEXTURE3 + i);
    glBindTexture(GL_TEXTURE_2D, handTextures[i]);
  }
  glActiveTexture(GL_TEXTURE7);
  glBindTexture(GL_TEXTURE_2D, engineTexture);
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, deskTexture);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, shadows->getTexture());

  _program->useShader();
  for (int i = 0; i < 4; i++)
  {
    _program->setInt(HAND_NAMES[i], 3 + i);
  }
  _program->setFloat("uHands", hands);
  _program->setVec4("uHandsBox", handsBox);
  _program->setVec4("uLens", lens);
  //A ball can fly in front of the flame, and then nothing stands still anyway
  bool isFlameLive = hasLive && !fireball.lock()->getIsActive();
  _program->setFloat("uFlame", (float)(isFlameLive == (_program == liveShader.lock())));
  if (_program == liveShader.lock())
  {
    for (int i = 0; i < WIRES * 2; i++)
    {
      _program->setVec3("uBolts[" + std::to_string(i) + "]", bolts[i]);
    }
  }
  _program->setInt("uShade", 0);
  _program->setInt("uDesk", 2);
  _program->setFloat("uDeskOn", (float)hasDesk);
  _program->setInt("uEngine", 7);
  _program->setFloat("uEngineOn", (float)hasEngine);
  _program->setFloat("uBake", 0.0f);
  _program->setVec4("uPlate", _sheet.plate);
  _program->setVec2("uJit", _sheet.jitter);
  _program->setFloat("uPxr", _sheet.pixelRatio);
  _program->setFloat("uLine", _sheet.line);
  _program->setFloat("uTone", (float)_sheet.isTone);
  _program->setVec2("uWa", glm::vec2(_view.wa));
  _program->setVec2("uPa", glm::vec2(_view.pa));
  _program->setVec2("uDc", glm::vec2(_view.dc));
  _program->setVec2("uAl", glm::vec2(_view.al));
  _program->setVec2("uPass", glm::vec2(_view.pass));
  _program->setFloat("uBase", _view.base);
  _program->setVec2("uCam", glm::vec2(walk.lock()->getHead()));
  _program->setFloat("uT", state->time);
  _program->setVec3("uHole", glm::vec3(_hole));
  _program->setVec2("uHover", hover);
  int thing = walk.lock()->getHighlighted();
  _program->setVec3("uThing", glm::vec3(PictureThings::getMiddle(thing)));
  _program->setVec3("uThingHalf", glm::vec3(PictureThings::getHalf(thing)));
  _program->setFloat("uThingOn", walk.lock()->getHighlight());
  _program->setFloat("uBallRoom", fireball.lock()->getRoom());
  _program->setVec3("uBall", fireball.lock()->getPosition());
  _program->setVec3("uBallMove", fireball.lock()->getMove());
  _program->setFloat("uBallSize", fireball.lock()->getSize());
  _program->setFloat("uBallLight", fireball.lock()->getLight());
  _program->setFloat("uBurst", fireball.lock()->getBurst());
  drawSquare();
}

void PicturePainter::planBolts()
{
  //One in every stretch of 0.86 s, somewhere in its first 0.35: that makes 0.5 to 1.2 s from one to the next, never more
  //than two flashes a second. The wires take turns, so there is nearly always one that crackles
  const double EVERY = 0.86;
  const double LONGEST = 0.85;
  auto random = [](double _seed)
  {
    double value = std::sin(_seed * 127.1) * 43758.5453;
    return value - std::floor(value);
  };

  bool isOn = !isCalm && hands >= 1.0f && walk.lock()->getIsTimeRunning();
  for (int i = 0; i < WIRES * 2; i++)
  {
    int wire = i / 2;
    double turn = walk.lock()->getState()->time / EVERY + (double)wire / WIRES;
    double number = std::floor(turn) - i % 2;
    double seed = std::fmod(number, 4096.0) * 3.7 + wire * 41.3;
    double since = (turn - number) * EVERY - 0.35 * random(seed);
    if (!isOn || since < 0.0 || since > LONGEST)
    {
      since = -1.0;
    }
    bolts[i] = glm::vec3(seed, since, 0.13 + 0.12 * random(seed + 1.1));
  }
}

std::vector<glm::ivec4> PicturePainter::findLive()
{
  //Where the strands leave the cables, as in picture.frag. Metres, y from the floor and z from the far wall
  const glm::dvec3 PLACES[WIRES] = { glm::dvec3(1.215, 1.759, 1.83), glm::dvec3(1.504, 1.373, 2.03), glm::dvec3(1.469, 0.369, 1.82), glm::dvec3(0.753, 1.677, 1.70), glm::dvec3(1.061, 0.564, 1.72), glm::dvec3(1.158, 1.339, 1.95) };
  struct Box
  {
    glm::dvec2 low;
    glm::dvec2 high;
    bool isFlame;
  };
  std::vector<Box> boxes;
  glm::dvec2 head = walk.lock()->getHead();
  auto add = [&boxes, head](glm::dvec3 _place, glm::dvec2 _low, glm::dvec2 _high, bool _isFlame)
  {
    boxes.push_back({ PictureThings::project(_place + glm::dvec3(_low, 0.0), head), PictureThings::project(_place + glm::dvec3(_high, 0.0), head), _isFlame });
  };
  if (!fireball.lock()->getIsActive())
  {
    add(glm::dvec3(0.0, 0.055, 2.12), glm::dvec2(-0.17, -0.05), glm::dvec2(0.17, 0.47), true);
  }
  for (int i = 0; i < WIRES * 2; i++)
  {
    if (bolts[i].y < 0.0f)
    {
      continue;
    }
    //The light reaches further than the sparks, but those fall
    double fall = 0.10 + 2.4 * bolts[i].y * bolts[i].y;
    if (bolts[i].y < bolts[i].z)
    {
      fall = 0.42;
    }
    add(PLACES[i / 2], glm::dvec2(-0.48, -fall - 0.12), glm::dvec2(0.48, 0.42), false);
  }

  PictureWalk::View view = walk.lock()->getView();
  glm::dvec4 plate = walk.lock()->getPlate();
  glm::dvec2 cell = glm::dvec2(plate.z / LIVE_COLUMNS, plate.w / LIVE_ROWS);
  double reach = glm::length(cell) / plate.w * 1.3;
  double ratio = core.lock()->getPixelRatio();
  double height = core.lock()->getScreenHeight();
  std::vector<glm::ivec4> found;
  for (int y = 0; y < LIVE_ROWS; y++)
  {
    int start = -1;
    for (int x = 0; x <= LIVE_COLUMNS; x++)
    {
      bool isIn = false;
      if (x < LIVE_COLUMNS)
      {
        PictureWalk::Place place = walk.lock()->locate(view, walk.lock()->toPlate(glm::dvec2(plate.x + (x + 0.5) * cell.x, plate.y + (y + 0.5) * cell.y)));
        //Part of it can be in the next room, and the hands reach in front of two more
        int deeper = PictureMaths::wrap(place.room - PictureWalk::JOURNEY + 1, PictureWalk::ROOMS) - 1;
        double scale = std::exp(-PictureWalk::LS * deeper);
        glm::dvec2 w = place.w * scale;
        double around = glm::length(place.d) * scale * reach;
        for (const Box &box : boxes)
        {
          if (deeper > 2 || (box.isFlame == true && deeper > 1))
          {
            continue;
          }
          isIn = isIn || (w.x > box.low.x - around && w.y > box.low.y - around && w.x < box.high.x + around && w.y < box.high.y + around);
        }
      }
      if (isIn == true && start < 0)
      {
        start = x;
      }
      if (isIn == true || start < 0)
      {
        continue;
      }

      int left = std::floor((plate.x + start * cell.x) * ratio);
      int right = std::floor((plate.x + x * cell.x) * ratio);
      int top = std::ceil(height - (plate.y + y * cell.y) * ratio);
      int bottom = std::ceil(height - (plate.y + (y + 1) * cell.y) * ratio);
      start = -1;

      //The same stretch as in the row above makes one larger part
      bool isMore = false;
      for (glm::ivec4 &part : found)
      {
        if (part.x == left && part.z == right - left && part.y == top)
        {
          part.y = bottom;
          part.w += top - bottom;
          isMore = true;
        }
      }
      if (!isMore)
      {
        found.push_back(glm::ivec4(left, bottom, right - left, top - bottom));
      }
    }
  }
  return found;
}

void PicturePainter::drawLive(Sheet _sheet)
{
  if (!hasLive)
  {
    return;
  }
  planBolts();

  //As text there are few pixels, and it isn't the shape of the window
  glm::dvec3 hole = glm::dvec3(0.0);
  std::vector<glm::ivec4> parts;
  if (!_sheet.isTone)
  {
    hole = walk.lock()->getHole();
    parts = findLive();
    if (parts.empty())
    {
      return;
    }
    glEnable(GL_SCISSOR_TEST);
    glScissor(parts.at(0).x, parts.at(0).y, parts.at(0).z, parts.at(0).w);
  }

  //Not where the paper has a hole
  glEnable(GL_BLEND);
  glBlendFunc(GL_DST_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  drawWith(liveShader.lock(), walk.lock()->getView(), hole, _sheet);
  for (size_t i = 1; i < parts.size(); i++)
  {
    glScissor(parts.at(i).x, parts.at(i).y, parts.at(i).z, parts.at(i).w);
    liveShader.lock()->useShader();
    drawSquare();
  }
  glDisable(GL_BLEND);
  glDisable(GL_SCISSOR_TEST);
}

void PicturePainter::bake()
{
  shadows->resize(TILE * 5, TILE * PictureWalk::ROOMS);
  shadows->bind();

  //The shader can't read the sheet it is drawing on, so it gets another texture
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, deskTexture);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, deskTexture);

  shader.lock()->useShader();
  shader.lock()->setInt("uShade", 0);
  shader.lock()->setInt("uDesk", 2);
  shader.lock()->setFloat("uBake", 1.0f);
  shader.lock()->setFloat("uT", 0.0f);
  shader.lock()->setFloat("uBallRoom", -1.0f);
  drawSquare();

  //Reading a pixel waits until it's done
  unsigned char pixel[4];
  glReadPixels(0, 0, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, pixel);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PicturePainter::warm(int _room)
{
  drawTones(96, 60, walk.lock()->getStraightView(_room, 0.0));
}

void PicturePainter::drawTones(int _width, int _height, PictureWalk::View _view)
{
  tones->resize(_width, _height);
  tones->bind();
  tonePixels.resize(_width * _height * 4);

  Sheet sheet;
  sheet.plate = glm::vec4(_width, _height, _width, _height) / 2.0f;
  sheet.pixelRatio = 0.8f;
  sheet.line = 3.0f;
  sheet.isTone = true;
  draw(_view, glm::dvec3(0.0), sheet);
  glReadPixels(0, 0, _width, _height, GL_RGBA, GL_UNSIGNED_BYTE, tonePixels.data());
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

unsigned char* PicturePainter::getTones(int _width, int _height)
{
  if (isDeskOld == true)
  {
    uploadDesk();
  }
  PictureWalk::View view = walk.lock()->getPlainView(glm::dvec2(_width, _height));
  drawTones(_width, _height, view);
  return tonePixels.data();
}

PicturePainter::Sheet PicturePainter::getSheet(float _quality)
{
  Sheet sheet;
  sheet.pixelRatio = core.lock()->getPixelRatio() * _quality;
  glm::dvec4 plate = walk.lock()->getPlate();
  float height = std::round(core.lock()->getScreenHeight() * _quality);
  sheet.plate = glm::vec4(plate.x + plate.z / 2.0, 0.0, plate.z / 2.0, plate.w / 2.0) * sheet.pixelRatio;
  sheet.plate.y = height - (plate.y + plate.w / 2.0) * sheet.pixelRatio;
  if (walk.lock()->getIsTall() == true)
  {
    sheet.line = 2.9f;
  }
  scale = sheet.pixelRatio;
  return sheet;
}

void PicturePainter::drawText()
{
  if (shader.expired() || !text.lock()->getIsOn())
  {
    return;
  }

  //The text screen has chosen the size, and it isn't exactly the shape of the window
  GLint viewport[4];
  glGetIntegerv(GL_VIEWPORT, viewport);
  glm::vec2 window = glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) / core.lock()->getPixelRatio();
  glm::vec2 perPixel = glm::vec2(viewport[2], viewport[3]) / window;
  glm::vec4 plate = glm::vec4(walk.lock()->getPlate());

  Sheet sheet;
  sheet.plate = glm::vec4((plate.x + plate.z / 2.0f) * perPixel.x, (window.y - plate.y - plate.w / 2.0f) * perPixel.y, plate.z / 2.0f * perPixel.x, plate.w / 2.0f * perPixel.y);
  sheet.pixelRatio = perPixel.y;
  sheet.isTone = true;
  draw(walk.lock()->getView(), glm::dvec3(0.0), sheet);
  if (walk.lock()->getIsTimeRunning() == true)
  {
    drawLive(sheet);
  }
}

void PicturePainter::drawMoving(float _quality)
{
  Sheet sheet = getSheet(_quality);
  moving->resize(std::round(core.lock()->getScreenWidth() * _quality), std::round(core.lock()->getScreenHeight() * _quality));
  moving->bind();
  draw(walk.lock()->getView(), walk.lock()->getHole(), sheet);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  shown = moving;
  isMonitorOld = false;
  isEngineOld = false;
}

void PicturePainter::drawBall()
{
  float quality = std::min(getQuality(), BALL_QUALITY);
  int width = std::round(core.lock()->getScreenWidth() * quality);
  int height = std::round(core.lock()->getScreenHeight() * quality);
  bool isSame = shown.lock() == moving && moving->getWidth() == width && moving->getHeight() == height;
  if (!isUnderText || !isSame || !text.lock()->getIsEverywhere())
  {
    drawMoving(quality);
    isUnderText = text.lock()->getIsEverywhere();
    return;
  }

  //Whole characters are missing at its edge, so a little more than the gap
  double radius = fireball.lock()->getGap() * 1.25 + 16.0;
  if (radius <= 16.0)
  {
    return;
  }
  glm::dvec2 middle = fireball.lock()->getPlace();
  setScissor({ middle - radius, middle + radius }, moving, core.lock()->getPixelRatio() * quality);
  drawMoving(quality);
  glDisable(GL_SCISSOR_TEST);
}

void PicturePainter::drawStill()
{
  if (still->resize(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) == true)
  {
    passes = 0;
  }
  if (isWeak == true || !still->getIsComplete())
  {
    float quality = 1.0f;
    if (isWeak == true)
    {
      quality = getQuality();
    }
    drawMoving(quality);
    passes = PASSES;
    return;
  }

  if (passes == 0)
  {
    isMonitorOld = false;
    isEngineOld = false;
  }
  still->bind();
  addStill(passes, 1.0f / (passes + 1));
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  shown = still;
  passes++;
}

void PicturePainter::addStill(int _shift, float _weight)
{
  Sheet sheet = getSheet(1.0f);
  if (_shift > 0)
  {
    sheet.jitter = glm::vec2(std::fmod(_shift * 0.7549, 1.0) - 0.5, std::fmod(_shift * 0.5698, 1.0) - 0.5);
  }
  if (_weight < 1.0f)
  {
    glEnable(GL_BLEND);
    glBlendColor(0.0f, 0.0f, 0.0f, _weight);
    glBlendFunc(GL_CONSTANT_ALPHA, GL_ONE_MINUS_CONSTANT_ALPHA);
  }
  draw(walk.lock()->getView(), walk.lock()->getHole(), sheet);
  glDisable(GL_BLEND);
}

double PicturePainter::setScissor(std::vector<glm::dvec2> _corners, std::shared_ptr<PictureBuffer> _buffer, double _pixelRatio)
{
  glm::dvec2 low = glm::dvec2(1e9);
  glm::dvec2 high = glm::dvec2(-1e9);
  for (glm::dvec2 corner : _corners)
  {
    low = glm::min(low, corner);
    high = glm::max(high, corner);
  }

  //In pixels from the bottom, with a little more around it
  glm::dvec2 window = glm::dvec2(_buffer->getWidth(), _buffer->getHeight());
  glm::dvec2 bottomLeft = glm::clamp(glm::floor(glm::dvec2(low.x * _pixelRatio, window.y - high.y * _pixelRatio) - 3.0), glm::dvec2(0.0), window);
  glm::dvec2 topRight = glm::clamp(glm::ceil(glm::dvec2(high.x * _pixelRatio, window.y - low.y * _pixelRatio) + 3.0), glm::dvec2(0.0), window);
  glm::dvec2 size = topRight - bottomLeft;
  glEnable(GL_SCISSOR_TEST);
  glScissor(bottomLeft.x, bottomLeft.y, size.x, size.y);
  return size.x * size.y / (window.x * window.y);
}

void PicturePainter::drawScreen(std::vector<glm::dvec2> _corners, int _most)
{
  still->bind();
  double area = setScissor(_corners, still, core.lock()->getPixelRatio());
  if (area > 0.0)
  {
    int count = glm::clamp((int)(1.2 / area), 1, _most);
    for (int i = 0; i < count; i++)
    {
      addStill(i, 1.0f / (i + 1));
    }
  }
  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void PicturePainter::drawMonitor()
{
  isMonitorOld = false;
  if (!still->getIsComplete())
  {
    //No still picture on this device, see drawStill
    drawMoving(1.0f);
    return;
  }

  for (int depth = -1; depth < 2; depth++)
  {
    if (walk.lock()->getIsAtMonitor(depth) == true)
    {
      drawScreen(walk.lock()->getMonitor(depth), MONITOR_PASSES);
    }
  }
}

void PicturePainter::drawEngine()
{
  isEngineOld = false;
  if (!still->getIsComplete())
  {
    drawMoving(1.0f);
    return;
  }
  drawScreen(getEngine(0), ENGINE_PASSES);
}

void PicturePainter::drawFlame()
{
  flameFrames++;
  bool isInside = walk.lock()->getIsAtFlame(0);
  if (isInside == true && getQuality() < 1.0f)
  {
    //30 times a second is enough for its light
    if (flameFrames % 2 == 0)
    {
      drawMoving(getQuality());
    }
    return;
  }
  if (shown.lock() != still)
  {
    //It was coarser until now
    passes = 0;
    return;
  }

  //All of it at once would take most of a frame, so every frame does the next quarter from top to bottom
  glm::dvec4 plate = walk.lock()->getPlate();
  std::vector<glm::dvec2> corners = { glm::dvec2(plate.x, plate.y), glm::dvec2(plate.x + plate.z, plate.y + plate.w) };
  if (!isInside)
  {
    corners = walk.lock()->getPictureOnWall();
  }
  still->bind();
  setScissor(corners, still, core.lock()->getPixelRatio());
  GLint area[4];
  glGetIntegerv(GL_SCISSOR_BOX, area);
  int part = FLAME_PARTS - 1 - flameFrames % FLAME_PARTS;
  int from = area[3] * part / FLAME_PARTS;
  int to = area[3] * (part + 1) / FLAME_PARTS;
  glScissor(area[0], area[1] + from, area[2], to - from);
  addStill(flameFrames / FLAME_PARTS % PASSES, 0.36f);
  glDisable(GL_SCISSOR_TEST);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

/**********************************************************DRAWING*************************************************************************/

void PicturePainter::uploadDesk()
{
  isDeskOld = false;
#ifdef __EMSCRIPTEN__
  glActiveTexture(GL_TEXTURE2);
  glBindTexture(GL_TEXTURE_2D, deskTexture);
  EM_ASM({
    //Straight from the page's canvas, its first row is the top
    const desk = Module['pictureDesk'];
    if ($0) return GLctx.texSubImage2D(GLctx.TEXTURE_2D, 0, 0, 0, GLctx.RGBA, GLctx.UNSIGNED_BYTE, desk);
    GLctx.texImage2D(GLctx.TEXTURE_2D, 0, GLctx.RGBA8, GLctx.RGBA, GLctx.UNSIGNED_BYTE, desk);
    const sharp = GLctx.getExtension('EXT_texture_filter_anisotropic');
    if (sharp) GLctx.texParameterf(GLctx.TEXTURE_2D, sharp.TEXTURE_MAX_ANISOTROPY_EXT, 8);
  }, hasDesk);
  if (!hasDesk)
  {
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  }
  glGenerateMipmap(GL_TEXTURE_2D);
  glActiveTexture(GL_TEXTURE0);
  hasDesk = true;
#endif
}

bool PicturePainter::loadHands(glm::vec4 _box, glm::vec4 _lens)
{
#ifdef __EMSCRIPTEN__
  for (int i = 0; i < 4; i++)
  {
    glActiveTexture(GL_TEXTURE3 + i);
    glBindTexture(GL_TEXTURE_2D, handTextures[i]);
    EM_ASM({
      //The Frame's part goes over the hands without it. Their first row is the top
      const layer = Module['pictureHands'][$0];
      GLctx.texImage2D(GLctx.TEXTURE_2D, 0, GLctx.RGBA8, GLctx.RGBA, GLctx.UNSIGNED_BYTE, layer.hands);
      GLctx.texSubImage2D(GLctx.TEXTURE_2D, 0, layer.x, layer.y, GLctx.RGBA, GLctx.UNSIGNED_BYTE, layer.frame);
    }, i);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenerateMipmap(GL_TEXTURE_2D);
  }
  glActiveTexture(GL_TEXTURE0);
  handsBox = _box;
  lens = _lens;

  //They fade in while the picture moves or the flame burns, because then there are new frames anyway. Elsewhere they are
  //just there. From the first rooms they are too small to draw everything again, but for a tall screen, see getFit
  PictureWalk::State* state = walk.lock()->getState();
  bool isAtFlame = walk.lock()->getIsAtFlame(0) || walk.lock()->getIsAtFlame(1);
  bool isInFirst = state->room < 1.0 && walk.lock()->getIsTall();
  bool isSeen = state->mode != PictureWalk::OFF && (state->mode != PictureWalk::ROOM || state->room > PictureWalk::ROOMS - 4 || isInFirst);
  hands = 1.0f;
  if (isAtFlame == true || (isSeen == true && walk.lock()->getIsMoving() == true))
  {
    hands = 0.001f;
    return false;
  }
  return isSeen;
#else
  return false;
#endif
}

void PicturePainter::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

void PicturePainter::uploadEngine()
{
#ifdef __EMSCRIPTEN__
  glActiveTexture(GL_TEXTURE7);
  glBindTexture(GL_TEXTURE_2D, engineTexture);
  EM_ASM({
    //A canvas or a picture, its first row is the top. The still and the canvas don't have to be as big as each other
    GLctx.texImage2D(GLctx.TEXTURE_2D, 0, GLctx.RGBA8, GLctx.RGBA, GLctx.UNSIGNED_BYTE, Module['pictureEngine']);
    const sharp = GLctx.getExtension('EXT_texture_filter_anisotropic');
    if (sharp) GLctx.texParameterf(GLctx.TEXTURE_2D, sharp.TEXTURE_MAX_ANISOTROPY_EXT, 8);
  });
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenerateMipmap(GL_TEXTURE_2D);
  glActiveTexture(GL_TEXTURE0);
#endif
}

void PicturePainter::showEngine()
{
  uploadEngine();
  if (hasEngine == true)
  {
    isEngineOld = getIsAtMonitor();
    return;
  }

  //The first one also lights the room. From the rooms before the last three it is too small to draw everything again
  hasEngine = true;
  PictureWalk::State* state = walk.lock()->getState();
  if (state->mode != PictureWalk::ROOM || state->room > PictureWalk::ROOMS - 4)
  {
    walk.lock()->wake(false);
  }
}

bool PicturePainter::changeEngine()
{
  if (!walk.lock()->getIsAtMonitor(0))
  {
    return false;
  }
  if (!hasEngine)
  {
    showEngine();
    return true;
  }
  //Now and not with the next frame: the canvas of a scene is only full until the browser has shown it
  uploadEngine();
  isEngineOld = !isWeak;
  return isEngineOld;
}

std::vector<glm::dvec2> PicturePainter::getEngine(int _depth)
{
  PictureWalk::View view = walk.lock()->getView();
  glm::dvec2 head = walk.lock()->getHead();
  double scale = std::exp(-PictureWalk::LS * _depth);
  std::vector<glm::dvec2> corners;
  for (glm::dvec3 corner : PictureThings::getGlass())
  {
    glm::dvec2 w = PictureThings::project(corner, head) * scale;
    corners.push_back(walk.lock()->toPage(view.pa + (w - view.wa) / view.dc.x));
  }
  return corners;
}

bool PicturePainter::changeDesk()
{
  isDeskOld = true;
  if (!hasDesk)
  {
    walk.lock()->wake(false);
    return true;
  }
  //Anywhere else it's too small to notice, and waits until the picture moves again
  return getSeesMonitor() == true && !isWeak;
}

bool PicturePainter::getSeesMonitor()
{
  return hasDesk && getIsAtMonitor();
}

bool PicturePainter::getIsAtMonitor()
{
  //On a tall screen you also see a part of the room outside
  return walk.lock()->getIsAtMonitor(0) || walk.lock()->getIsAtMonitor(1) || (walk.lock()->getIsAtMonitor(-1) && walk.lock()->getIsTall());
}

void PicturePainter::onTick()
{
  if (shader.expired() || walk.lock()->getState()->mode == PictureWalk::OFF)
  {
    return;
  }
#ifdef __EMSCRIPTEN__
  if (liveShader.expired() && compileInBackground(preparedLive, "/tmp/pictureLive.frag") == true)
  {
    loadLive();
    glDeleteProgram(preparedLive);
  }
#endif
  core.lock()->fillWindow();
  if (!walk.lock()->getIsFresh() || core.lock()->getScreenWidth() < 2 || core.lock()->getScreenHeight() < 2)
  {
    return;
  }

  if (walk.lock()->takeHasWoken() == true)
  {
    stillFrames = 0;
    passes = 0;
  }

  bool isMoving = walk.lock()->getIsMoving() || fireball.lock()->getIsActive();
  bool isDone = passes >= PASSES && !isMoving;
  bool isAtFlame = walk.lock()->getIsAtFlame(0) || walk.lock()->getIsAtFlame(1);
  if (hands > 0.0f && hands < 1.0f)
  {
    hands = std::min(hands + (float)std::min(walk.lock()->getFrameTime(), 0.05) / HANDS_SECONDS, 1.0f);
    if (!isMoving && !isAtFlame)
    {
      //It has stopped, and nothing else would draw the rest
      hands = 1.0f;
      passes = 0;
      isDone = false;
    }
  }
  if (isDeskOld == true && (!isDone || getSeesMonitor() == true))
  {
    uploadDesk();
    isMonitorOld = getSeesMonitor() && !isWeak;
  }

  if (isMoving == true)
  {
    stillFrames = 0;
    passes = 0;
    if (fireball.lock()->getIsActive() == true)
    {
      drawBall();
    }
    else
    {
      drawMoving(getQuality());
      isUnderText = false;
    }
    tune(walk.lock()->getFrameTime());
  }
  else
  {
    if (isUnderText == true)
    {
      //The text can go away any moment, and most of what is under it is old
      drawMoving(getQuality());
      isUnderText = false;
    }
    stillFrames++;
    if (stillFrames > 2 && passes < PASSES)
    {
      drawStill();
    }
    else if (isDone && isMonitorOld == true)
    {
      drawMonitor();
    }
    if (isDone && isEngineOld == true)
    {
      if (walk.lock()->getIsAtMonitor(0) == true)
      {
        drawEngine();
      }
      else
      {
        //Another picture than before, seen from further away. That happens once, so draw everything
        isEngineOld = false;
        passes = 0;
      }
    }
    if (isDone && isAtFlame == true)
    {
      drawFlame();
      tune(walk.lock()->getFrameTime());
    }
  }

  PicturePage::tell(PicturePage::FRAME, isMoving);

  //Nothing left to do. The page goes on by itself where something of its own can move, like the desktop
  if (!isMoving && !isAtFlame && passes >= PASSES && !isMonitorOld && !isEngineOld && !(isDeskOld == true && getSeesMonitor() == true))
  {
    PicturePage::tell(PicturePage::REST, getIsAtMonitor() || walk.lock()->getState()->mode == PictureWalk::PRINT);
  }
}

void PicturePainter::onDisplay()
{
  GLint framebuffer;
  glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);
  if (framebuffer == textContext.lock()->getFrameBuffer()->getFBO())
  {
    drawText();
    return;
  }

  //The window forgets its picture after every frame, so it always gets the last one again
  if (shown.expired())
  {
    glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    return;
  }
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, shown.lock()->getTexture());
  copyShader.lock()->useShader();
  copyShader.lock()->setInt("screenTexture", 1);
  drawSquare();

  //The next frame draws into it
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);

  if (!text.lock()->getIsEverywhere())
  {
    float before = scale;
    drawLive(getSheet(1.0f));
    scale = before;
  }
}

float PicturePainter::getQuality()
{
  if (test > 0.0)
  {
    return 0.5f;
  }
  return COARSE.at(level);
}

float PicturePainter::getScale()
{
  return scale;
}

void PicturePainter::tune(double _frameTime)
{
  //Slow frames can also mean a screen that only refreshes 30 times a second, so first try whether coarser is any faster
  if (_frameTime > 3.0)
  {
    return;
  }
  recent.push_back(_frameTime);
  if (recent.size() < 8)
  {
    return;
  }
  std::sort(recent.begin(), recent.end());
  double middle = recent.at(4);
  recent.clear();

  if (test > 0.0)
  {
    blame = -1;
    if (middle < test * 0.8)
    {
      blame = 1;
      level = COARSE.size() - 1;
      for (int i = COARSE.size() - 1; i >= 0; i--)
      {
        if (COARSE.at(i) * COARSE.at(i) * test < 0.0165)
        {
          level = i;
        }
      }
    }
    test = 0.0;
  }
  else if (middle > 0.0215 && blame >= 0)
  {
    good = 0;
    if (blame == 0)
    {
      test = middle;
    }
    else if (level < COARSE.size() - 1)
    {
      level++;
    }
    else if (middle > 0.1)
    {
      isWeak = true;
      walk.lock()->setIsWeak(true);
    }
  }
  else if (level > 0 && middle < 0.0175 && climbs < 2)
  {
    good++;
    if (good > 75)
    {
      level--;
      climbs++;
      good = 0;
    }
  }
}

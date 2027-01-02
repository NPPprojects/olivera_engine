#ifndef DUNE_HOLD_H
#define DUNE_HOLD_H

#include <olivera/olivera.h>
#include "DuneSolid.h"

#include <string>
#include <vector>

class DuneArcs;

class DuneCamera;

class DuneExposure;

class DuneLights;

class DuneSand;

//The Frame and the two hands: where they are, and how much of them has come out of the sand
class DuneHold : public olivera::Component
{

public:
  //A cable's bare end in the smith's own centimetres: every strand's tip, and metal that is close enough to jump to
  struct End
  {
    glm::vec3 middle = glm::vec3(0.0f);
    glm::vec3 direction = glm::vec3(0.0f, 1.0f, 0.0f);
    std::vector<glm::vec3> tips;
    std::vector<glm::vec3> targets;
  };

  void onInitialise(std::shared_ptr<DuneCamera> _camera, std::shared_ptr<DuneLights> _lights, std::shared_ptr<DuneExposure> _exposure);

  void onTick();

  void onShadowDisplay();

  void onDisplay();

  void drawLenses();

  //0 is the Frame, 1 the magus and 2 the smith
  glm::mat4 getMatrix(int _number);

  std::vector<DuneGeometry::Grain> getGrains(int _number, int _count);

  //How far the sand has gathered, and how solid it is by now
  float getGather(int _number);

  float getSolid(int _number);

  const std::vector<End> &getEnds();

  //Everything at once where it belongs, for a picture that stands still
  void settle();

  void setSand(std::shared_ptr<DuneSand> _sand);

  void setArcs(std::shared_ptr<DuneArcs> _arcs);

  //The hands come later than everything else, a page can show the Frame before it has them
  void loadHands();

  bool getHasHands();

  static std::weak_ptr<DuneHold> pageHold;

private:
  void loadEnds();

  //What the first frame needs, in steps
  void linkAgain();

  //Some lines of the Frame, as many as there is time for. True when all of it is there
  bool loadFrame();

  //What comes later, a piece of it. True if the next one may follow in the same frame
  bool loadStep();

  void createTextures();

  //Fine work that is painted on: colors, the tilt of the surface, and how dark and how golden it is. True after the last piece of it
  bool loadTexture(int _number);

  //The model of a hand, some lines at a time. True when all of it is there
  bool readHand(int _number);

  void drawModel(int _number, bool _isLens);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneExposure> exposure;
  std::weak_ptr<DuneSand> sand;
  std::weak_ptr<DuneArcs> arcs;
  std::weak_ptr<olivera::ShaderProgram> solidShader;
  std::weak_ptr<olivera::ShaderProgram> depthShader;

  std::vector<DuneGeometry> geometries;
  std::vector<std::shared_ptr<DuneSolid>> solids;
  std::vector<End> ends;
  std::vector<GLuint> textures;
  bool hasFrame;
  bool hasSkin;
  bool hasCloth;
  bool hasMetal;
  bool isReady[3];
  int loadingStep;
  int strip;
  int stripCount;
  std::shared_ptr<DuneGeometry::Reader> reader;

  float gather[3];
  float turn;
  float turnSpeed;
  int shadowFrame;
  bool isSettling;
};

//Drawn after everything that shows through them
class DuneLenses : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<DuneHold> _hold);

  void onDisplay();

private:
  std::weak_ptr<DuneHold> hold;
};

#endif

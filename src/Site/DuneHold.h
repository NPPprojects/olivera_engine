#ifndef DUNE_HOLD_H
#define DUNE_HOLD_H

#include <olivera/olivera.h>
#include "DuneSolid.h"

#include <map>
#include <string>
#include <vector>

class DuneCamera;

class DuneExposure;

class DuneLights;

class DuneSand;

//The Frame and the two hands: where they are, and how much of them has come out of the sand
class DuneHold : public olivera::Component
{

public:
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

  //A place on a hand by its name in duneHands.txt, in the world. The last one is its direction
  glm::vec3 getPoint(std::string _name);

  glm::vec3 getDirection(std::string _name);

  //Everything at once where it belongs, for a picture that stands still
  void settle();

  void setSand(std::shared_ptr<DuneSand> _sand);

  //The hands come later than everything else, a page can show the Frame before it has them
  void loadHands();

  bool getHasHands();

  static std::weak_ptr<DuneHold> pageHold;

private:
  void loadPoints();

  void loadStep();

  void createTextures();

  //Fine work that is painted on: colors, the tilt of the surface, and how dark and how golden it is
  void loadTexture(int _number);

  void drawModel(int _number, bool _isLens);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<DuneCamera> camera;
  std::weak_ptr<DuneLights> lights;
  std::weak_ptr<DuneExposure> exposure;
  std::weak_ptr<DuneSand> sand;
  std::weak_ptr<olivera::ShaderProgram> solidShader;
  std::weak_ptr<olivera::ShaderProgram> depthShader;

  std::vector<DuneGeometry> geometries;
  std::vector<std::shared_ptr<DuneSolid>> solids;
  std::map<std::string, std::pair<glm::vec3, glm::vec3>> points;
  std::vector<GLuint> textures;
  bool hasFrame;
  bool hasSkin;
  bool hasCloth;
  bool hasMetal;
  bool isReady[3];
  int loadingStep;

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

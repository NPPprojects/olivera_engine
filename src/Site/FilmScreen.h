#ifndef FILMSCREEN_H
#define FILMSCREEN_H

#include <olivera/olivera.h>

#include <glm/glm.hpp>

#include <memory>
#include <string>

//Shows the frames of a film. At rest they are engraved, and while it plays the lines give way to a photograph in the
//same two colors. The page has the video, and says when there is a new frame
class FilmScreen : public olivera::Component
{

public:
  void onInitialise(std::string _shader, std::string _square);

  void onStart();

  void onTick();

  void onDisplay();

  //The page's video or picture has something else to show
  void changeFrame();

  void setIsPhoto(bool _isPhoto);

  //For people who asked for less motion: the lines and the photograph only fade
  void setIsCalm(bool _isCalm);

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  //Draw again, although nothing changed
  void wake();

  //The page reaches it through this
  static std::weak_ptr<FilmScreen> pageScreen;

private:
  void upload();

#ifndef __EMSCRIPTEN__
  //Without a page there is no film, so show a ball
  void uploadBall();
#endif

  void rest();

  //Seconds from the engraving to the photograph
  static const float DISSOLVE;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::VertexArray> square;

  GLuint texture;
  glm::ivec2 size;
  glm::ivec2 window;

  bool isFrameNew;
  bool isPhoto;
  bool isCalm;
  float photo;
  float seed;
  int quietFrames;

  glm::vec3 paper;
  glm::vec3 ink;
};

#endif

#ifndef PICTURETHINGS_H
#define PICTURETHINGS_H

#include "PictureOrder.h"

#include <glm/glm.hpp>

#include <vector>

//What you can walk up to. In the gym that is where a film plays: where it is, and how it and the film share the picture.
//Where everything stands there is in docs/GYM.md of the website. In the control room it's the monitor on the right, which
//shows the engine. It is the mirror image of the big one on the left, see picture.frag
class PictureThings
{

public:
  enum Name
  {
    SQUAT,
    BENCH,
    MUSCLEUPS,
    ENGINE
  };

  //On the plate: its middle is 0, up is positive, and half its height is 1
  struct Area
  {
    glm::dvec2 low = glm::dvec2(0.0);
    glm::dvec2 high = glm::dvec2(0.0);
  };

  //The room it is in
  static int getRoom(int _name);

  //A point of the room in the picture on the wall, for somebody whose head is there
  static glm::dvec2 project(glm::dvec3 _point, glm::dvec2 _head);

  //The corners of the engine's monitor, from the top left and clockwise
  static std::vector<glm::dvec3> getGlass();

  //The box to click on
  static glm::dvec3 getMiddle(int _name);

  static glm::dvec3 getHalf(int _name);

  static std::vector<glm::dvec3> getCorners(int _name);

  //The part of it that has to be seen next to the film: all of it, but of the rack only what is around the bar
  static std::vector<glm::dvec3> getShownCorners(int _name, double _aspect);

  //Where your head is once you're there, from the middle of the room and from eye level
  static glm::dvec2 getHead(int _name);

  //A portrait film, large, on the side where the thing isn't
  static Area getFilm(int _name, double _aspect);

  //What is left for the thing itself
  static Area getRest(int _name, double _aspect);

  //In the gym
  static const int COUNT = 3;
  static const int ROOM = PictureOrder::GYM;

private:
  static std::vector<glm::dvec3> getCornersOf(glm::dvec3 _middle, glm::dvec3 _half);

  static bool getIsUpright(double _aspect);

  static const double FILM_SHAPE;
  static const double GAP;
};

#endif

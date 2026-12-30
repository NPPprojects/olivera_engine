#ifndef SITE_CHIPSVIEW_H
#define SITE_CHIPSVIEW_H

#include "ChipsPhysics.h"

#include <glm/glm.hpp>

//Where the table is seen from. A wide page and a phone each have their own table and their own chair
class ChipsView
{

public:
  void setShape(bool _isTall, float _aspect);

  //How far somebody walked around the table, and rose from the chair
  void setTurn(glm::vec2 _turn);

  bool getIsTall();

  glm::vec2 getTable();

  glm::vec2 getHalfSize();

  glm::vec3 getEye();

  glm::mat4 getView();

  glm::mat4 getProjection();

  //x and y on the picture and how big a chip is there. The middle is 0, and a chip there has the size 1
  glm::vec3 project(glm::vec3 _point);

  //The direction in which somebody looks through that place of the picture, from -1 to 1
  glm::vec3 getRay(glm::vec2 _place);

  //How wide the biggest piece of the edge is that nothing hides, and its middle as seen by the chip itself
  float findMark(ChipsPhysics &_physics, int _chip, glm::vec3 &_mark);

private:
  bool isTall = false;
  glm::vec2 halfSize = glm::vec2(8.4f, 5.35f);
  glm::vec2 turn = glm::vec2(0.0f);
};

#endif

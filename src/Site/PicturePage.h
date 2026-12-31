#ifndef PICTUREPAGE_H
#define PICTUREPAGE_H

#include "PictureWalk.h"

#include <memory>

class PictureFireball;
class PicturePainter;
class PictureText;

//The picture's side of the page. The functions that print.js calls are at the end of PicturePage.cpp
class PicturePage
{

public:
  enum News
  {
    FRAME,
    PRINT,
    ROOM,
    IRIS,
    ZOOM,
    REST,
    HIT,
    THROUGH,
    BACK,
    GONE
  };

  static void tell(int _news, int _value);

  static void writeView(PictureWalk::View _view, glm::dvec3 _hole);

  static void writePlace(PictureWalk::Place _place);

  static void writeRectangle(glm::dvec4 _rectangle, int _index);

  static std::weak_ptr<PictureWalk> walk;
  static std::weak_ptr<PicturePainter> painter;
  static std::weak_ptr<PictureText> text;
  static std::weak_ptr<PictureFireball> fireball;

  //Room for a list of numbers, or a mask of cells, that goes to the page or comes from it
  static double numbers[4096];
};

#endif

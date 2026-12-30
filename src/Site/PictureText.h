#ifndef PICTURETEXT_H
#define PICTURETEXT_H

#include "PictureWalk.h"

#include <memory>

//Where the picture turns into text. The page has the line to drag, and the effect is the engine's own text screen
class PictureText : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<PictureWalk> _walk, std::shared_ptr<olivera::TextScreen> _textScreen);

  void onTick();

  //From 0, all of the picture is text, to 1, nothing is
  void setStart(float _start);

  bool getIsOn();

private:
  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<PictureWalk> walk;
  std::weak_ptr<olivera::TextScreen> textScreen;

  float start;
};

#endif

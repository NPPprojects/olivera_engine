#ifndef PICTUREBUFFER_H
#define PICTUREBUFFER_H

#include <olivera/olivera.h>

//A framebuffer with a texture that keeps its alpha, which the engine's own has not: you can look through the hole in
//the paper. It can also be more precise than the screen, to add up many pictures
class PictureBuffer
{

public:
  PictureBuffer(bool _isPrecise);

  //Returns true if it had another size, so nothing is in it any more
  bool resize(int _width, int _height);

  //The same, but a smaller picture only takes the lower left corner of the texture, so the size can change while everything
  //moves. The second size is the biggest that is expected. It makes a new texture when that changes, or is too small
  void fit(int _width, int _height, int _mostWidth, int _mostHeight);

  //Which part of the texture the picture takes up
  glm::vec2 getFill();

  void bind();

  GLuint getTexture();

  int getWidth();

  int getHeight();

  bool getIsComplete();

private:
  GLuint FBO;
  GLuint texture;
  int width;
  int height;
  int textureWidth;
  int textureHeight;
  bool isPrecise;
  bool isComplete;
};

#endif

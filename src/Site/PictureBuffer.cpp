#include "PictureBuffer.h"

#include <algorithm>

PictureBuffer::PictureBuffer(bool _isPrecise)
{
  isPrecise = _isPrecise;
  isComplete = false;
  FBO = 0;
  texture = 0;
  width = 0;
  height = 0;
  textureWidth = 0;
  textureHeight = 0;
}

void PictureBuffer::fit(int _width, int _height, int _mostWidth, int _mostHeight)
{
  _mostWidth = std::max(_mostWidth, _width);
  _mostHeight = std::max(_mostHeight, _height);
  if (_mostWidth != textureWidth || _mostHeight != textureHeight)
  {
    resize(_mostWidth, _mostHeight);
  }
  width = _width;
  height = _height;
}

glm::vec2 PictureBuffer::getFill()
{
  return glm::vec2(width, height) / glm::vec2(textureWidth, textureHeight);
}

bool PictureBuffer::resize(int _width, int _height)
{
  if (_width == width && _height == height && _width == textureWidth && _height == textureHeight)
  {
    return false;
  }

  width = _width;
  height = _height;
  textureWidth = _width;
  textureHeight = _height;
  if (FBO != 0)
  {
    glDeleteFramebuffers(1, &FBO);
    glDeleteTextures(1, &texture);
  }

  glActiveTexture(GL_TEXTURE1);
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  if (isPrecise == true)
  {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, width, height, 0, GL_RGBA, GL_HALF_FLOAT, NULL);
  }
  else
  {
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
  }
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);

  glGenFramebuffers(1, &FBO);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
  isComplete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
#ifndef __EMSCRIPTEN__
  //A browser does that itself
  glClearColor(0.0f, 0.0f, 0.0f, 0.0f);
  glClear(GL_COLOR_BUFFER_BIT);
#endif
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  return true;
}

void PictureBuffer::bind()
{
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glViewport(0, 0, width, height);
}

GLuint PictureBuffer::getTexture()
{
  return texture;
}

int PictureBuffer::getWidth()
{
  return width;
}

int PictureBuffer::getHeight()
{
  return height;
}

bool PictureBuffer::getIsComplete()
{
  return isComplete;
}

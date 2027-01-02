#include "DuneExposure.h"
#include "DuneCamera.h"

#include <algorithm>
#include <cmath>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<DuneExposure> DuneExposure::pageExposure;

void DuneExposure::onInitialise()
{
  core = getCore();
  pageExposure = getEntity()->getComponent<DuneExposure>();
  glowShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneGlowShader");
  developShader = core.lock()->getResources()->load<olivera::ShaderProgram>("duneDevelopShader");
  square = core.lock()->getResources()->load<olivera::VertexArray>("square");
  sampleFBO = 0;
  sampleBuffer = 0;
  depthBuffer = 0;
  level = 0;
  tries = 0;
  frames = -12;
  pauses = 0;
  isFixed = false;
  isHopeless = false;
  quiet = 0;
  total = 0.0f;
  average = 0.0f;

  //Edges are smooth already where the pixels are small
  samples = 4;
  if (core.lock()->getPixelRatio() >= 1.5f)
  {
    samples = 0;
  }

  //Light brighter than white needs numbers that the smallest chips don't have
  format = GL_RGBA16F;
  createBuffer(picture, 16, 16);
}

void DuneExposure::findFormat()
{
  glBindFramebuffer(GL_FRAMEBUFFER, picture.FBO);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
  {
    format = GL_RGBA8;
    samples = 0;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneExposure::onTick()
{
  measure();
  resize();
}

void DuneExposure::measure()
{
  if (isFixed == true)
  {
    return;
  }

  //One long frame is a pause of the page or a window somewhere else, and says nothing about the chip. Several do
  float deltaTime = core.lock()->getEnvironment()->getDeltaTime();
  if (deltaTime > 0.25f)
  {
    pauses++;
    frames = -5;
    total = 0.0f;
    if (pauses < 3)
    {
      return;
    }
    pauses = 0;
    if (level < 4)
    {
      level = 4;
    }
    else
    {
      isHopeless = true;
    }
    return;
  }
  frames++;
  if (frames <= 0)
  {
    return;
  }
  total += deltaTime;
  if (total < 0.9f)
  {
    return;
  }
  average = total / frames;
  frames = -4;
  total = 0.0f;
  pauses = 0;
  if (average > 0.0205f && level < 4)
  {
    level++;
    if (average > 0.034f)
    {
      level = std::min(level + 1, 4);
    }
    if (average > 0.07f)
    {
      level = 4;
    }
    tries++;
  }
  else if (average > 0.14f && level == 4)
  {
    isHopeless = true;
  }
  else if (average < 0.0175f && level > 0 && tries < 3)
  {
    //The page doesn't show more than 60 frames a second, so this only says that it was in time. After a while of that,
    //whatever else kept the chip busy may be over
    quiet++;
    if (quiet >= 6)
    {
      level--;
      quiet = 0;
    }
    return;
  }
  quiet = 0;
}

bool DuneExposure::getIsHopeless()
{
  return isHopeless;
}

void DuneExposure::createBuffer(Buffer &_buffer, int _width, int _height)
{
  if (_buffer.FBO)
  {
    glDeleteFramebuffers(1, &_buffer.FBO);
    glDeleteTextures(1, &_buffer.texture);
  }
  _buffer.width = _width;
  _buffer.height = _height;
  GLenum type = GL_HALF_FLOAT;
  if (format == GL_RGBA8)
  {
    type = GL_UNSIGNED_BYTE;
  }
  glGenTextures(1, &_buffer.texture);
  glBindTexture(GL_TEXTURE_2D, _buffer.texture);
  glTexImage2D(GL_TEXTURE_2D, 0, format, _width, _height, 0, GL_RGBA, type, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &_buffer.FBO);
  glBindFramebuffer(GL_FRAMEBUFFER, _buffer.FBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, _buffer.texture, 0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneExposure::resize()
{
  const float SCALES[5] = { 1.0f, 0.8f, 0.65f, 0.52f, 0.42f };
  float scale = SCALES[level];
  if (core.lock()->getPixelRatio() > 1.8f)
  {
    //Nobody sees the difference under the grain, and it saves a quarter of the work
    //A very big window gets no more pixels than a big one, and less of them at every level
    const float MOST = 0.87f;
    float pixels = (float)core.lock()->getScreenWidth() * core.lock()->getScreenHeight();
    scale = std::min(scale, MOST) * std::min(1.0f, std::sqrt(4400000.0f / std::max(pixels, 1.0f)) / MOST);
  }
  int width = std::max((int)std::round(core.lock()->getScreenWidth() * scale), 2);
  int height = std::max((int)std::round(core.lock()->getScreenHeight() * scale), 2);
  if (width == picture.width && height == picture.height)
  {
    return;
  }
  createBuffer(picture, width, height);
  for (int i = 0; i < GLOWS; i++)
  {
    createBuffer(glows[i], std::max(width >> (i + 1), 1), std::max(height >> (i + 1), 1));
  }

  if (depthBuffer)
  {
    glDeleteRenderbuffers(1, &depthBuffer);
  }
  glGenRenderbuffers(1, &depthBuffer);
  glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
  int count = samples;
  if (level > 1)
  {
    count = 0;
  }
  if (count > 0)
  {
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, count, GL_DEPTH_COMPONENT24, width, height);
    if (sampleFBO)
    {
      glDeleteFramebuffers(1, &sampleFBO);
      glDeleteRenderbuffers(1, &sampleBuffer);
    }
    glGenRenderbuffers(1, &sampleBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, sampleBuffer);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, count, format, width, height);
    glGenFramebuffers(1, &sampleFBO);
    glBindFramebuffer(GL_FRAMEBUFFER, sampleFBO);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, sampleBuffer);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
    {
      glDeleteFramebuffers(1, &sampleFBO);
      sampleFBO = 0;
      samples = 0;
      count = 0;
    }
  }
  if (count == 0)
  {
    if (sampleFBO)
    {
      glDeleteFramebuffers(1, &sampleFBO);
      glDeleteRenderbuffers(1, &sampleBuffer);
      sampleFBO = 0;
    }
    glBindRenderbuffer(GL_RENDERBUFFER, depthBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
    glBindFramebuffer(GL_FRAMEBUFFER, picture.FBO);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthBuffer);
  }
  glBindRenderbuffer(GL_RENDERBUFFER, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneExposure::onDisplay()
{
  GLuint target = picture.FBO;
  if (sampleFBO)
  {
    target = sampleFBO;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, target);
  glViewport(0, 0, picture.width, picture.height);
  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void DuneExposure::drawSquare()
{
  glBindVertexArray(square.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, square.lock()->getVerticiesCount());
  glBindVertexArray(0);
}

void DuneExposure::develop(float _time)
{
  if (sampleFBO)
  {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, sampleFBO);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, picture.FBO);
    glBlitFramebuffer(0, 0, picture.width, picture.height, 0, 0, picture.width, picture.height, GL_COLOR_BUFFER_BIT, GL_NEAREST);
  }
  glDisable(GL_DEPTH_TEST);
  glDisable(GL_BLEND);
  glActiveTexture(GL_TEXTURE0);

  //Smaller and smaller, and then back up on top of each other: that spreads bright light far and softly
  glowShader.lock()->useShader();
  glowShader.lock()->setInt("source", 0);
  Buffer* before = &picture;
  for (int i = 0; i < GLOWS; i++)
  {
    glBindFramebuffer(GL_FRAMEBUFFER, glows[i].FBO);
    glViewport(0, 0, glows[i].width, glows[i].height);
    glBindTexture(GL_TEXTURE_2D, before->texture);
    glowShader.lock()->setInt("stage", std::min(i, 1));
    glowShader.lock()->setVec2("pixel", glm::vec2(1.0f / before->width, 1.0f / before->height));
    drawSquare();
    before = &glows[i];
  }
  glEnable(GL_BLEND);
  glBlendFunc(GL_ONE, GL_ONE);
  glowShader.lock()->setInt("stage", 2);
  for (int i = GLOWS - 1; i > 0; i--)
  {
    glBindFramebuffer(GL_FRAMEBUFFER, glows[i - 1].FBO);
    glViewport(0, 0, glows[i - 1].width, glows[i - 1].height);
    glBindTexture(GL_TEXTURE_2D, glows[i].texture);
    glowShader.lock()->setVec2("pixel", glm::vec2(1.0f / glows[i].width, 1.0f / glows[i].height));
    drawSquare();
  }
  glDisable(GL_BLEND);

  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  glViewport(0, 0, core.lock()->getScreenWidth(), core.lock()->getScreenHeight());
  developShader.lock()->useShader();
  developShader.lock()->setInt("picture", 0);
  developShader.lock()->setInt("glow", 1);
  developShader.lock()->setFloat("time", _time);
  developShader.lock()->setFloat("sharpness", 1.0f - (float)picture.width / std::max(core.lock()->getScreenWidth(), 1));
  glBindTexture(GL_TEXTURE_2D, picture.texture);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, glows[0].texture);
  drawSquare();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  glEnable(GL_DEPTH_TEST);
}

int DuneExposure::getHeight()
{
  return picture.height;
}

int DuneExposure::getDetail()
{
  return std::max(2 - level, 0);
}

int DuneExposure::getShadowPause()
{
  return std::min(level + 1, 3);
}

float DuneExposure::getFrameTime()
{
  return average;
}

int DuneExposure::getLevel()
{
  return level;
}

void DuneExposure::setLevel(int _level)
{
  level = glm::clamp(_level, 0, 4);
  isFixed = true;
}

void DuneDevelop::onInitialise(std::shared_ptr<DuneExposure> _exposure, std::shared_ptr<DuneCamera> _camera)
{
  exposure = _exposure;
  camera = _camera;
}

void DuneDevelop::onDisplay()
{
  exposure.lock()->develop(camera.lock()->getTime());
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE int duneGetLevel()
{
  if (DuneExposure::pageExposure.expired())
  {
    return -1;
  }
  return DuneExposure::pageExposure.lock()->getLevel();
}

//The page shows a picture that stands still then
extern "C" EMSCRIPTEN_KEEPALIVE int duneIsHopeless()
{
  return !DuneExposure::pageExposure.expired() && DuneExposure::pageExposure.lock()->getIsHopeless();
}

extern "C" EMSCRIPTEN_KEEPALIVE void duneSetLevel(int _level)
{
  if (!DuneExposure::pageExposure.expired())
  {
    DuneExposure::pageExposure.lock()->setLevel(_level);
  }
}
#endif

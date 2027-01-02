#include "CurrentCamera.h"
#include "Core.h"
#include "PostProcessing.h"
#include <GL/glew.h>
#include <cmath>
#include <iostream>

namespace olivera
{

  glm::mat4 CurrentCamera::getProjection()
  {
    return projection;
  }

  glm::mat4 CurrentCamera::getView()
  {
    return view;
  }

  glm::vec4 CurrentCamera::getViewport()
  {
    return viewport;
  }

  std::shared_ptr<PostProcessing> CurrentCamera::getFrameBuffer()
  {
    return framebuffer;
  }

  void CurrentCamera::setView(glm::mat4 _view)
  {
    view = _view;
  }

  void CurrentCamera::setProjection(glm::mat4 _projection)
  {
    projection = _projection;
  }

  void CurrentCamera::setViewport(glm::vec4 _viewport)
  {
    viewport = _viewport;
  }

  void CurrentCamera::setPart(glm::vec4 _part)
  {
    part = _part;
  }

  bool CurrentCamera::getIsSeen()
  {
    return part.z > 0.0f && part.w > 0.0f;
  }

  void CurrentCamera::usePart()
  {
    if (part == glm::vec4(0.0f, 0.0f, 1.0f, 1.0f))
    {
      return;
    }
    GLint area[4];
    glGetIntegerv(GL_VIEWPORT, area);
    int left = std::floor(area[0] + part.x * area[2]);
    int bottom = std::floor(area[1] + part.y * area[3]);
    int right = std::ceil(area[0] + (part.x + part.z) * area[2]);
    int top = std::ceil(area[1] + (part.y + part.w) * area[3]);
    glEnable(GL_SCISSOR_TEST);
    glScissor(left, bottom, right - left, top - bottom);
  }

  void CurrentCamera::endPart()
  {
    glDisable(GL_SCISSOR_TEST);
  }

  void CurrentCamera::activeFrameBuffer()
  {

    if (framebuffer != nullptr)
    {
      glBindFramebuffer(GL_FRAMEBUFFER, framebuffer->getFBO());
      glEnable(GL_DEPTH_TEST); // enable depth testing (is di sabled for rendering screen-space quad)
      glEnable(GL_CULL_FACE);
      glClearColor(0.0f, 0.0f, 0.3f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    

  }
  void CurrentCamera::useFrameBuffer()
  {
    if (framebuffer != nullptr)
    {
      framebuffer->use();
    }
  }
  void CurrentCamera::clear()
  {
    if (framebuffer != nullptr)
    {
      //now bind back to default framebuffer and draw a quad plane with the attached framebuffer color texture
      glBindFramebuffer(GL_FRAMEBUFFER, 0);
     // glDisable(GL_DEPTH_TEST); // disable depth test so screen-space quad isn't discarded due to depth test.
      // clear all relevant buffers, black is what shows around the cameras if they don't fill the window
      glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }
  }

  void CurrentCamera::setFrameBuffer(std::shared_ptr<Core> _core, const char* _shader, const char* _mesh)
  {
    framebuffer = std::make_shared<PostProcessing>(_core, _shader, _mesh,  viewport.z, viewport.w);
   
  }


}
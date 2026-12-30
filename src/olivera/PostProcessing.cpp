#include "ShaderProgram.h"
#include "VertexArray.h"
#include "PostProcessing.h"
#include "ResourceManager.h"
#include "CurrentCamera.h"
#include "Core.h"
#include "Texture.h"

namespace olivera 
{

  PostProcessing::PostProcessing(std::shared_ptr<Core> _core, const char * _shader, const char* _mesh, int _width, int _height)
  {
    core = _core;

    shader = core.lock()->getResources()->load<ShaderProgram>(_shader);
    rectangleMesh = core.lock()->getResources()->load<VertexArray>(_mesh);

    width = _width;
    height = _height;


    FrameBufferConfiguration();
  }

  void PostProcessing::FrameBufferConfiguration()
  {
    //glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    glGenFramebuffers(1, &FBO);
    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    // create a color attachment texture

    glGenTextures(1, &textureColorBuffer);
    glBindTexture(GL_TEXTURE_2D, textureColorBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, textureColorBuffer, 0);
    // create a renderbuffer object for depth and stencil attachment 

    glGenRenderbuffers(1, &renderBuffer);
    glBindRenderbuffer(GL_RENDERBUFFER, renderBuffer);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, width, height); // use a single renderbuffer object for both a depth AND stencil buffer.
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, renderBuffer); // now actually attach it
    //Error Handling
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }

  void PostProcessing::use()
  {

    shader.lock()->useShader();

    glBindVertexArray(rectangleMesh.lock()->getVAO());
    for (int i = 0; i < textures.size(); i++)
    {
      glActiveTexture(GL_TEXTURE0 + 1 + i);
      glBindTexture(GL_TEXTURE_2D, textures.at(i).lock()->getId());
    }
    // the last entity can leave another texture unit active
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, textureColorBuffer);
    if (isOnTop == true)
    {
      glEnable(GL_BLEND);
      glBlendFuncSeparate(GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_ZERO, GL_ONE);
    }
    glDrawArrays(GL_TRIANGLES, 0, rectangleMesh.lock()->getVerticiesCount());
    if (isOnTop == true)
    {
      glDisable(GL_BLEND);
    }

    glBindVertexArray(0);
    glUseProgram(0);
  }

  void PostProcessing::setIsOnTop(bool _isOnTop)
  {
    isOnTop = _isOnTop;
  }

  void PostProcessing::depthMapConfiguration()
  {
    const unsigned int SHADOW_WIDTH = 1024, SHADOW_HEIGHT = 1024;

    glGenFramebuffers(1, &FBO);
    // create depth texture
 
    glGenTextures(1, &textureColorBuffer);
    glBindTexture(GL_TEXTURE_2D, textureColorBuffer);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT, SHADOW_WIDTH, SHADOW_HEIGHT, 0, GL_DEPTH_COMPONENT, GL_FLOAT, NULL);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    // attach depth texture as FBO's depth buffer
    glBindFramebuffer(GL_FRAMEBUFFER, FBO);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, textureColorBuffer, 0);
    GLenum drawBuffer = GL_NONE;
    glDrawBuffers(1, &drawBuffer);
    glReadBuffer(GL_NONE);
;

    //Error Handling
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
      std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << std::endl;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }

  void PostProcessing::resize(int _width, int _height)
  {
    hasOwnSize = true;
    if (_width == width && _height == height)
    {
      return;
    }

    width = _width;
    height = _height;
    glDeleteFramebuffers(1, &FBO);
    glDeleteTextures(1, &textureColorBuffer);
    glDeleteRenderbuffers(1, &renderBuffer);
    FrameBufferConfiguration();
  }

  void PostProcessing::useViewport(int _windowWidth, int _windowHeight)
  {
    if (hasOwnSize == true)
    {
      glViewport(0, 0, width, height);
    }
    else
    {
      glViewport(0, 0, _windowWidth, _windowHeight);
    }
  }

  void PostProcessing::addTexture(std::shared_ptr<Texture> _texture)
  {
    textures.push_back(_texture);
  }

  int PostProcessing::getFBO()
  {
    return FBO;
  }
  


}
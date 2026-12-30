#include "ModelShadowMap.h"

#include <cmath>

ModelShadowMap::ModelShadowMap(int _resolution)
{
  resolution = _resolution;
  lightView = glm::mat4(1.0f);

  glGenTextures(1, &depthTexture);
  glBindTexture(GL_TEXTURE_2D, depthTexture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, resolution, resolution, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glBindTexture(GL_TEXTURE_2D, 0);

  glGenFramebuffers(1, &FBO);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture, 0);
  GLenum drawBuffer = GL_NONE;
  glDrawBuffers(1, &drawBuffer);
  glReadBuffer(GL_NONE);
  if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
  {
    std::cout << "ERROR::FRAMEBUFFER:: Framebuffer is not complete!" << std::endl;
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ModelShadowMap::start(glm::vec3 _toLight, float _reach)
{
  //A view without perspective, of a ball around the model
  glm::vec3 above = glm::vec3(0.0f, 0.0f, 1.0f);
  if (std::abs(_toLight.z) > 0.95f)
  {
    above = glm::vec3(0.0f, 1.0f, 0.0f);
  }
  lightView = glm::ortho(-_reach, _reach, -_reach, _reach, -_reach, _reach) * glm::lookAt(glm::vec3(0.0f), -_toLight, above);

  glBindFramebuffer(GL_FRAMEBUFFER, FBO);
  glViewport(0, 0, resolution, resolution);
  glClear(GL_DEPTH_BUFFER_BIT);
  glEnable(GL_POLYGON_OFFSET_FILL);
  glPolygonOffset(1.5f, 3.0f);
}

void ModelShadowMap::finish()
{
  glDisable(GL_POLYGON_OFFSET_FILL);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void ModelShadowMap::bind(int _unit, unsigned int _sampler)
{
  glActiveTexture(GL_TEXTURE0 + _unit);
  glBindTexture(GL_TEXTURE_2D, depthTexture);
  glBindSampler(_unit, _sampler);
}

glm::mat4 ModelShadowMap::getLightView()
{
  return lightView;
}

unsigned int ModelShadowMap::createSampler(bool _isCompared)
{
  unsigned int sampler;
  glGenSamplers(1, &sampler);
  glSamplerParameteri(sampler, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glSamplerParameteri(sampler, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  if (_isCompared == true)
  {
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glSamplerParameteri(sampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(sampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
  }
  else
  {
    glSamplerParameteri(sampler, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glSamplerParameteri(sampler, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  }
  return sampler;
}

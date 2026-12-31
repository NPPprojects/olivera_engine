#include "DuneLights.h"

#include <glm/gtc/matrix_transform.hpp>

#include <string>

const glm::vec3 DuneLights::MOON = glm::normalize(glm::vec3(-0.62f, 0.34f, -0.5f));

void DuneLights::onInitialise()
{
  flamePosition = glm::vec3(0.0f);
  flameLight = 0.0f;
  middle = glm::vec3(0.0f, 2.0f, 0.0f);
  moonView = glm::mat4(1.0f);
  for (int i = 0; i < 3; i++)
  {
    magusPosition[i] = glm::vec3(0.0f);
    magusLight[i] = 0.0f;
  }
  for (int i = 0; i < 2; i++)
  {
    sparkPosition[i] = glm::vec3(0.0f);
    sparkLight[i] = 0.0f;
    createMap(i);
  }
}

void DuneLights::createMap(int _number)
{
  glGenTextures(1, &depthTexture[_number]);
  glBindTexture(GL_TEXTURE_2D, depthTexture[_number]);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, RESOLUTION, RESOLUTION, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
  glGenFramebuffers(1, &FBO[_number]);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO[_number]);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTexture[_number], 0);
  GLenum drawBuffer = GL_NONE;
  glDrawBuffers(1, &drawBuffer);
  glReadBuffer(GL_NONE);
  glClear(GL_DEPTH_BUFFER_BIT);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneLights::setFlame(glm::vec3 _position, float _light)
{
  flamePosition = _position;
  flameLight = _light;
}

void DuneLights::setMagus(int _finger, glm::vec3 _position, float _light)
{
  magusPosition[_finger] = _position;
  magusLight[_finger] = _light;
}

void DuneLights::setSpark(int _number, glm::vec3 _position, float _light)
{
  sparkPosition[_number] = _position;
  sparkLight[_number] = _light;
}

void DuneLights::setMiddle(glm::vec3 _middle)
{
  middle = _middle;
}

void DuneLights::startFlameShadow(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  //The flame looks up into half of everything at once, bent onto a circle
  _shader->useShader();
  _shader->setBool("isRound", true);
  _shader->setVec3("flamePos", flamePosition);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO[0]);
  glViewport(0, 0, RESOLUTION, RESOLUTION);
  glClear(GL_DEPTH_BUFFER_BIT);
}

void DuneLights::startMoonShadow(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  moonView = glm::ortho(-6.0f, 6.0f, -4.0f, 4.0f, -14.0f, 14.0f) * glm::lookAt(middle, middle - MOON, glm::vec3(0.0f, 1.0f, 0.0f));
  _shader->useShader();
  _shader->setBool("isRound", false);
  _shader->setMat4("lightView", moonView);
  glBindFramebuffer(GL_FRAMEBUFFER, FBO[1]);
  glViewport(0, 0, RESOLUTION, RESOLUTION);
  glClear(GL_DEPTH_BUFFER_BIT);
}

void DuneLights::finishShadow()
{
  glUseProgram(0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneLights::clearShadows()
{
  for (int i = 0; i < 2; i++)
  {
    glBindFramebuffer(GL_FRAMEBUFFER, FBO[i]);
    glClear(GL_DEPTH_BUFFER_BIT);
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void DuneLights::use(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  _shader->setVec3("moon", MOON);
  _shader->setVec3("flamePos", flamePosition);
  _shader->setFloat("flameLight", flameLight);
  for (int i = 0; i < 3; i++)
  {
    _shader->setVec4("magus[" + std::to_string(i) + "]", glm::vec4(magusPosition[i], magusLight[i]));
  }
  for (int i = 0; i < 2; i++)
  {
    _shader->setVec4("spark[" + std::to_string(i) + "]", glm::vec4(sparkPosition[i], sparkLight[i]));
  }
  _shader->setMat4("moonView", moonView);
  _shader->setInt("flameShadow", 2);
  _shader->setInt("moonShadow", 3);
  for (int i = 0; i < 2; i++)
  {
    glActiveTexture(GL_TEXTURE2 + i);
    glBindTexture(GL_TEXTURE_2D, depthTexture[i]);
  }
  glActiveTexture(GL_TEXTURE0);
}

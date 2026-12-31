#ifndef DUNE_LIGHTS_H
#define DUNE_LIGHTS_H

#include <olivera/olivera.h>

//Everything that shines in this night, and the shadows of the flame and the moon
class DuneLights : public olivera::Component
{

public:
  void onInitialise();

  void setFlame(glm::vec3 _position, float _light);

  void setMagus(int _finger, glm::vec3 _position, float _light);

  void setSpark(int _number, glm::vec3 _position, float _light);

  void setMiddle(glm::vec3 _middle);

  //Gives a shader all lights, and the shadows on the texture units 2 and 3
  void use(std::shared_ptr<olivera::ShaderProgram> _shader);

  //Everything drawn between these two casts a shadow
  void startFlameShadow(std::shared_ptr<olivera::ShaderProgram> _shader);

  void startMoonShadow(std::shared_ptr<olivera::ShaderProgram> _shader);

  void finishShadow();

  void clearShadows();

  static const glm::vec3 MOON;

private:
  void createMap(int _number);

  const int RESOLUTION = 2048;

  GLuint FBO[2];
  GLuint depthTexture[2];
  glm::mat4 moonView;
  glm::vec3 middle;
  glm::vec3 flamePosition;
  float flameLight;
  glm::vec3 magusPosition[3];
  float magusLight[3];
  glm::vec3 sparkPosition[2];
  float sparkLight[2];
};

#endif

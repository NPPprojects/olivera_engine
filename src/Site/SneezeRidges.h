#include <olivera/olivera.h>

#include <GL/glew.h>

#include <string>

class SneezeCamera;

class SneezeSound;

//The sound as a landscape: a ridge for every pitch, one behind the other
class SneezeRidges : public olivera::Component
{

public:
  void onInitialise(std::string _shader, std::shared_ptr<SneezeSound> _sound, std::shared_ptr<SneezeCamera> _camera);

  void onDisplay();

private:
  void measure();

  std::weak_ptr<SneezeSound> sound;
  std::weak_ptr<SneezeCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;

  GLuint VAO;
  GLuint loudness;
  int version;
  int lineCount;
  int smoothing;
};

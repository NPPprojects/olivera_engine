#include <olivera/olivera.h>

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>

class SneezeCamera;

class SneezeSound;

//What stands on the landscape and in front of it: where the sound is now, who marked what, and the frames around the sneezes
class SneezeMarks : public olivera::Component
{

public:
  void onInitialise(std::string _shader, std::shared_ptr<SneezeSound> _sound, std::shared_ptr<SneezeCamera> _camera);

  void onDisplay();

private:
  void addShape(std::vector<glm::vec2> _corners, float _tone);

  void addLine(glm::vec2 _from, glm::vec2 _to, float _width, float _tone);

  void addFrame(int _row, float _start, float _end, float _width, float _tone);

  void addDot(glm::vec2 _center, int _lane, bool _isRight);

  void addRow(int _row);

  std::weak_ptr<SneezeSound> sound;
  std::weak_ptr<SneezeCamera> camera;
  std::weak_ptr<olivera::ShaderProgram> shader;

  std::vector<float> vertices;
  GLuint VAO;
  GLuint VBO;
};

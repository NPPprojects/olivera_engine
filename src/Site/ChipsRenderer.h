#include <olivera/olivera.h>

#include "ChipsView.h"

class ChipsCamera;
class ChipsTable;

class ChipsRenderer : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<ChipsCamera> _camera, std::shared_ptr<ChipsTable> _table);

  void onShadowDisplay();

  void onDisplay();

  void setColors(glm::vec3 _paper, glm::vec3 _ink);

  //The numbers 0 to 9 next to each other, one byte for each pixel
  void setDigits(const unsigned char* _pixels, int _width, int _height);

private:
  //What the last shader has to draw
  enum Sign
  {
    PAPER,
    INK,
    DIGIT,
    TICK,
    LABEL
  };

  void createChip();

  void createTable();

  void createSigns();

  void uploadChips();

  void useScene(std::shared_ptr<olivera::ShaderProgram> _shader);

  void drawTable();

  void drawChips();

  void drawSigns();

  void addSigns();

  void addQuad(glm::vec2 _center, glm::vec2 _halfSize, glm::vec2 _from, glm::vec2 _to, Sign _sign);

  void addNumber(int _number, glm::vec2 _center, float _size);

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<ChipsCamera> camera;
  std::weak_ptr<ChipsTable> table;
  std::weak_ptr<olivera::ShaderProgram> shader;
  std::weak_ptr<olivera::ShaderProgram> outlineShader;
  std::weak_ptr<olivera::ShaderProgram> depthShader;
  std::weak_ptr<olivera::ShaderProgram> tableShader;
  std::weak_ptr<olivera::ShaderProgram> signShader;

  GLuint chipVAO;
  GLuint placeVBO;
  int chipVertices;
  int shownChips;

  GLuint tableVAO;
  GLuint tableVBO;
  int tableVertices;
  bool isTallTable;

  GLuint signVAO;
  GLuint signVBO;
  std::vector<float> signs;

  GLuint digits;
  float digitShape;

  glm::vec3 lamp;
  glm::vec3 paper;
  glm::vec3 ink;
};

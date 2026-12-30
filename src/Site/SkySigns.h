#include <olivera/olivera.h>

class SkyView;

class SkySigns : public olivera::Component
{

public:
  void onInitialise(std::shared_ptr<SkyView> _view, std::string _shader);

  void onDisplay();

  //A picture with every word in it, from the page: red is the letters, green is a rim around them
  void setPicture(const unsigned char* _data, int _width, int _height);

  //Where a word is in that picture. Its bottom left corner is where the line of text starts
  void setWord(int _word, glm::vec4 _area, float _width, float _below);

  static std::weak_ptr<SkySigns> pageSigns;

private:
  //The order in which the page sends the words
  enum Word
  {
    HEADING = 0,
    DISTANCE = 11,
    POINT = 22,
    NUMBER = 30,
    GROUND = 42,
    TRUENORTH = 50,
    MAGNETICNORTH = 51,
    FOUND = 52,
    DRAG = 53,
    COUNT = 54
  };

  enum Shape
  {
    SOLID,
    STROKE,
    RING,
    LETTERS,
    RIM
  };

  struct WordArea
  {
    glm::vec4 area = glm::vec4(0.0f);
    float width = 0.0f;
    float below = 0.0f;
  };

  void addQuad(glm::vec2 _minimum, glm::vec2 _maximum, glm::vec4 _inside, int _shape, float _first, float _second, bool _isPaper);

  void addBox(glm::vec2 _minimum, glm::vec2 _maximum, bool _isPaper);

  void addStroke(glm::vec2 _from, glm::vec2 _to, float _width, bool _isPaper);

  void addRing(glm::vec2 _center, float _radius, float _width, bool _isPaper);

  void addTriangle(glm::vec2 _first, glm::vec2 _second, glm::vec2 _third, bool _isPaper);

  void addVertex(glm::vec2 _position, glm::vec2 _inside, int _shape, float _first, float _second, bool _isPaper);

  //The middle of the word, or its left end
  void addWord(int _word, glm::vec2 _position, bool _isPaper);

  void addWordFrom(int _word, glm::vec2 _position, bool _isPaper);

  void addNumber(int _first, int _number, int _digits, glm::vec2 _position, bool _isPaper);

  float getNumberWidth(int _first, int _number, int _digits);

  void addPlate(glm::vec2 &_position, glm::vec2 _size);

  void addGroundLetters();

  void addReticle();

  void addCompass();

  void draw();

  //How far magnetic north is from true north here. It's made up, like the sky
  const float DECLINATION = 6.0f;

  std::weak_ptr<olivera::Core> core;
  std::weak_ptr<SkyView> view;
  std::weak_ptr<olivera::ShaderProgram> shader;

  std::vector<WordArea> words;
  std::vector<float> bufferData;

  GLuint VAO;
  GLuint VBO;
  unsigned int picture;
  glm::vec2 pictureSize;
};

#include <GL/glew.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>

//The little screen on the staff, 128 x 64 pixels that are on or off
class WizardDisplay
{

public:
  WizardDisplay();

  void clear();

  void drawDot(float _x, float _y);

  void drawBox(int _x, int _y, int _width, int _height);

  void drawLine(glm::vec2 _from, glm::vec2 _to);

  void drawText(std::string _text, int _x, int _y, int _size);

  //Ends there instead of starting
  void drawTextRight(std::string _text, int _x, int _y);

  //Sends the pixels to the graphics card, if they changed
  void upload();

  GLuint getTexture();

  static const int WIDTH = 128;
  static const int HEIGHT = 64;

private:
  std::vector<unsigned char> pixels;
  std::vector<unsigned char> uploaded;

  //5 columns of 7 pixels for each character
  std::vector<std::vector<int>> font;

  GLuint texture;
};

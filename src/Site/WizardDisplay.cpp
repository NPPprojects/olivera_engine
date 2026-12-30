#include "WizardDisplay.h"

#include <algorithm>
#include <cmath>
#include <sstream>

const int WizardDisplay::WIDTH;
const int WizardDisplay::HEIGHT;

WizardDisplay::WizardDisplay()
{
  std::istringstream characters("0:3E5149453E 1:00427F4000 2:4261514946 3:2141454B31 4:1814127F10 5:2745454539 6:3C4A494930 7:0171090503 8:3649494936 9:064949291E %:2313086462 "
    "A:7E1111117E B:7F49494936 C:3E41414122 D:7F4141221C E:7F49494941 F:7F09090901 G:3E4149497A H:7F0808087F I:00417F4100 K:7F08142241 L:7F40404040 M:7F020C027F N:7F0408107F "
    "O:3E4141413E P:7F09090906 R:7F09192946 S:4649494931 T:01017F0101 U:3F4040403F W:3F4038403F Y:0708700807 Z:6151494543");
  font.resize(128);
  std::string character;
  while (characters >> character)
  {
    for (int i = 0; i < 5; i++)
    {
      font.at(character.at(0)).push_back(std::stoi(character.substr(2 + i * 2, 2), nullptr, 16));
    }
  }

  pixels.assign(WIDTH * HEIGHT, 0);
  uploaded = pixels;
  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, WIDTH, HEIGHT, 0, GL_RED, GL_UNSIGNED_BYTE, &pixels.at(0));
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void WizardDisplay::clear()
{
  pixels.assign(WIDTH * HEIGHT, 0);
}

void WizardDisplay::drawDot(float _x, float _y)
{
  int x = std::floor(_x + 0.5f);
  int y = std::floor(_y + 0.5f);
  if (x >= 0 && y >= 0 && x < WIDTH && y < HEIGHT)
  {
    pixels.at(y * WIDTH + x) = 255;
  }
}

void WizardDisplay::drawBox(int _x, int _y, int _width, int _height)
{
  for (int j = 0; j < _height; j++)
  {
    for (int i = 0; i < _width; i++)
    {
      drawDot(_x + i, _y + j);
    }
  }
}

void WizardDisplay::drawLine(glm::vec2 _from, glm::vec2 _to)
{
  int steps = std::ceil(std::max(std::max(std::abs(_from.x - _to.x), std::abs(_from.y - _to.y)), 1.0f));
  for (int i = 0; i <= steps; i++)
  {
    glm::vec2 point = glm::mix(_from, _to, (float)i / steps);
    drawDot(point.x, point.y);
  }
}

void WizardDisplay::drawText(std::string _text, int _x, int _y, int _size)
{
  for (char character : _text)
  {
    std::vector<int> columns = font.at(character);
    for (int i = 0; i < (int)columns.size(); i++)
    {
      for (int j = 0; j < 7; j++)
      {
        if (columns.at(i) >> j & 1)
        {
          drawBox(_x + i * _size, _y + j * _size, _size, _size);
        }
      }
    }
    _x += 6 * _size;
  }
}

void WizardDisplay::drawTextRight(std::string _text, int _x, int _y)
{
  drawText(_text, _x - (int)_text.size() * 6 + 1, _y, 1);
}

void WizardDisplay::upload()
{
  if (pixels == uploaded)
  {
    return;
  }
  uploaded = pixels;
  glBindTexture(GL_TEXTURE_2D, texture);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, WIDTH, HEIGHT, GL_RED, GL_UNSIGNED_BYTE, &pixels.at(0));
  glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint WizardDisplay::getTexture()
{
  return texture;
}

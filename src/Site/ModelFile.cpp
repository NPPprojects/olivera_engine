#include "ModelFile.h"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>

//The engine's Model keeps its points to itself, and an engraving needs to know which faces meet at every edge
ModelFile::ModelFile(std::string _path)
{
  isYUp = false;
  starts.push_back(0);

  std::ifstream file(_path, std::ios::binary | std::ios::ate);
  if (!file.is_open())
  {
    std::cout << "Model failed to load at path: " << _path << std::endl;
    return;
  }
  std::string text((size_t)file.tellg(), ' ');
  file.seekg(0);
  file.read(&text[0], text.size());

  //A line that ends in a backslash goes on in the next one
  for (size_t i = text.find('\\'); i != std::string::npos; i = text.find('\\', i + 1))
  {
    size_t next = i + 1;
    if (next < text.size() && text[next] == '\r')
    {
      next++;
    }
    if (next < text.size() && text[next] == '\n')
    {
      text.replace(i, next - i + 1, next - i + 1, ' ');
    }
  }

  const char* end = text.c_str() + text.size();
  const char* line = text.c_str();
  while (line < end)
  {
    const char* lineEnd = line;
    while (lineEnd < end && *lineEnd != '\n' && *lineEnd != '\r')
    {
      lineEnd++;
    }
    while (line < lineEnd && (*line == ' ' || *line == '\t'))
    {
      line++;
    }
    if (line < lineEnd && *line == '#' && line - text.c_str() < 2000)
    {
      readComment(line, lineEnd);
    }
    readLine(line, lineEnd);
    line = lineEnd + 1;
  }
}

void ModelFile::readLine(const char* _line, const char* _end)
{
  if (_end - _line < 2 || (_line[1] != ' ' && _line[1] != '\t'))
  {
    return;
  }
  if (_line[0] == 'v')
  {
    readPosition(_line + 1, _end);
  }
  if (_line[0] == 'f')
  {
    readFace(_line + 1, _end);
  }
}

void ModelFile::readPosition(const char* _line, const char* _end)
{
  double x = readNumber(_line, _end);
  double y = readNumber(_line, _end);
  double z = readNumber(_line, _end);
  positions.push_back(x);
  if (isYUp == true)
  {
    positions.push_back(-z);
    positions.push_back(y);
  }
  else
  {
    positions.push_back(y);
    positions.push_back(z);
  }
}

double ModelFile::readNumber(const char* &_at, const char* _end)
{
  while (_at < _end && (*_at == ' ' || *_at == '\t'))
  {
    _at++;
  }

  //Most numbers are short and plain, and reading those by hand is many times faster
  const char* start = _at;
  double sign = 1.0;
  if (_at < _end && (*_at == '-' || *_at == '+'))
  {
    if (*_at == '-')
    {
      sign = -1.0;
    }
    _at++;
  }
  double number = 0.0;
  double divisor = 1.0;
  int digits = 0;
  bool isFraction = false;
  while (_at < _end && ((*_at >= '0' && *_at <= '9') || (*_at == '.' && isFraction != true)))
  {
    if (*_at == '.')
    {
      isFraction = true;
    }
    else
    {
      number = number * 10.0 + (*_at - '0');
      digits++;
      if (isFraction == true)
      {
        divisor *= 10.0;
      }
    }
    _at++;
  }
  if (digits > 0 && digits < 16 && (_at == _end || *_at == ' ' || *_at == '\t'))
  {
    return sign * number / divisor;
  }

  //Exponents and very long numbers
  char* after;
  number = std::strtod(start, &after);
  _at = start;
  while (_at < _end && *_at != ' ' && *_at != '\t')
  {
    _at++;
  }
  if (after != _at || start == _at)
  {
    return std::numeric_limits<double>::quiet_NaN();
  }
  return number;
}

void ModelFile::readFace(const char* _line, const char* _end)
{
  int first = corners.size();
  int count = positions.size() / 3;

  while (_line < _end)
  {
    while (_line < _end && (*_line == ' ' || *_line == '\t'))
    {
      _line++;
    }
    if (_line == _end || *_line == '#')
    {
      break;
    }

    //Only the point counts, not the texture and normal after the slashes. Negative ones count from the end
    long corner = std::strtol(_line, NULL, 10);
    if (corner < 0)
    {
      corner += count;
    }
    else
    {
      corner--;
    }
    if (corner < 0 || corner >= count || !std::isfinite(positions[corner * 3] + positions[corner * 3 + 1] + positions[corner * 3 + 2]))
    {
      corners.resize(first);
      return;
    }
    corners.push_back(corner);

    while (_line < _end && *_line != ' ' && *_line != '\t')
    {
      _line++;
    }
  }

  if (corners.size() - first < 3)
  {
    corners.resize(first);
    return;
  }
  starts.push_back(corners.size());
}

void ModelFile::readComment(const char* _line, const char* _end)
{
  //The unit, if somebody wrote it down, and "y-up" if the file isn't from Fusion
  std::string found;
  std::string word;
  for (const char* at = _line; at <= _end; at++)
  {
    if (at < _end && (std::isalnum((unsigned char)*at) || *at == '_' || *at == '-'))
    {
      word += std::tolower((unsigned char)*at);
      continue;
    }
    if (word == "y-up")
    {
      isYUp = true;
    }
    if (word == "mm" || word.find("millimet") == 0)
    {
      found = "mm";
    }
    if (word == "cm" || word.find("centimet") == 0)
    {
      found = "cm";
    }
    if (word == "inch" || word == "inches")
    {
      found = "in";
    }
    word.clear();
  }
  if (unit.empty())
  {
    unit = found;
  }
}

std::vector<double> ModelFile::getPositions()
{
  return positions;
}

std::vector<int> ModelFile::getCorners()
{
  return corners;
}

std::vector<int> ModelFile::getStarts()
{
  return starts;
}

std::string ModelFile::getUnit()
{
  return unit;
}

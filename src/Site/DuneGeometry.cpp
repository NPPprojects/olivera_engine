#include "DuneGeometry.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <unordered_map>

//Plain numbers by hand, which is many times faster than the library. Others go there. _after stays at _at if there is none
static float readNumber(const char* _at, char** _after)
{
  const char* at = _at;
  while (*at == ' ' || *at == '\t')
  {
    at++;
  }
  const char* start = at;
  float sign = 1.0f;
  if (*at == '-')
  {
    sign = -1.0f;
    at++;
  }
  long long digits = 0;
  int count = 0;
  int behind = 0;
  bool isBehind = false;
  while ((*at >= '0' && *at <= '9') || (*at == '.' && !isBehind))
  {
    if (*at == '.')
    {
      isBehind = true;
    }
    else
    {
      digits = digits * 10 + (*at - '0');
      count++;
      behind += isBehind;
    }
    at++;
  }
  if (count == 0 || count > 17 || *at == 'e' || *at == 'E')
  {
    float number = std::strtof(start, _after);
    if (*_after == start)
    {
      *_after = (char*)_at;
    }
    return number;
  }
  const double POWERS[18] = { 1.0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13, 1e14, 1e15, 1e16, 1e17 };
  *_after = (char*)at;
  return sign * (float)(digits / POWERS[behind]);
}

static long readIndex(const char* _at, char** _after)
{
  const char* at = _at;
  while (*at == ' ' || *at == '\t')
  {
    at++;
  }
  long sign = 1;
  if (*at == '-')
  {
    sign = -1;
    at++;
  }
  if (*at < '0' || *at > '9')
  {
    *_after = (char*)_at;
    return 0;
  }
  long number = 0;
  while (*at >= '0' && *at <= '9')
  {
    number = number * 10 + (*at - '0');
    at++;
  }
  *_after = (char*)at;
  return number * sign;
}

unsigned int DuneGeometry::addVertex(glm::vec3 _position, glm::vec3 _normal, glm::vec2 _texCoords, int _material, float _shade)
{
  Vertex vertex;
  vertex.position = _position;
  vertex.normal = _normal;
  vertex.texCoords = _texCoords;
  vertex.material = _material;
  vertex.shade = _shade;
  vertices.push_back(vertex);
  return vertices.size() - 1;
}

void DuneGeometry::addTriangle(unsigned int _first, unsigned int _second, unsigned int _third)
{
  indices.push_back(_first);
  indices.push_back(_second);
  indices.push_back(_third);
}

std::vector<DuneGeometry::Grain> DuneGeometry::getGrains(int _count, unsigned int _seed)
{
  std::vector<float> area;
  float total = 0.0f;
  for (size_t i = 0; i + 2 < indices.size(); i += 3)
  {
    glm::vec3 first = vertices[indices[i]].position;
    //Nothing lies on glass
    if (vertices[indices[i]].material != LENS && vertices[indices[i]].material != PAD)
    {
      total += glm::length(glm::cross(vertices[indices[i + 1]].position - first, vertices[indices[i + 2]].position - first));
    }
    area.push_back(total);
  }

  std::vector<Grain> grains;
  if (area.empty())
  {
    return grains;
  }
  grains.reserve(_count);
  unsigned int seed = _seed;
  for (int i = 0; i < _count; i++)
  {
    float random[3];
    for (int j = 0; j < 3; j++)
    {
      seed ^= seed << 13;
      seed ^= seed >> 17;
      seed ^= seed << 5;
      random[j] = (seed & 0xffffff) / 16777216.0f;
    }
    size_t chosen = std::lower_bound(area.begin(), area.end(), random[0] * total) - area.begin();
    chosen = std::min(chosen, area.size() - 1) * 3;
    if (random[1] + random[2] > 1.0f)
    {
      random[1] = 1.0f - random[1];
      random[2] = 1.0f - random[2];
    }
    Vertex first = vertices[indices[chosen]];
    Vertex second = vertices[indices[chosen + 1]];
    Vertex third = vertices[indices[chosen + 2]];
    Grain grain;
    grain.position = first.position + (second.position - first.position) * random[1] + (third.position - first.position) * random[2];
    grain.normal = first.normal;
    grains.push_back(grain);
  }
  return grains;
}

int DuneGeometry::findMaterial(std::string _name, int _otherwise)
{
  const char* NAMES[] = { "acetate", "lens", "hinge", "skin", "nail", "ring", "stone", "velvet", "hem", "cuff", "plate", "edge", "leather", "cable", "copper", "rubber", "board", "glow", "bolt", "pad", "mark" };
  for (char &letter : _name)
  {
    letter = std::tolower((unsigned char)letter);
  }

  //Hands have exactly these names. In a file from somewhere else, look for words that say enough
  for (int i = 0; i < 21; i++)
  {
    if (_name == NAMES[i] || _name.find(std::string(NAMES[i]) + ".") == 0)
    {
      return i;
    }
  }
  if (_otherwise == ACETATE)
  {
    const char* CLEAR[] = { "lens", "glass_", "glass ", "lense", "transparent", "clear" };
    const char* METAL[] = { "hinge", "metal", "steel", "screw", "pin", "brass", "alumin" };
    for (const char* word : CLEAR)
    {
      if (_name.find(word) != std::string::npos || _name == "glass")
      {
        return LENS;
      }
    }
    for (const char* word : METAL)
    {
      if (_name.find(word) != std::string::npos)
      {
        return HINGE;
      }
    }
  }
  return _otherwise;
}

bool DuneGeometry::loadFile(std::string _path, int _material)
{
  Reader reader;
  if (!openFile(_path, _material, reader))
  {
    return false;
  }
  while (!readLines(reader, 10000))
  {
  }
  return !indices.empty();
}

bool DuneGeometry::openFile(std::string _path, int _material, Reader &_reader)
{
  std::ifstream file(_path, std::ios::binary | std::ios::ate);
  if (!file.is_open())
  {
    return false;
  }
  _reader.text.resize((size_t)file.tellg());
  file.seekg(0);
  file.read(&_reader.text[0], _reader.text.size());
  _reader.otherwise = _material;
  _reader.material = _material;
  return true;
}

bool DuneGeometry::readLines(Reader &_reader, int _count)
{
  std::vector<glm::vec3> &positions = _reader.positions;
  std::vector<float> &shades = _reader.shades;
  std::vector<glm::vec3> &normals = _reader.normals;
  std::vector<glm::vec2> &places = _reader.places;
  std::vector<Reader::Known> &known = _reader.known;
  std::vector<int> &firstKnown = _reader.firstKnown;
  std::vector<unsigned int> &face = _reader.face;
  int &material = _reader.material;

  char* at = &_reader.text[0] + _reader.at;
  char* end = &_reader.text[0] + _reader.text.size();
  for (int read = 0; read < _count && at < end; read++)
  {
    char* line = at;
    while (at < end && *at != '\n')
    {
      at++;
    }
    if (at < end)
    {
      *at = 0;
      at++;
    }
    while (*line == ' ' || *line == '\t')
    {
      line++;
    }

    if (line[0] == 'v' && (line[1] == ' ' || line[1] == '\t' || line[1] == 'n' || line[1] == 't'))
    {
      char* next = line + 1;
      if (line[1] == 'n' || line[1] == 't')
      {
        next++;
      }
      glm::vec3 number = glm::vec3(0.0f);
      for (int i = 0; i < 3; i++)
      {
        number[i] = readNumber(next, &next);
      }
      if (line[1] == 'n')
      {
        normals.push_back(number);
      }
      else if (line[1] == 't')
      {
        places.push_back(glm::vec2(number));
      }
      else
      {
        positions.push_back(number);

        //A grey after the place says how much light gets into that corner
        char* after;
        float shade = readNumber(next, &after);
        if (after == next)
        {
          shade = 1.0f;
        }
        shades.push_back(shade);
      }
    }
    else if (line[0] == 'u' && std::strncmp(line, "usemtl", 6) == 0)
    {
      std::istringstream words(line + 6);
      std::string name;
      words >> name;
      material = findMaterial(name, _reader.otherwise);
      known.clear();
      firstKnown.assign(positions.size() + 1, -1);
    }
    else if ((line[0] == 'o' || line[0] == 'g') && line[1] == ' ' && _reader.otherwise == ACETATE)
    {
      //Some programs only name the parts. A name that says nothing changes nothing
      int found = findMaterial(line + 2, -1);
      if (found >= 0 || findMaterial(line + 2, ACETATE) != ACETATE)
      {
        material = findMaterial(line + 2, ACETATE);
        known.clear();
        firstKnown.assign(positions.size() + 1, -1);
      }
    }
    else if (line[0] == 'f' && (line[1] == ' ' || line[1] == '\t'))
    {
      face.clear();
      char* next = line + 1;
      while (true)
      {
        char* after;
        long corner[3] = { readIndex(next, &after), 0, 0 };
        if (after == next)
        {
          break;
        }
        next = after;
        for (int i = 1; i < 3 && *next == '/'; i++)
        {
          next++;
          corner[i] = readIndex(next, &after);
          next = after;
        }
        long counts[3] = { (long)positions.size(), (long)places.size(), (long)normals.size() };
        for (int i = 0; i < 3; i++)
        {
          if (corner[i] < 0)
          {
            corner[i] += counts[i] + 1;
          }
          if (corner[i] > counts[i])
          {
            corner[i] = 0;
          }
        }
        if (corner[0] < 1)
        {
          break;
        }
        if (corner[2] < 1)
        {
          _reader.hasNormals = false;
        }

        unsigned long long key = corner[0] + ((unsigned long long)corner[1] << 21) + ((unsigned long long)corner[2] << 42);
        if (firstKnown.size() <= positions.size())
        {
          firstKnown.resize(positions.size() + 1, -1);
        }
        int found = firstKnown[corner[0]];
        while (found >= 0 && known[found].key != key)
        {
          found = known[found].next;
        }
        if (found >= 0)
        {
          face.push_back(known[found].vertex);
          continue;
        }
        glm::vec3 normal = glm::vec3(0.0f);
        glm::vec2 place = glm::vec2(0.0f);
        if (corner[2] > 0)
        {
          normal = normals.at(corner[2] - 1);
        }
        if (corner[1] > 0)
        {
          place = places.at(corner[1] - 1);
        }
        unsigned int vertex = addVertex(positions.at(corner[0] - 1), normal, place, material, shades.at(corner[0] - 1));
        Reader::Known made = { key, vertex, firstKnown[corner[0]] };
        firstKnown[corner[0]] = known.size();
        known.push_back(made);
        face.push_back(vertex);
      }
      for (size_t i = 2; i < face.size(); i++)
      {
        addTriangle(face.at(0), face.at(i - 1), face.at(i));
      }
    }
  }

  _reader.at = at - &_reader.text[0];
  if (at < end)
  {
    return false;
  }
  if (!_reader.hasNormals && !indices.empty())
  {
    addNormals();
  }
  return true;
}

void DuneGeometry::getBounds(glm::vec3 &_low, glm::vec3 &_high)
{
  _low = vertices.at(0).position;
  _high = _low;
  for (const Vertex &vertex : vertices)
  {
    _low = glm::min(_low, vertex.position);
    _high = glm::max(_high, vertex.position);
  }
}

void DuneGeometry::addNormals()
{
  //Every corner gets the average of the faces around that point which don't turn away by more than 40 degrees
  struct Place
  {
    long long x, y, z;
    bool operator==(const Place &_other) const { return x == _other.x && y == _other.y && z == _other.z; }
  };
  struct Hash
  {
    size_t operator()(const Place &_place) const { return _place.x * 73856093ll ^ _place.y * 19349663ll ^ _place.z * 83492791ll; }
  };
  glm::vec3 low;
  glm::vec3 high;
  getBounds(low, high);
  float step = std::max(glm::length(high - low) * 0.000002f, 0.0000001f);

  std::unordered_map<Place, std::vector<glm::vec3>, Hash> around;
  std::vector<Vertex> corners;
  corners.reserve(indices.size());
  for (size_t i = 0; i + 2 < indices.size(); i += 3)
  {
    glm::vec3 first = vertices[indices[i]].position;
    glm::vec3 normal = glm::cross(vertices[indices[i + 1]].position - first, vertices[indices[i + 2]].position - first);
    for (int j = 0; j < 3; j++)
    {
      Vertex corner = vertices[indices[i + j]];
      corner.normal = normal;
      corners.push_back(corner);
      Place place = { std::llround((corner.position.x - low.x) / step), std::llround((corner.position.y - low.y) / step), std::llround((corner.position.z - low.z) / step) };
      around[place].push_back(normal);
    }
  }
  vertices = corners;
  indices.clear();
  for (size_t i = 0; i < corners.size(); i++)
  {
    indices.push_back(i);
    glm::vec3 own = corners[i].normal / std::max(glm::length(corners[i].normal), 1e-20f);
    glm::vec3 sum = glm::vec3(0.0f);
    Place place = { std::llround((corners[i].position.x - low.x) / step), std::llround((corners[i].position.y - low.y) / step), std::llround((corners[i].position.z - low.z) / step) };
    for (glm::vec3 normal : around[place])
    {
      float length = glm::length(normal);
      if (length > 1e-20f && glm::dot(normal / length, own) > 0.76f)
      {
        sum += normal;
      }
    }
    vertices[i].normal = own;
    if (glm::length(sum) > 1e-20f)
    {
      vertices[i].normal = glm::normalize(sum);
    }
  }
}

float DuneGeometry::getSymmetry(int _axis)
{
  //How much of the model is still there after looking at it in a mirror
  glm::vec3 low;
  glm::vec3 high;
  getBounds(low, high);
  const int CELLS = 24;
  std::vector<char> filled(CELLS * CELLS * CELLS, 0);
  for (const Grain &grain : getGrains(30000, 77u))
  {
    glm::ivec3 cell = glm::clamp(glm::ivec3((grain.position - low) / glm::max(high - low, glm::vec3(0.000001f)) * (float)CELLS), 0, CELLS - 1);
    filled[cell.x + CELLS * (cell.y + CELLS * cell.z)] = 1;
  }
  int both = 0;
  int any = 0;
  for (int i = 0; i < CELLS * CELLS * CELLS; i++)
  {
    glm::ivec3 cell = glm::ivec3(i % CELLS, i / CELLS % CELLS, i / CELLS / CELLS);
    cell[_axis] = CELLS - 1 - cell[_axis];
    if (filled[i])
    {
      any++;
      both += filled[cell.x + CELLS * (cell.y + CELLS * cell.z)];
    }
  }
  return (float)both / std::max(any, 1);
}

void DuneGeometry::guessFrame(float &_scale, glm::vec3 &_upwards, glm::vec3 &_front)
{
  glm::vec3 low;
  glm::vec3 high;
  getBounds(low, high);
  glm::vec3 size = high - low;

  //The two halves are alike, so that is across. Of the other two, glasses are lower than they are deep
  int across = 0;
  float best = -1.0f;
  for (int axis = 0; axis < 3; axis++)
  {
    float symmetry = getSymmetry(axis) + 0.25f * size[axis] / std::max(size.x, std::max(size.y, size.z));
    if (symmetry > best)
    {
      best = symmetry;
      across = axis;
    }
  }
  int up = (across + 1) % 3;
  int deep = (across + 2) % 3;
  if (size[up] > size[deep])
  {
    std::swap(up, deep);
  }
  glm::vec3 middle = (low + high) * 0.5f;

  //The front is where the bridge is: only there something is in the middle
  float bridge = 0.0f;
  int count = 0;
  std::vector<Grain> grains = getGrains(40000, 99u);
  for (const Grain &grain : grains)
  {
    if (std::abs(grain.position[across] - middle[across]) < size[across] * 0.08f)
    {
      bridge += grain.position[deep];
      count++;
    }
  }
  glm::vec3 front = glm::vec3(0.0f);
  front[deep] = 1.0f;
  if (count > 0 && bridge / count < middle[deep])
  {
    front[deep] = -1.0f;
  }

  //The temples leave the front above its middle
  float temples = 0.0f;
  float rims = 0.0f;
  int templeCount = 0;
  int rimCount = 0;
  for (const Grain &grain : grains)
  {
    float behind = 0.5f - (grain.position[deep] - middle[deep]) / size[deep] * front[deep];
    if (behind > 0.25f && behind < 0.55f)
    {
      temples += grain.position[up];
      templeCount++;
    }
    if (behind < 0.12f)
    {
      rims += grain.position[up];
      rimCount++;
    }
  }
  glm::vec3 upwards = glm::vec3(0.0f);
  upwards[up] = 1.0f;
  if (templeCount > 0 && rimCount > 0 && temples / templeCount < rims / rimCount)
  {
    upwards[up] = -1.0f;
  }

  if (_scale <= 0.0f)
  {
    _scale = 14.2f / size[across];
  }
  if (glm::length(_upwards) < 0.5f)
  {
    _upwards = upwards;
  }
  if (glm::length(_front) < 0.5f)
  {
    _front = front;
  }
}

void DuneGeometry::fitFrame(std::string _path)
{
  //Somebody who knows how it lies writes it into the file
  float scale = 0.0f;
  glm::vec3 upwards = glm::vec3(0.0f);
  glm::vec3 front = glm::vec3(0.0f);
  std::ifstream file(_path);
  std::string line;
  for (int i = 0; i < 60 && std::getline(file, line); i++)
  {
    if (line.find("# journey:") != 0)
    {
      continue;
    }
    std::istringstream words(line.substr(10));
    std::string word;
    while (words >> word)
    {
      std::string value;
      words >> value;
      if (word == "scale")
      {
        scale = std::strtof(value.c_str(), NULL);
        continue;
      }
      glm::vec3 direction = glm::vec3(0.0f);
      float sign = 1.0f;
      for (char letter : value)
      {
        if (letter == '-')
        {
          sign = -1.0f;
        }
        if (std::tolower(letter) >= 'x' && std::tolower(letter) <= 'z')
        {
          direction[std::tolower(letter) - 'x'] = sign;
        }
      }
      if (glm::length(direction) < 0.5f)
      {
        continue;
      }
      if (word == "up")
      {
        upwards = direction;
      }
      if (word == "front")
      {
        front = direction;
      }
    }
  }

  //To find it out takes a while, so only if something is missing
  if (scale <= 0.0f || glm::length(upwards) < 0.5f || glm::length(front) < 0.5f)
  {
    guessFrame(scale, upwards, front);
  }

  glm::vec3 right = glm::cross(upwards, front);
  if (glm::length(right) < 0.5f)
  {
    std::cout << "The front and the top of the frame can't be the same side" << std::endl;
    return;
  }

  glm::vec3 low;
  glm::vec3 high;
  getBounds(low, high);
  glm::vec3 middle = (low + high) * 0.5f;

  //A file made to these sizes stays exactly where it is, because the fingers were fitted to it
  if (right.x > 0.5f && upwards.y > 0.5f && front.z > 0.5f && std::abs(scale - 1.0f) < 0.08f && std::abs(middle.x) < 0.3f && std::abs(high.z) < 1.0f)
  {
    return;
  }

  glm::vec3 lowest = glm::vec3(1e9f);
  glm::vec3 highest = glm::vec3(-1e9f);
  for (Vertex &vertex : vertices)
  {
    vertex.position = glm::vec3(glm::dot(vertex.position, right), glm::dot(vertex.position, upwards), glm::dot(vertex.position, front)) * scale;
    vertex.normal = glm::vec3(glm::dot(vertex.normal, right), glm::dot(vertex.normal, upwards), glm::dot(vertex.normal, front));
    lowest = glm::min(lowest, vertex.position);
    highest = glm::max(highest, vertex.position);
  }

  //Between the lenses, on the front. The temples may hang lower than the rims, so only the front counts for the height
  float lowRim = 1e9f;
  float highRim = -1e9f;
  for (const Vertex &vertex : vertices)
  {
    if (vertex.position.z > highest.z - 1.6f)
    {
      lowRim = std::min(lowRim, vertex.position.y);
      highRim = std::max(highRim, vertex.position.y);
    }
  }
  glm::vec3 origin = glm::vec3((lowest.x + highest.x) * 0.5f, (lowRim + highRim) * 0.5f, highest.z);
  for (Vertex &vertex : vertices)
  {
    vertex.position -= origin;
  }
}

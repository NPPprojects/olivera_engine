#include "SneezeSound.h"

#include <algorithm>
#include <cmath>

const float SneezeSound::LENGTH = 12.0f;

void SneezeSound::onInitialise()
{
  core = getCore();
  frameCount = 0;
  binCount = 0;
  version = 0;
  state = WAITING;
  binWidth = 1.0f;
  frameLength = 1.0f;
  firstFrame = 0.0f;
  time = 0.0f;
  reveal = 0.0f;
  paper = glm::vec3(231, 230, 222) / 255.0f;
  ink = glm::vec3(19, 18, 15) / 255.0f;
  isCalm = false;
}

void SneezeSound::onTick()
{
  //The core clears the window with this color
  glClearColor(paper.x, paper.y, paper.z, 1.0f);

  if (state == WAITING || state == PLAYING)
  {
    reveal = 0.0f;
  }
  else if (state == EXAMPLE || isCalm == true)
  {
    reveal = 1.0f;
  }
  else
  {
    reveal = std::min(reveal + std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f) / 0.6f, 1.0f);
  }
}

void SneezeSound::hear(const float* _power, int _frameCount, int _binCount, float _binWidth, float _frameLength, float _firstFrame)
{
  power.assign(_power, _power + _frameCount * _binCount);
  frameCount = _frameCount;
  binCount = _binCount;
  binWidth = _binWidth;
  frameLength = _frameLength;
  firstFrame = _firstFrame;
  version++;
}

//How loud every line is in every frame, from 0 to 1. The first line is the lowest pitch
std::vector<float> SneezeSound::getLoudness(int _lineCount, int _smoothing)
{
  std::vector<float> loudness(_lineCount * frameCount);
  std::vector<float> line(frameCount);

  for (int i = 0; i < _lineCount; i++)
  {
    //Pitch is heard in steps that multiply, so high lines cover more of it
    float from = 150.0f * std::pow(9500.0f / 150.0f, std::pow((float)i / _lineCount, 0.8f));
    float to = 150.0f * std::pow(9500.0f / 150.0f, std::pow((float)(i + 1) / _lineCount, 0.8f));
    int first = std::max(1, (int)std::round(from / binWidth));
    int last = std::min(std::max(first + 1, (int)std::round(to / binWidth)), binCount);

    //High sounds are weaker, so they are raised. The fan never stops, so it's kept from hiding what is behind it
    float height = (float)i / _lineCount;
    float tilt = 16.0f * height - 13.0f * (1.0f - glm::smoothstep(0.0f, 0.38f, height));

    for (int j = 0; j < frameCount; j++)
    {
      float sum = 0.0f;
      for (int k = first; k < last; k++)
      {
        sum += power.at(j * binCount + k);
      }
      float decibels = 10.0f * std::log10(sum / (last - first) + 0.000000000001f);
      line.at(j) = std::pow(glm::clamp((decibels + 72.0f + tilt) / 42.0f, 0.0f, 1.0f), 1.5f);
    }

    //Take the edge off what is finer than a pixel
    for (int j = 0; j < frameCount; j++)
    {
      float sum = 0.0f;
      float weight = 0.0f;
      for (int k = -_smoothing; k <= _smoothing; k++)
      {
        if (j + k >= 0 && j + k < frameCount)
        {
          float share = _smoothing + 1 - std::abs(k);
          sum += line.at(j + k) * share;
          weight += share;
        }
      }
      loudness.at(i * frameCount + j) = sum / weight;
    }
  }

  return loudness;
}

void SneezeSound::setState(int _state)
{
  state = _state;
}

void SneezeSound::setTime(float _time)
{
  time = _time;
}

void SneezeSound::addMark(int _lane, float _start, float _length, bool _isRight)
{
  Mark mark;
  mark.lane = _lane;
  mark.start = _start;
  mark.length = _length;
  mark.isRight = _isRight;
  marks.push_back(mark);
}

void SneezeSound::clearMarks()
{
  marks.clear();
}

void SneezeSound::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

void SneezeSound::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
}

int SneezeSound::getState()
{
  return state;
}

float SneezeSound::getTime()
{
  return time;
}

//How far the answer has been shown, from 0 to 1
float SneezeSound::getReveal()
{
  return reveal;
}

float SneezeSound::getFrameLength()
{
  return frameLength;
}

float SneezeSound::getFirstFrame()
{
  return firstFrame;
}

int SneezeSound::getFrameCount()
{
  return frameCount;
}

//Another number for every sound
int SneezeSound::getVersion()
{
  return version;
}

std::vector<SneezeSound::Mark> SneezeSound::getMarks()
{
  return marks;
}

glm::vec3 SneezeSound::getPaper()
{
  return paper;
}

glm::vec3 SneezeSound::getInk()
{
  return ink;
}

bool SneezeSound::getIsCalm()
{
  return isCalm;
}

bool SneezeSound::getIsStill()
{
  return state == WAITING || (state != PLAYING && reveal >= 1.0f);
}

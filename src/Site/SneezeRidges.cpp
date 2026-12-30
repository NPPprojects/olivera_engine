#include "SneezeRidges.h"
#include "SneezeCamera.h"
#include "SneezeSound.h"

#include <cmath>
#include <vector>

void SneezeRidges::onInitialise(std::string _shader, std::shared_ptr<SneezeSound> _sound, std::shared_ptr<SneezeCamera> _camera)
{
  sound = _sound;
  camera = _camera;
  shader = getCore()->getResources()->load<olivera::ShaderProgram>(_shader);
  version = -1;
  lineCount = 0;
  smoothing = 0;

  //The shader works out every point from its number, but there has to be a vertex array
  glGenVertexArrays(1, &VAO);

  glGenTextures(1, &loudness);
  glBindTexture(GL_TEXTURE_2D, loudness);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

//Fill the texture again when the sound or the number of lines changes
void SneezeRidges::measure()
{
  int lines = camera.lock()->getLineCount();
  float framesPerPixel = camera.lock()->getRowLength() / sound.lock()->getFrameLength() / camera.lock()->getWidth();
  int smooth = 1 + (int)std::round(framesPerPixel);
  if (sound.lock()->getVersion() == version && lines == lineCount && smooth == smoothing)
  {
    return;
  }

  version = sound.lock()->getVersion();
  lineCount = lines;
  smoothing = smooth;
  if (sound.lock()->getFrameCount() == 0)
  {
    return;
  }

  std::vector<float> values = sound.lock()->getLoudness(lineCount, smoothing);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, loudness);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, sound.lock()->getFrameCount(), lineCount, 0, GL_RED, GL_FLOAT, values.data());
  glBindTexture(GL_TEXTURE_2D, 0);
}

void SneezeRidges::onDisplay()
{
  measure();

  float time = sound.lock()->getTime();
  if (sound.lock()->getState() == SneezeSound::WAITING)
  {
    time = -1.0f;
  }

  glm::vec3 sneezes[3] = { glm::vec3(-1.0f), glm::vec3(-1.0f), glm::vec3(-1.0f) };
  int count = 0;
  for (SneezeSound::Mark mark : sound.lock()->getMarks())
  {
    if (mark.lane == SneezeSound::SNEEZE && count < 3)
    {
      sneezes[count] = glm::vec3(mark.start, mark.start + mark.length, 0.0f);
      count++;
    }
  }

  //Both sides of a ridge can be seen
  glDisable(GL_CULL_FACE);

  int columns = std::ceil(camera.lock()->getWidth() * camera.lock()->getPixelRatio());
  shader.lock()->useShader();
  shader.lock()->setMat4("projection", camera.lock()->getProjection());
  shader.lock()->setVec2("viewSize", glm::vec2(getCore()->getScreenWidth(), getCore()->getScreenHeight()));
  shader.lock()->setFloat("pixelRatio", camera.lock()->getPixelRatio());
  shader.lock()->setInt("columns", columns);
  shader.lock()->setInt("lineCount", camera.lock()->getLineCount());
  shader.lock()->setInt("frameCount", sound.lock()->getFrameCount());
  shader.lock()->setFloat("frameLength", sound.lock()->getFrameLength());
  shader.lock()->setFloat("firstFrame", sound.lock()->getFirstFrame());
  shader.lock()->setFloat("rowLength", camera.lock()->getRowLength());
  shader.lock()->setFloat("depth", camera.lock()->getDepth());
  shader.lock()->setFloat("peak", camera.lock()->getPeak());
  shader.lock()->setFloat("time", time);
  shader.lock()->setFloat("reveal", sound.lock()->getReveal());
  shader.lock()->setVec3("sneezes[0]", sneezes[0]);
  shader.lock()->setVec3("sneezes[1]", sneezes[1]);
  shader.lock()->setVec3("sneezes[2]", sneezes[2]);
  shader.lock()->setVec3("paper", sound.lock()->getPaper());
  shader.lock()->setVec3("ink", sound.lock()->getInk());
  shader.lock()->setInt("loudness", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, loudness);
  glBindVertexArray(VAO);

  for (int i = 0; i < camera.lock()->getRowCount(); i++)
  {
    shader.lock()->setMat4("view", camera.lock()->getView(i));
    shader.lock()->setFloat("rowStart", i * camera.lock()->getRowLength());

    //The slopes hide what is behind them, then come the lines along their tops
    shader.lock()->setBool("isLine", false);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (columns + 1) * 2, camera.lock()->getLineCount());
    shader.lock()->setBool("isLine", true);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (columns + 1) * 2, camera.lock()->getLineCount());
  }

  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  glEnable(GL_CULL_FACE);
}

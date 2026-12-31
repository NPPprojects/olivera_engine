#include "FilmScreen.h"

#include <algorithm>
#include <cmath>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

const float FilmScreen::DISSOLVE = 0.8f;

std::weak_ptr<FilmScreen> FilmScreen::pageScreen;

void FilmScreen::onInitialise(std::string _shader, std::string _square)
{
  core = getCore();
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>(_shader);
  square = core.lock()->getResources()->load<olivera::VertexArray>(_square);
  pageScreen = getEntity()->getComponent<FilmScreen>();

  size = glm::ivec2(0);
  window = glm::ivec2(0);
  isFrameNew = false;
  isPhoto = false;
  isCalm = false;
  photo = 0.0f;
  seed = 0.0f;
  quietFrames = 0;
  paper = glm::vec3(231, 230, 222) / 255.0f;
  ink = glm::vec3(19, 18, 15) / 255.0f;

  glGenTextures(1, &texture);
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);

#ifndef __EMSCRIPTEN__
  uploadBall();
#endif
}

void FilmScreen::onStart()
{
  //The mouse stays free, this is a page and not a game
  SDL_SetRelativeMouseMode(SDL_FALSE);
}

void FilmScreen::onTick()
{
  core.lock()->fillWindow();
  glm::ivec2 now = glm::ivec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight());
  if (now != window)
  {
    window = now;
    quietFrames = 0;
  }

#ifndef __EMSCRIPTEN__
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    if (key == SDL_SCANCODE_SPACE)
    {
      setIsPhoto(!isPhoto);
    }
  }
#endif

  if (isFrameNew == true)
  {
    upload();
    isFrameNew = false;
    quietFrames = 0;
  }

  //The first frame after a rest comes late, and shouldn't jump
  float step = std::min(core.lock()->getEnvironment()->getDeltaTime(), 0.05f) / DISSOLVE;
  if (isCalm == true)
  {
    step *= 3.0f;
  }
  float before = photo;
  if (isPhoto == true)
  {
    photo = std::min(photo + step, 1.0f);
  }
  else
  {
    photo = std::max(photo - step, 0.0f);
  }
  if (photo != before)
  {
    quietFrames = 0;
  }

  quietFrames++;
  if (quietFrames == 4)
  {
    rest();
  }
}

void FilmScreen::rest()
{
#ifdef __EMSCRIPTEN__
  //The same picture sixty times a second only makes a phone warm, so the page stops the engine until something happens
  EM_ASM({ if (Module['filmRests']) { Module['filmRests'](); } });
#endif
}

void FilmScreen::wake()
{
  quietFrames = 0;
}

void FilmScreen::changeFrame()
{
  isFrameNew = true;
}

void FilmScreen::setIsPhoto(bool _isPhoto)
{
  isPhoto = _isPhoto;
  quietFrames = 0;
}

void FilmScreen::setIsCalm(bool _isCalm)
{
  isCalm = _isCalm;
  quietFrames = 0;
}

void FilmScreen::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
  quietFrames = 0;
}

void FilmScreen::upload()
{
#ifdef __EMSCRIPTEN__
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);

  //Straight from the page's video, its first row is the top. Gives the width and the height in one number, or 0 if it has no picture yet
  int uploaded = EM_ASM_INT({
    const film = Module['filmSource'];
    const width = film ? film.videoWidth || film.naturalWidth || 0 : 0;
    const height = film ? film.videoHeight || film.naturalHeight || 0 : 0;
    if (!width || !height) return 0;
    if (width === $0 && height === $1) GLctx.texSubImage2D(GLctx.TEXTURE_2D, 0, 0, 0, GLctx.RGBA, GLctx.UNSIGNED_BYTE, film);
    else GLctx.texImage2D(GLctx.TEXTURE_2D, 0, GLctx.RGBA8, GLctx.RGBA, GLctx.UNSIGNED_BYTE, film);
    return width * 65536 + height;
  }, size.x, size.y);
  if (uploaded != 0)
  {
    size = glm::ivec2(uploaded / 65536, uploaded % 65536);
    glGenerateMipmap(GL_TEXTURE_2D);

    //Another grain for every frame
    seed = std::fmod(seed + 1.0f, 97.0f);
  }
  glBindTexture(GL_TEXTURE_2D, 0);
#endif
}

#ifndef __EMSCRIPTEN__
void FilmScreen::uploadBall()
{
  size = glm::ivec2(720, 1280);
  std::vector<unsigned char> pixels;
  for (int y = 0; y < size.y; y++)
  {
    for (int x = 0; x < size.x; x++)
    {
      glm::vec2 place = (glm::vec2(x, y) - glm::vec2(size) * 0.5f) / 300.0f;
      float light = 0.55f - 0.2f * y / size.y;
      float inside = 1.0f - glm::dot(place, place);
      if (inside > 0.0f)
      {
        light = 0.06f + 0.9f * std::max(glm::dot(glm::vec3(place, std::sqrt(inside)), glm::normalize(glm::vec3(-0.6f, -0.6f, 0.5f))), 0.0f);
      }
      unsigned char value = light * 255.0f;
      pixels.insert(pixels.end(), { value, value, value, 255 });
    }
  }
  glBindTexture(GL_TEXTURE_2D, texture);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, size.x, size.y, 0, GL_RGBA, GL_UNSIGNED_BYTE, &pixels.at(0));
  glGenerateMipmap(GL_TEXTURE_2D);
  glBindTexture(GL_TEXTURE_2D, 0);
}
#endif

void FilmScreen::onDisplay()
{
  float pixelRatio = core.lock()->getPixelRatio();

  //All of the film, with paper next to it if the window has another shape, and room for the line around it
  glm::vec4 frame = glm::vec4(0.0f);
  if (size.x > 0)
  {
    glm::vec2 room = glm::vec2(window) - 2.0f * std::ceil(1.5f * pixelRatio);
    float scale = std::min(room.x / size.x, room.y / size.y);
    glm::vec2 shown = glm::max(glm::round(glm::vec2(size) * scale), glm::vec2(1.0f));
    glm::vec2 corner = glm::floor((glm::vec2(window) - shown) * 0.5f);
    frame = glm::vec4(corner, shown);
  }

  shader.lock()->useShader();
  shader.lock()->setInt("film", 0);
  shader.lock()->setVec4("frame", frame);
  shader.lock()->setFloat("windowHeight", window.y);
  shader.lock()->setFloat("pixelRatio", pixelRatio);
  shader.lock()->setFloat("photo", photo);
  shader.lock()->setBool("isCalm", isCalm);
  shader.lock()->setFloat("seed", seed);
  shader.lock()->setVec3("paper", paper);
  shader.lock()->setVec3("ink", ink);

  //Finer lines in a small film, or a person in it has too few of them. But never so fine that a screen can't show them
  shader.lock()->setFloat("gap", glm::clamp(std::sqrt(frame.z * frame.w) / pixelRatio / 165.0f, 2.7f, 4.0f) * pixelRatio);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, texture);
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(square.lock()->getVAO());
  glDrawArrays(GL_TRIANGLES, 0, square.lock()->getVerticiesCount());
  glBindVertexArray(0);
  glEnable(GL_DEPTH_TEST);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void filmFrame()
{
  if (!FilmScreen::pageScreen.expired())
  {
    FilmScreen::pageScreen.lock()->changeFrame();
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void filmPhoto(int _isPhoto)
{
  if (!FilmScreen::pageScreen.expired())
  {
    FilmScreen::pageScreen.lock()->setIsPhoto(_isPhoto != 0);
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void filmCalm(int _isCalm)
{
  if (!FilmScreen::pageScreen.expired())
  {
    FilmScreen::pageScreen.lock()->setIsCalm(_isCalm != 0);
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void filmColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  if (!FilmScreen::pageScreen.expired())
  {
    FilmScreen::pageScreen.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
  }
}

extern "C" EMSCRIPTEN_KEEPALIVE void filmWake()
{
  if (!FilmScreen::pageScreen.expired())
  {
    FilmScreen::pageScreen.lock()->wake();
  }
}
#endif

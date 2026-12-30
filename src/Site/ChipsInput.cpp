#include "ChipsInput.h"
#include "ChipsCamera.h"
#include "ChipsRenderer.h"
#include "ChipsTable.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<ChipsCamera> ChipsInput::pageCamera;
std::weak_ptr<ChipsTable> ChipsInput::pageTable;
std::weak_ptr<ChipsRenderer> ChipsInput::pageRenderer;

void ChipsInput::onInitialise(std::shared_ptr<ChipsCamera> _camera, std::shared_ptr<ChipsTable> _table, std::shared_ptr<ChipsRenderer> _renderer)
{
  core = getCore();
  camera = _camera;
  table = _table;
  pageCamera = _camera;
  pageTable = _table;
  pageRenderer = _renderer;
  isPressed = false;
  seed = 0;
}

void ChipsInput::onTick()
{
#ifndef __EMSCRIPTEN__
  //Without a page around it, N deals another table and C counts it
  if (seed == 0)
  {
    seed = SDL_GetTicks() + 1;
    table.lock()->deal(20 + seed % 61, seed, false);
  }
  for (int key : core.lock()->getKeyboard()->getKeyPressed())
  {
    switch (key)
    {
    case SDL_SCANCODE_N:
      seed = SDL_GetTicks();
      table.lock()->deal(20 + seed % 61, seed, false);
      break;
    case SDL_SCANCODE_C:
      table.lock()->count(false);
      break;
    case SDL_SCANCODE_SPACE:
      table.lock()->knock();
      break;
    case SDL_SCANCODE_LEFT:
      camera.lock()->turn(glm::vec2(-0.12f, 0.0f));
      break;
    case SDL_SCANCODE_RIGHT:
      camera.lock()->turn(glm::vec2(0.12f, 0.0f));
      break;
    case SDL_SCANCODE_UP:
      camera.lock()->turn(glm::vec2(0.0f, 0.08f));
      break;
    case SDL_SCANCODE_DOWN:
      camera.lock()->turn(glm::vec2(0.0f, -0.08f));
      break;
    }
  }

  int x, y;
  bool isDown = (SDL_GetMouseState(&x, &y) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
  glm::vec2 place = glm::vec2((float)x / core.lock()->getScreenWidth() * 2.0f - 1.0f, 1.0f - (float)y / core.lock()->getScreenHeight() * 2.0f);
  if (isDown == true && isPressed == false)
  {
    table.lock()->press(place);
  }
  else if (isDown == true)
  {
    table.lock()->drag(place);
  }
  else if (isPressed == true)
  {
    table.lock()->release();
  }
  isPressed = isDown;
#endif
}

#ifdef __EMSCRIPTEN__
extern "C" EMSCRIPTEN_KEEPALIVE void chipsDeal(int _count, unsigned int _seed, bool _isCalm)
{
  ChipsInput::pageTable.lock()->deal(_count, _seed, _isCalm);
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsCount(bool _isCalm)
{
  ChipsInput::pageTable.lock()->count(_isCalm);
}

extern "C" EMSCRIPTEN_KEEPALIVE int chipsTotal()
{
  return ChipsInput::pageTable.lock()->getTotal();
}

extern "C" EMSCRIPTEN_KEEPALIVE bool chipsIsStill()
{
  return ChipsInput::pageTable.lock()->getIsStill();
}

extern "C" EMSCRIPTEN_KEEPALIVE bool chipsIsOnChip(float _x, float _y)
{
  return ChipsInput::pageTable.lock()->isOnChip(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE bool chipsPress(float _x, float _y)
{
  return ChipsInput::pageTable.lock()->press(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsDrag(float _x, float _y)
{
  ChipsInput::pageTable.lock()->drag(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsRelease()
{
  ChipsInput::pageTable.lock()->release();
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsTurn(float _x, float _y)
{
  ChipsInput::pageCamera.lock()->turn(glm::vec2(_x, _y));
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsKnock()
{
  ChipsInput::pageTable.lock()->knock();
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsSetColors(float _paperRed, float _paperGreen, float _paperBlue, float _inkRed, float _inkGreen, float _inkBlue)
{
  ChipsInput::pageRenderer.lock()->setColors(glm::vec3(_paperRed, _paperGreen, _paperBlue), glm::vec3(_inkRed, _inkGreen, _inkBlue));
}

extern "C" EMSCRIPTEN_KEEPALIVE void chipsSetDigits(const unsigned char* _pixels, int _width, int _height)
{
  ChipsInput::pageRenderer.lock()->setDigits(_pixels, _width, _height);
}
#endif

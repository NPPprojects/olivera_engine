#include "MazeCamera.h"
#include "MazeGrid.h"
#include "MazeRace.h"

#include <algorithm>
#include <cmath>

const float MazeCamera::MARGIN = 0.75f;
const float MazeCamera::THICKNESS = 0.55f;
const float MazeCamera::REACH = 0.75f;
const float MazeCamera::TABLE_THICKNESS = 1.1f;

void MazeCamera::onInitialise(std::shared_ptr<MazeRace> _race)
{
  core = getCore();
  race = _race;

  for (int i = 0; i < 3; i++)
  {
    contexts.push_back(std::make_shared<olivera::CurrentCamera>());
  }

  //The engine draws everything once for each camera it knows. The mazes choose their own, so it only needs one
  core.lock()->getCameraList()->addCamera(contexts.at(0));
}

void MazeCamera::onStart()
{
  //The mouse stays free, and the page scrolls when the wheel turns or a finger moves. The page tells where the pointer is
  SDL_SetRelativeMouseMode(SDL_FALSE);
#ifdef __EMSCRIPTEN__
  SDL_EventState(SDL_MOUSEWHEEL, SDL_IGNORE);
  SDL_EventState(SDL_MOUSEBUTTONDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERDOWN, SDL_IGNORE);
  SDL_EventState(SDL_FINGERMOTION, SDL_IGNORE);
  SDL_EventState(SDL_FINGERUP, SDL_IGNORE);
#endif
}

void MazeCamera::onTick()
{
  core.lock()->fillWindow();
  float width = std::max(core.lock()->getScreenWidth(), 1);
  float height = std::max(core.lock()->getScreenHeight(), 1);

  for (int i = 0; i < 3; i++)
  {
    //Round the edges and not the size, so that no gap shows between two
    glm::vec4 viewport = glm::vec4(std::round(width * i / 3.0f), 0.0f, std::round(width * (i + 1) / 3.0f), height);
    if (height > width)
    {
      viewport = glm::vec4(0.0f, std::round(height * (2 - i) / 3.0f), width, std::round(height * (3 - i) / 3.0f));
    }
    viewport.z = std::max(viewport.z - viewport.x, 1.0f);
    viewport.w = std::max(viewport.w - viewport.y, 1.0f);
    contexts.at(i)->setViewport(viewport);

    //From far away with a long lens, so that the back of the maze isn't much smaller than the front
    float half = race.lock()->getGrid()->getSize() / 2.0f + MARGIN + REACH;
    float angle = glm::radians(61.0f);
    if (height > width)
    {
      //A small screen needs every pixel, so look at it more from above
      angle = glm::radians(69.0f);
    }
    glm::mat4 view = glm::lookAt(glm::vec3(0.0f, std::sin(angle), std::cos(angle)) * half * 6.2f, glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
    glm::mat4 projection = glm::perspective(glm::radians(24.0f), viewport.z / viewport.w, half * 3.0f, half * 10.0f);

    //Then move and scale the picture until the table fits exactly
    glm::vec2 minimum = glm::vec2(1000.0f);
    glm::vec2 maximum = glm::vec2(-1000.0f);
    const glm::vec3 corners[4] = { glm::vec3(-half, -THICKNESS, -half), glm::vec3(half, -THICKNESS, -half), glm::vec3(-half, -THICKNESS - TABLE_THICKNESS, half), glm::vec3(half, -THICKNESS - TABLE_THICKNESS, half) };
    for (glm::vec3 corner : corners)
    {
      glm::vec4 clip = projection * view * glm::vec4(corner, 1.0f);
      minimum = glm::min(minimum, glm::vec2(clip) / clip.w);
      maximum = glm::max(maximum, glm::vec2(clip) / clip.w);
    }
    glm::vec2 room = glm::vec2(2.0f) - glm::vec2(4.0f * core.lock()->getPixelRatio()) / glm::vec2(viewport.z, viewport.w);
    glm::vec2 fit = room / (maximum - minimum);
    float scale = std::min(fit.x, fit.y);
    glm::mat4 place = glm::scale(glm::mat4(1.0f), glm::vec3(scale, scale, 1.0f));
    place = glm::translate(place, glm::vec3((minimum + maximum) * -0.5f, 0.0f));

    contexts.at(i)->setView(view);
    contexts.at(i)->setProjection(place * projection);
  }
}

std::shared_ptr<olivera::CurrentCamera> MazeCamera::getContext(int _index)
{
  return contexts.at(_index);
}

void MazeCamera::useViewport(int _index)
{
  glm::vec4 viewport = contexts.at(_index)->getViewport();
  glViewport(viewport.x, viewport.y, viewport.z, viewport.w);
}

MazeCamera::Table MazeCamera::getTable(int _index)
{
  float half = race.lock()->getGrid()->getSize() / 2.0f + MARGIN + REACH;
  Table table;
  table.left = -half;
  table.right = half;
  table.back = -half;
  table.front = half;

  //Next to each other it is one long table, which goes on where another maze stands
  if (core.lock()->getScreenWidth() >= core.lock()->getScreenHeight())
  {
    if (_index > 0)
    {
      table.left = -half * 3.0f;
    }
    if (_index < 2)
    {
      table.right = half * 3.0f;
    }
  }
  return table;
}

int MazeCamera::findMaze(glm::vec2 _pixel)
{
  float y = core.lock()->getScreenHeight() - _pixel.y;
  for (int i = 0; i < 3; i++)
  {
    glm::vec4 viewport = contexts.at(i)->getViewport();
    if (_pixel.x >= viewport.x && _pixel.x < viewport.x + viewport.z && y >= viewport.y && y < viewport.y + viewport.w)
    {
      return i;
    }
  }
  return -1;
}

glm::vec2 MazeCamera::findCell(int _index, glm::vec2 _pixel, float _height)
{
  glm::vec4 viewport = contexts.at(_index)->getViewport();
  float y = core.lock()->getScreenHeight() - _pixel.y;
  glm::vec2 seen = glm::vec2((_pixel.x - viewport.x) / viewport.z, (y - viewport.y) / viewport.w) * 2.0f - 1.0f;

  //Two points that show there, and on from the first to that height
  glm::mat4 back = glm::inverse(contexts.at(_index)->getProjection() * contexts.at(_index)->getView());
  glm::vec4 near = back * glm::vec4(seen, -1.0f, 1.0f);
  glm::vec4 far = back * glm::vec4(seen, 1.0f, 1.0f);
  glm::vec3 from = glm::vec3(near) / near.w;
  glm::vec3 direction = glm::vec3(far) / far.w - from;
  glm::vec3 point = from + direction * (_height - from.y) / direction.y;
  return glm::vec2(point.x, point.z) + race.lock()->getGrid()->getSize() / 2.0f;
}

float MazeCamera::getCellSize()
{
  glm::vec4 viewport = contexts.at(0)->getViewport();
  glm::mat4 camera = contexts.at(0)->getProjection() * contexts.at(0)->getView();
  glm::vec4 middle = camera * glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
  glm::vec4 next = camera * glm::vec4(1.0f, 0.0f, 0.0f, 1.0f);
  return (next.x / next.w - middle.x / middle.w) * viewport.z / 2.0f;
}

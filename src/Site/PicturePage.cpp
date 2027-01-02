#include "PicturePage.h"
#include "PictureFireball.h"
#include "PicturePainter.h"
#include "PictureText.h"
#include "PictureWalk.h"

#include <algorithm>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

std::weak_ptr<PictureWalk> PicturePage::walk;
std::weak_ptr<PicturePainter> PicturePage::painter;
std::weak_ptr<PictureText> PicturePage::text;
std::weak_ptr<PictureFireball> PicturePage::fireball;
double PicturePage::numbers[4096];

void PicturePage::tell(int _news, int _value)
{
#ifdef __EMSCRIPTEN__
  EM_ASM({ if (Module['pictureNews']) Module['pictureNews']($0, $1); }, _news, _value);
#endif
}

void PicturePage::writeView(PictureWalk::View _view, glm::dvec3 _hole)
{
  double values[14] = { _view.wa.x, _view.wa.y, _view.pa.x, _view.pa.y, _view.dc.x, _view.dc.y, _view.al.x, _view.al.y, _view.pass.x, _view.pass.y, (double)_view.base, _hole.x, _hole.y, _hole.z };
  std::copy(values, values + 14, numbers);
}

void PicturePage::writePlace(PictureWalk::Place _place)
{
  double values[5] = { (double)_place.room, _place.w.x, _place.w.y, _place.d.x, _place.d.y };
  std::copy(values, values + 5, numbers);
}

void PicturePage::writeRectangle(glm::dvec4 _rectangle, int _index)
{
  for (int i = 0; i < 4; i++)
  {
    numbers[_index * 4 + i] = _rectangle[i];
  }
}

#ifdef __EMSCRIPTEN__
extern "C"
{
  //Where the page finds the lists that the functions below fill
  EMSCRIPTEN_KEEPALIVE double* pictureNumbers()
  {
    return PicturePage::numbers;
  }

  EMSCRIPTEN_KEEPALIVE double* pictureState()
  {
    return (double*)PicturePage::walk.lock()->getState();
  }

  //Ask until it says 1, and load after that. Without it loading works too, but the page stands still
  EMSCRIPTEN_KEEPALIVE int picturePrepare()
  {
    return PicturePage::painter.lock()->prepareShaders();
  }

  EMSCRIPTEN_KEEPALIVE int pictureLoad()
  {
    return PicturePage::painter.lock()->loadShaders();
  }

  //The same two steps for the fireball, any time before the first one is needed
  EMSCRIPTEN_KEEPALIVE int picturePrepareBall()
  {
    return PicturePage::painter.lock()->prepareBall();
  }

  EMSCRIPTEN_KEEPALIVE int pictureLoadBall()
  {
    bool hasBall = PicturePage::painter.lock()->loadBall();
    PicturePage::fireball.lock()->setIsReady(hasBall);
    return hasBall;
  }

  EMSCRIPTEN_KEEPALIVE void pictureBake()
  {
    PicturePage::painter.lock()->bake();
  }

  EMSCRIPTEN_KEEPALIVE void pictureWarm(int _room)
  {
    PicturePage::painter.lock()->warm(_room);
  }

  //The loop goes on turning while you're in the terminal
  EMSCRIPTEN_KEEPALIVE unsigned char* pictureTones(int _width, int _height, double _seconds)
  {
    PicturePage::walk.lock()->turn(_seconds);
    return PicturePage::painter.lock()->getTones(_width, _height, _seconds > 0.0);
  }

  //How much there is time for in one frame, see PicturePainter::setEffort
  EMSCRIPTEN_KEEPALIVE void pictureEffort(float _quality, int _flameParts, int _isWeak)
  {
    PicturePage::painter.lock()->setEffort(_quality, _flameParts, _isWeak);
  }

  EMSCRIPTEN_KEEPALIVE float pictureQuality()
  {
    return PicturePage::painter.lock()->getQuality();
  }

  EMSCRIPTEN_KEEPALIVE float pictureScale()
  {
    return PicturePage::painter.lock()->getScale();
  }

  //Where the picture turns into text, from 0 on the left to 1 on the right
  EMSCRIPTEN_KEEPALIVE void pictureText(float _start)
  {
    PicturePage::text.lock()->setStart(_start);
  }

  EMSCRIPTEN_KEEPALIVE void pictureCalm(int _isCalm)
  {
    PicturePage::walk.lock()->setIsCalm(_isCalm);
    PicturePage::fireball.lock()->setIsCalm(_isCalm);
    PicturePage::painter.lock()->setIsCalm(_isCalm);
  }

  EMSCRIPTEN_KEEPALIVE void pictureWake(int _hasSlept)
  {
    PicturePage::walk.lock()->wake(_hasSlept);
  }

  //A ball of fire in your hand, or none. Returns 1 if there is one now
  EMSCRIPTEN_KEEPALIVE int pictureArm(int _isOn)
  {
    if (_isOn)
    {
      return PicturePage::fireball.lock()->arm();
    }
    if (PicturePage::fireball.lock()->getPhase() == PictureFireball::HELD)
    {
      PicturePage::fireball.lock()->end();
    }
    return 0;
  }

  EMSCRIPTEN_KEEPALIVE void pictureAim(double _x, double _y)
  {
    PicturePage::fireball.lock()->aim(glm::dvec2(_x, _y));
  }

  EMSCRIPTEN_KEEPALIVE int pictureThrow()
  {
    return PicturePage::fireball.lock()->launch();
  }

  //Whatever it is doing, there is no ball any more
  EMSCRIPTEN_KEEPALIVE void pictureEndBall()
  {
    PicturePage::fireball.lock()->end();
  }

  EMSCRIPTEN_KEEPALIVE int pictureArmed()
  {
    return PicturePage::fireball.lock()->getIsArmed();
  }

  //What the ball is doing, as in PictureFireball::Phase. Writes its room, place, movement, size, light, the time since it
  //burst, and the gap in the text: where on the page, how big and how hot
  EMSCRIPTEN_KEEPALIVE int pictureBall()
  {
    std::shared_ptr<PictureFireball> ball = PicturePage::fireball.lock();
    glm::vec3 at = ball->getPosition();
    glm::vec3 move = ball->getMove();
    glm::dvec2 page = ball->getPlace();
    double values[14] = { (double)ball->getRoom(), at.x, at.y, at.z, move.x, move.y, move.z, ball->getSize(), ball->getLight(), ball->getBurst(), page.x, page.y, ball->getGap(), ball->getHeat() };
    std::copy(values, values + 14, PicturePage::numbers);
    return ball->getPhase();
  }

  //The boxes of a room, to check them against the drawing: middle and half the size of each. Returns how many
  EMSCRIPTEN_KEEPALIVE int pictureBoxes(int _room)
  {
    int i = 0;
    for (PictureRooms::Box box : PicturePage::fireball.lock()->getBoxes(_room))
    {
      double values[6] = { box.center.x, box.center.y, box.center.z, box.half.x, box.half.y, box.half.z };
      std::copy(values, values + 6, PicturePage::numbers + 6 * i);
      i++;
    }
    return i;
  }

  //The loop starts again to show another desktop, and nothing else has changed
  EMSCRIPTEN_KEEPALIVE void pictureSlept()
  {
    PicturePage::walk.lock()->setHasSlept(true);
  }

  EMSCRIPTEN_KEEPALIVE int pictureDeskChanged()
  {
    return PicturePage::painter.lock()->changeDesk();
  }

  //Takes the pictures from the page's pictureHands, in eight parts from 0 on, one for each frame
  EMSCRIPTEN_KEEPALIVE void pictureLoadHandPart(int _part)
  {
    PicturePage::painter.lock()->loadHandPart(_part);
  }

  //After all of those. The box and the lens are in the numbers, four of each.
  //Returns 1 if the picture has to be drawn again
  EMSCRIPTEN_KEEPALIVE int pictureLoadHands()
  {
    double* n = PicturePage::numbers;
    return PicturePage::painter.lock()->loadHands(glm::vec4(n[0], n[1], n[2], n[3]), glm::vec4(n[4], n[5], n[6], n[7]));
  }

  EMSCRIPTEN_KEEPALIVE void pictureLayout(double _width, double _height, double _x, double _y, double _plateWidth, double _plateHeight)
  {
    PicturePage::walk.lock()->setLayout(glm::dvec2(_width, _height), glm::dvec4(_x, _y, _plateWidth, _plateHeight));
  }

  EMSCRIPTEN_KEEPALIVE void pictureShow(int _mode, int _room)
  {
    PicturePage::walk.lock()->show(_mode, _room);
  }

  EMSCRIPTEN_KEEPALIVE void pictureLook(double _x, double _y)
  {
    PicturePage::walk.lock()->look(_x, _y);
  }

  EMSCRIPTEN_KEEPALIVE void pictureHover(int _room, double _amount)
  {
    PicturePage::walk.lock()->hover(_room, _amount);
  }

  EMSCRIPTEN_KEEPALIVE int pictureDive(double _x, double _y)
  {
    return PicturePage::walk.lock()->dive(glm::dvec2(_x, _y));
  }

  EMSCRIPTEN_KEEPALIVE void pictureRise(double _x, double _y)
  {
    PicturePage::walk.lock()->rise(glm::dvec2(_x, _y));
  }

  EMSCRIPTEN_KEEPALIVE void pictureWalk(double _rooms)
  {
    PicturePage::walk.lock()->walk(_rooms);
  }

  EMSCRIPTEN_KEEPALIVE void picturePush(double _distance)
  {
    PicturePage::walk.lock()->push(_distance);
  }

  EMSCRIPTEN_KEEPALIVE void pictureRest(double _direction)
  {
    PicturePage::walk.lock()->rest(_direction);
  }

  EMSCRIPTEN_KEEPALIVE void pictureIris(double _to, double _seconds)
  {
    PicturePage::walk.lock()->moveIris(_to, _seconds);
  }

  EMSCRIPTEN_KEEPALIVE int pictureZoom(double _to)
  {
    return PicturePage::walk.lock()->moveZoom(_to);
  }

  //The things in the gym are numbered as in PictureThings::Name
  EMSCRIPTEN_KEEPALIVE int pictureGoTo(int _name, double _to)
  {
    return PicturePage::walk.lock()->moveToThing(_name, _to);
  }

  EMSCRIPTEN_KEEPALIVE int pictureThing(double _x, double _y)
  {
    std::shared_ptr<PictureWalk> walk = PicturePage::walk.lock();
    if (!walk->getIsAtMonitor(0))
    {
      return walk->findThing(glm::dvec2(_x, _y));
    }

    //In the control room it's the monitor on the right. On a tall screen that can go on behind the edge of the room
    PictureWalk::Place place;
    if (walk->at(glm::dvec2(_x, _y), place) < 2 || place.level < 0)
    {
      return -1;
    }
    std::vector<glm::dvec2> corners = PicturePage::painter.lock()->getEngine(0);
    for (int i = 0; i < 4; i++)
    {
      glm::dvec2 from = corners.at(i);
      glm::dvec2 side = corners.at((i + 1) % 4) - from;
      if (side.x * (_y - from.y) - side.y * (_x - from.x) < 0.0)
      {
        return -1;
      }
    }
    return PictureThings::ENGINE;
  }

  //Left, top, width and height of each on the page, or nothing when you aren't in the gym
  EMSCRIPTEN_KEEPALIVE int pictureThings()
  {
    if (!PicturePage::walk.lock()->getIsAtThings())
    {
      return 0;
    }
    for (int i = 0; i < PictureThings::COUNT; i++)
    {
      PicturePage::writeRectangle(PicturePage::walk.lock()->getThing(i), i);
    }
    return PictureThings::COUNT;
  }

  EMSCRIPTEN_KEEPALIVE void pictureFilmFrame(int _name)
  {
    PicturePage::writeRectangle(PicturePage::walk.lock()->getFilm(_name), 0);
  }

  EMSCRIPTEN_KEEPALIVE void pictureHighlight(int _name)
  {
    PicturePage::walk.lock()->highlight(_name);
  }

  //Four corners, or nothing when the control room isn't what you're standing in. 0 is my desktop, 1 the engine
  EMSCRIPTEN_KEEPALIVE int pictureMonitor(int _which)
  {
    if (!PicturePage::walk.lock()->getIsAtMonitor(0))
    {
      return 0;
    }
    std::vector<glm::dvec2> corners = PicturePage::walk.lock()->getMonitor(0);
    if (_which == 1)
    {
      corners = PicturePage::painter.lock()->getEngine(0);
    }
    int i = 0;
    for (glm::dvec2 corner : corners)
    {
      PicturePage::numbers[i++] = corner.x;
      PicturePage::numbers[i++] = corner.y;
    }
    return 1;
  }

  //The page has another canvas or picture for the engine's monitor in its pictureEngine
  EMSCRIPTEN_KEEPALIVE void pictureShowEngine()
  {
    PicturePage::painter.lock()->showEngine();
  }

  EMSCRIPTEN_KEEPALIVE int pictureEngineChanged()
  {
    return PicturePage::painter.lock()->changeEngine();
  }

  //What is under a point on the page: its kind, and a place in the numbers
  EMSCRIPTEN_KEEPALIVE int pictureAt(double _x, double _y)
  {
    PictureWalk::Place place;
    int kind = PicturePage::walk.lock()->at(glm::dvec2(_x, _y), place);
    PicturePage::writePlace(place);
    return kind;
  }

  EMSCRIPTEN_KEEPALIVE void pictureView()
  {
    PicturePage::writeView(PicturePage::walk.lock()->getView(), PicturePage::walk.lock()->getHole());
  }

  //Takes a view, as pictureView writes it
  EMSCRIPTEN_KEEPALIVE void pictureLocate(double _x, double _y)
  {
    double* n = PicturePage::numbers;
    PictureWalk::View view;
    view.wa = glm::dvec2(n[0], n[1]);
    view.pa = glm::dvec2(n[2], n[3]);
    view.dc = glm::dvec2(n[4], n[5]);
    view.al = glm::dvec2(n[6], n[7]);
    view.base = (int)n[10];
    PicturePage::writePlace(PicturePage::walk.lock()->locate(view, glm::dvec2(_x, _y)));
  }

  EMSCRIPTEN_KEEPALIVE void picturePlanDive(double _x, double _y)
  {
    PictureWalk::Dive dive = PicturePage::walk.lock()->planDive(glm::dvec2(_x, _y));
    double values[13] = { (double)dive.room, dive.wa.x, dive.wa.y, dive.p0.x, dive.p0.y, dive.p1.x, dive.p1.y, dive.l0.x, dive.l0.y, dive.l1, dive.lm, dive.pass, 0.0 };
    std::copy(values, values + 13, PicturePage::numbers);
  }

  //Takes a dive, as picturePlanDive writes it, and writes a view
  EMSCRIPTEN_KEEPALIVE void pictureDiving(double _t)
  {
    double* n = PicturePage::numbers;
    PictureWalk::Dive dive;
    dive.room = (int)n[0];
    dive.wa = glm::dvec2(n[1], n[2]);
    dive.p0 = glm::dvec2(n[3], n[4]);
    dive.p1 = glm::dvec2(n[5], n[6]);
    dive.l0 = glm::dvec2(n[7], n[8]);
    dive.l1 = n[9];
    dive.lm = n[10];
    dive.pass = n[11];
    PicturePage::writeView(PicturePage::walk.lock()->getDivingView(dive, _t), PicturePage::walk.lock()->getDivingHole(dive, _t));
  }

  EMSCRIPTEN_KEEPALIVE double pictureDiveTime()
  {
    return PicturePage::walk.lock()->getDive().t;
  }

  //Takes where the tags were, x, y and whether there was one, and after those a byte for every cell that no tag may be in.
  //Writes the new places over the old ones
  EMSCRIPTEN_KEEPALIVE void pictureSpots(int _columns, int _rows)
  {
    std::vector<glm::dvec3> spots;
    for (int i = 0; i < PictureWalk::ROOMS; i++)
    {
      spots.push_back(glm::dvec3(PicturePage::numbers[i * 3], PicturePage::numbers[i * 3 + 1], PicturePage::numbers[i * 3 + 2]));
    }
    const unsigned char* mask = (const unsigned char*)(PicturePage::numbers + PictureWalk::ROOMS * 3);
    spots = PicturePage::walk.lock()->findSpots(spots, mask, _columns, _rows);
    for (int i = 0; i < PictureWalk::ROOMS; i++)
    {
      PicturePage::numbers[i * 3] = spots.at(i).x;
      PicturePage::numbers[i * 3 + 1] = spots.at(i).y;
      PicturePage::numbers[i * 3 + 2] = spots.at(i).z;
    }
  }
}
#endif

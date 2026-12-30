#include "Mouse.h"
#include <SDL2/SDL.h>
#include <iostream>
namespace olivera 
{

  bool Mouse::getMouseState()
  {
    return isMouseMoving;
  }

  void Mouse::setMouseState(bool _mouseMotion)
  {
    isMouseMoving = _mouseMotion;
  }
  int Mouse::getXCoordinate()
  {
    return xCoord;
  }
  int Mouse::getYCoordinate()
  {
    return yCoord;
  }
  float Mouse::getXMotion()
  {
    return xMotion;
  }
  float Mouse::getYMotion()
  {
    return yMotion;
  }
  void Mouse::setXMotion(int _xRelMotion)
  {
    xMotion = _xRelMotion;
  }
  void Mouse::setYMotion(int _yRelMotion)
  {
    yMotion = _yRelMotion;
  }
  void Mouse::addScroll(float _scroll, float _sideScroll)
  {
    scroll += _scroll;
    sideScroll += _sideScroll;
  }
  float Mouse::takeSideScroll()
  {
    float turned = sideScroll;
    sideScroll = 0.0f;
    return turned;
  }
  float Mouse::takeScroll()
  {
    float turned = scroll;
    scroll = 0.0f;
    return turned;
  }
  void Mouse::tick(int _xRelMotion, int _yRelMotion )
  {
    SDL_GetMouseState(&xCoord, &yCoord);
    setXMotion(_xRelMotion);
    setYMotion(_yRelMotion);
    setMouseState(true);
    
  }

}
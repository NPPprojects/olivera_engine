#ifndef PICTUREROOMS_H
#define PICTUREROOMS_H

#include "PictureOrder.h"

#include <olivera/olivera.h>

#include <memory>
#include <vector>

//What a ball can hit in the six rooms. The shapes themselves are drawn by picture.frag, these are boxes around them:
//if something moves there, move it here too. Every box is an entity with a Collision, and there are only as many as the
//fullest room needs: they go to whichever room the ball is in.
//
//Metres, x from the middle, y from the floor, z from the far wall towards the viewer
class PictureRooms
{

public:
  struct Box
  {
    glm::vec3 center = glm::vec3(0.0f);
    glm::vec3 half = glm::vec3(0.0f);
  };

  PictureRooms(std::shared_ptr<olivera::Core> _core);

  //Put the boxes where they are in this room. -1 is no room at all
  void enter(int _room);

  //Where a ball first touches something on its way, or how far it gets if it touches nothing: 1 is the end
  double findHit(int _room, glm::dvec3 _from, glm::dvec3 _to, double _radius);

  //The same with only the furniture, without walls, floor and ceiling
  double findThing(int _room, glm::dvec3 _from, glm::dvec3 _to, double _radius);

  std::vector<Box> getBoxes(int _room);

  static const int ROOMS = PictureOrder::COUNT;

private:
  void addBox(int _room, glm::vec3 _center, glm::vec3 _half);

  //On both sides of the center, along x
  void addPair(int _room, glm::vec3 _center, float _distance, glm::vec3 _half);

  //Round things get a few boxes that stay inside of them, but reach their edge
  void addDisc(int _room, glm::vec3 _center, float _radius, float _halfHeight);

  //Standing up and turned around y, as rot(_angle) in the shader does it, in slices
  void addPanel(int _room, glm::vec3 _center, glm::vec3 _half, float _angle, int _slices);

  //The library's stairs and wooden figures, whichever way is up for them. Without a rail on the far end of the axis
  //across if it's open
  void addFlight(int _room, glm::vec3 _start, glm::vec3 _along, glm::vec3 _up, int _steps, float _halfWidth, bool _isOpen);

  void addReader(int _room, glm::vec3 _feet, glm::vec3 _up, glm::vec3 _ahead);

  void addWalls();

  void addGallery(int _room);

  void addGym(int _room);

  void addWorkshop(int _room);

  void addWork(int _room);

  void addControl(int _room);

  void addJourney(int _room);

  double findIn(const std::vector<Box> &_boxes, glm::dvec3 _from, glm::dvec3 _to, double _radius);

  void place(int _index, Box _box);

  std::vector<Box> walls;
  std::vector<std::vector<Box>> things;
  std::vector<std::weak_ptr<olivera::Entity>> entities;
  int current;
};

#endif

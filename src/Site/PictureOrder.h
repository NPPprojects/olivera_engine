#ifndef PICTUREORDER_H
#define PICTUREORDER_H

//The rooms, in the order in which they hang inside each other. The last one has the first on its wall.
//The same order is at the top of picture.frag, and in src/rooms.js of the website
class PictureOrder
{

public:
  enum Room
  {
    LIBRARY,
    GYM,
    WORKSHOP,
    WORK,
    CONTROL,
    JOURNEY,
    COUNT
  };
};

#endif

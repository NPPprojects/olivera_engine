#include <SDL2/SDL.h>

namespace olivera
{
/****************************************************
 @brief Class to keep track and record mouse events

*****************************************************/
  class Mouse 
  {
  public:

    /*******************************
    @brief Setter for isMouseMoving.

    ********************************/
      void setMouseState(bool _mouseMotion);
    /**************************************
    @brief Getter for X coordinate of the 
    mouse on the window.

    ***************************************/
      int getXCoordinate();

    /*******************************
    @brief Getter for isMouseMoving

    ********************************/
      bool getMouseState();

    /**************************************
    @brief Getter for Y coordinate of the
    mouse on the window.

    ***************************************/
      int getYCoordinate();

    /**************************************
    @brief Getter for mouses x coordinate
    relative motion

    @return X relative motion
    ***************************************/
      float getXMotion();

    /**************************************
    @brief Getter for mouses x coordinate
    relative motion

    @return Y relative motion
    ***************************************/
      float getYMotion();

    /**************************************
    @brief Setter for mouses x coordinate
    relative motion

    ***************************************/
      void setXMotion(int _xRelMotion);

    /**************************************
    @brief Setter for mouses x coordinate
    relative motion

    ***************************************/
      void setYMotion(int _yRelMotion);
                                                                  
    /**************************************************************
    @brief Set up mouse tracking every tick                       
                                                                  
    *Every tick, set the current mouse X and Y coordinates        
    based on where the mouse is on the window and set any relative
    X or Y motion event, when it's occuring.                      
                                                                  
    ***************************************************************/
      void tick(int _xRelMotion, int _yRelMotion);

    /*****************************************************
    @brief Add to how far the wheel turned in this frame

    @param float turn, positive is away from the user
    @param float turn sideways, positive is to the right

    ******************************************************/
      void addScroll(float _scroll, float _sideScroll);

    /*************************************************
    @brief Getter for how far the wheel turned since
    the last call

    @return scroll

    **************************************************/
      float takeScroll();

    /*****************************************************
    @brief Getter for how far the wheel turned sideways
    since the last call

    @return sideScroll

    ******************************************************/
      float takeSideScroll();

  private:
  /*************************************************************************************************/
   
    int xCoord;                                                     //!<Mouse X Coordinates on window
    int yCoord;                                                     //!<Mouse Y Coordinates on window
                                                             
    float xMotion;                                                        //!<Mouse x relative motion
    float yMotion;                                                        //!<Mouse x relative motion

    float scroll = 0.0f;                                   //!<Wheel turn that nobody has used yet

    float sideScroll = 0.0f;                      //!<Sideways wheel turn that nobody has used yet

    bool isMouseMoving;               //Mouse boolean, event

  /*************************************************************************************************/
  };

}
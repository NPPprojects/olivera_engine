#include "Component.h"

namespace olivera
{
/*************************************
 @brief Calcuate and store delta time.

**************************************/
  class Environment 
  {
    public:
    
      /****************************
      @brief Getter for DeltaTime

      @return DeltaTime as a float
      *****************************/
      float getDeltaTime();

      /**********************************************
      @brief Initialise lastTime to the time now in seconds
      and sets the ideal framerate.

      ***********************************************/
        void initialise();

      /***********************************
      @brief sets deltaTime every tick 
    
      ************************************/
        void tick();

    private:
    /************************************************************************************************************/

      /*****************************************************
      @brief Getter for the time, which has no fixed start

      @return double seconds

      ******************************************************/
        static double getSeconds();

      float deltaTime;                //!<Time value that would be equal to make movement the same on any system
      double lastTime;                                                         //!<When the last tick was, in seconds
      float idealTime;                                                 //!<Ideal frame rate set on initilisation

    /************************************************************************************************************/
  };

}
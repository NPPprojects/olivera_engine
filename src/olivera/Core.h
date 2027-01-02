#include "Entity.h"

#include <SDL2/SDL.h>

#include <AL/al.h>

#include <glm/glm.hpp>

#include <functional>
#include <list>
#include <memory>
#include <vector>


namespace olivera
{
  class Mouse;

  class Keyboard;

  class Environment;

  class ShaderProgram;

  class CameraContext;

  class PostProcessing;

  class ResourceManager;

  class ShadowsFBO;

  /**********************************************
  @brief Engine is contained within this class
  
  ***********************************************/
  class Core
  {
    public:

      /**********************************************************
      @brief Initialisation function that will add all entities
      to the tick rate and display them.                       
                                                             
      @param int WindowWidth                                   
      @param int WindowHeight                                  
                                                             
      @return the core set up                                  
      ***********************************************************/
        static std::shared_ptr<Core> initialise(int _windowWidth, int _windowHeight);
    
      /*******************************************
      @brief Adds an entity to the entity vector.

      @return pointer to the entity.

      ********************************************/
        std::shared_ptr<Entity> addEntity();    
    
      /******************************************************
      @brief Get Entities with a specific component attached.
                                                           
      *******************************************************/
        template<typename T>
        void GetEntities(std::vector<std::shared_ptr<Entity>>& _entities)
        {
          for (auto it : entities)
          {
            bool found = (it)->checkForComponent<T>();

            if (found)
            {
              _entities.push_back((it));
            }
          }
        }

      /******************************************************
        @brief Get the Keyboard object in core.
     
        *Contains methods for accessing the current keys that
        are pressed or held.

        @return weak pointer to the keyboard object in core.

      *******************************************************/
        std::shared_ptr<Keyboard> getKeyboard(); 

      /*******************************************************
      @brief Get the Environment object in core.

      *Contains methods for accessing and modifying deltaTime

      @return weak pointer to the environment object in core.
      ********************************************************/
        std::shared_ptr<Environment> getEnvironment();  

      /**************************************************
      @brief Get access to the camera list in core.

      @return weak pointer to the cameraList in core.
      ***************************************************/
        std::shared_ptr<CameraContext> getCameraList();  

      /******************************************
      @brief Get the list of current resources.
    
      @return a weak pointer to a resource list 
      in core.

      *******************************************/
	      std::shared_ptr<ResourceManager> getResources(); 
    

      /***********************************
      @brief Get access to mouse object.

      @return mouse object inside core.

      ************************************/
        std::shared_ptr<Mouse> getMouse();     
    
      /*****************************************************************************************
      @brief Core while loop.

      *Record mouse and keyboard inputs and sends them to their respective objects.
      All entites go through their tick functions, and then through their dispay functions. 
      A viewport is set up using the user inputed window width and height. 
      Further viewports are created for user defined cameras.
      The window closes when the loop stops.

      ******************************************************************************************/
        void start();
    
      /******************************************************************
      @brief Something that has to be done before the first frame

      *In a browser a little of it is done in every frame, so that the
      page goes on meanwhile. They are done in the order they came, and
      then the entities tick and display for the first time.
      When they begin, the page finds isPreparing in the Module, and
      they call its prepared at the end

      @param std::function<bool()> part, which returns true when it's
      finished and is called again in the next frame until then

      *******************************************************************/
        void prepare(std::function<bool()> _part);

      /******************************************************************
      @brief Wait for all the shader programs there are by then, before
      the next part, and ask for their uniforms. Without this the first
      frame waits for them

      *******************************************************************/
        void prepareShaders();

      /******************************************************************
      @brief What is prepared after this begins with a new frame, for a
      part that takes most of one by itself

      *******************************************************************/
        void prepareNewFrame();

      /******************************************************************
      @brief How much time there is from now on, for getHasTime

      @param float seconds

      *******************************************************************/
        void giveTime(float _seconds);

      /******************************************************************
      @brief Is there time left in this frame? A part that takes long asks
      after every piece of it, and goes on in the next frame if there isn't

      *******************************************************************/
        bool getHasTime();

      /******************************************************************
      @brief How long one frame is on this screen

      @return float seconds

      *******************************************************************/
        float getFrameTime();

      /****************************
      @brief Stops the main loop.
    
      *****************************/
       void stop();
    
      /****************************************************
      @brief Use the whole window, whatever its size is now

      *Without it the picture keeps the size the game asked
      for, with black bars around it

      *****************************************************/
        void fillWindow();

      /*****************************************************************
      @brief Get the part of the window that the picture takes up

      *All of it, unless the window has another shape than the game
      asked for

      @return x, y, width and height, in pixels of the window

      ******************************************************************/
        glm::vec4 getPictureArea();

      /*****************************************************************
      @brief Get how many pixels of the window fit in one of the screen

      @return 1, or up to 2 in a browser on a sharp screen

      ******************************************************************/
        float getPixelRatio();

      /***********************************************
      @brief Get the screen width the game asked for.

      @return screenWidth

      ************************************************/
        int getScreenWidth();

      /************************************************
      @brief Get the screen height the game asked for.

      @return screenHeight

      *************************************************/
        int getScreenHeight();

      /******************************************
      @brief Get the Shadow FrameBuffer

      @return ShadowFBO

      *******************************************/
        std::shared_ptr<ShadowsFBO> getShadowFBO();

      /***********************************
      @brief Load an image before loading 
      objects to the screen
      
      @param const char* texture path

      ************************************/
        void loadingScreen(const char* _texturePath);

    private:
    /************************************************************************************************************************/

      /**********************************************
      @brief Handle the input and draw a single frame

      ***********************************************/
        void frame();

      /*****************************************************************
      @brief Go on with what has to be done before the first frame

      @param float seconds after which to stop, and do the rest later

      ******************************************************************/
        void prepareStep(float _seconds);

#ifdef __EMSCRIPTEN__
      /***********************************************
      @brief Called by the browser to draw every frame

      *The page can have a frameStart in the Module, which leaves out
      this frame when it returns false, and a frameDrawn after it

      @param void* core

      ************************************************/
        static void browserFrame(void* _core);
#endif
    
      SDL_Window *window;                                                                                  //!<Window context


    
    
      std::list<std::function<bool()>> preparations;                                               //!<What is left to do before the first frame
      Uint64 timeBegin = 0;                                                                        //!<When the last time was given
      float timeGiven = 0.0f;                                                                      //!<How much it was, in seconds
      std::vector<std::shared_ptr<Entity>> entities;                                               //!<Vector of all entities
    
    
      std::weak_ptr<Core> self;                                                             //!<Weak pointer to self refrence 
    
      std::shared_ptr<CameraContext> cameraContext;                                                         //!<Store Cameras
      std::shared_ptr<ResourceManager> resources;                                                     //!<Store all Resources 
      std::shared_ptr<Environment> environment;                                                  //!<Store environment object 
      std::shared_ptr<Keyboard> keyboard;                                                          //!<Stores keyboard inputs
      std::shared_ptr<Mouse> mouse;                                                                  //!< Stores Mouse Inputs
      
      std::shared_ptr<ShadowsFBO> shadowFBO;                                                        //Framebuffer for Shadows

      int windowWidth;                                             //!< Width the game asked for, the window can have another
      int windowHeight;                                           //!< Height the game asked for, the window can have another
    
      bool running;                                                                              //</If true main loop starts
    
    /************************************************************************************************************************/
  };
}

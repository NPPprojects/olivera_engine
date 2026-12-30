#include <memory>
#include "Component.h"


namespace olivera
{
  class Core;

  class ShaderProgram;
 
  class VertexArray;

  class CurrentCamera;
  
  /***********************************************************************
  @brief Post-Processing enabled by creating a 2D texture and outpitting 
  everything in the scene to it. enabling the user to add custom 
  Shader Programs for different post Processing effects.

  ************************************************************************/
  class PostProcessing
  {
    public:

    /*************************************************************************
    @brief Constructor for framebuffer that will be used for post-processing.

    @param std::shared_ptr<Core> core 
    @param std::string shader resource
    @param std::string mesh resource
    @param int width of window
    @param int height of window

    **************************************************************************/
      PostProcessing(std::shared_ptr<Core> _core, const char* _shader, const char* _mesh, int _width, int _height);

 

    /**********************************************************
    @brief Assigns FBO, and all other needed configurations

    ***********************************************************/
      void FrameBufferConfiguration();

      /***********************************************************
      @brief Assigns FBO, and all other needed configurations for
      a depth map

      ************************************************************/
      void depthMapConfiguration();

      /****************************************************************
      @brief Give the framebuffer a size of its own, that the camera
      then draws its whole view into

      *Does nothing if it already has that size

      @param int width
      @param int height

      *****************************************************************/
      void resize(int _width, int _height);

      /*****************************************************************
      @brief Set the part of the framebuffer that the camera draws into

      ******************************************************************/
      void useViewport(int _windowWidth, int _windowHeight);

    /*********************
    @brief Getter for FBO
    **********************/
      int getFBO();
  
    /***********************************
    @brief bind framebuffer and draw it

    ************************************/
      void use();

    private:
    /**********************************************************************************************************************************/

      unsigned int FBO;                                                                                         //!<Frame Buffer Object
      unsigned int textureColorBuffer;                                                         //!<Texture color buffer for framebuffer
      unsigned int renderBuffer;                                                                               //!<Render buffer object


      int blurIntesity;                                                                        //!<Uniform values that i need to delete
      float exposure;
      float gamma;
      bool filter;

      bool hasOwnSize = false;                      //!<If true the camera's whole view goes in, whatever the window's size

      int width;                                                                                                //!<Width of Framebuffer
      int height;                                                                                              //!<Height of Framebuffer


      std::weak_ptr<VertexArray> rectangleMesh;                                                     //!<Weak pointer to framebuffer mesh
      std::weak_ptr<ShaderProgram> shader;                                                            //!<Weak pointer to shader program
      std::weak_ptr<Core> core;                                                                                 //!<Weak pointer to core

    /**********************************************************************************************************************************/
  };


}
#include <memory>
#include <vector>
#include "Component.h"


namespace olivera
{
  class Core;

  class ShaderProgram;
 
  class VertexArray;

  class CurrentCamera;

  class Texture;
  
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

      /*******************************************************************
      @brief Add a texture for the shader to use next to the picture

      *The picture is on texture unit 0, the first of these on unit 1

      @param std::shared_ptr<Texture> texture

      ********************************************************************/
      void addTexture(std::shared_ptr<Texture> _texture);

      /*******************************************************************
      @brief Draw only on top of what is there already

      *Where the window is still transparent it stays that way, so the
      effect follows the outline of what the other cameras have drawn

      @param bool isOnTop

      ********************************************************************/
      void setIsOnTop(bool _isOnTop);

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

      bool isOnTop = false;                                 //!<If true it keeps to where something is drawn already

      int width;                                                                                                //!<Width of Framebuffer
      int height;                                                                                              //!<Height of Framebuffer


      std::vector<std::weak_ptr<Texture>> textures;                                          //!<Textures that the shader uses next to the picture
      std::weak_ptr<VertexArray> rectangleMesh;                                                     //!<Weak pointer to framebuffer mesh
      std::weak_ptr<ShaderProgram> shader;                                                            //!<Weak pointer to shader program
      std::weak_ptr<Core> core;                                                                                 //!<Weak pointer to core

    /**********************************************************************************************************************************/
  };


}
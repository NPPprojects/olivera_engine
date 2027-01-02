
#include <glm/gtc/matrix_transform.hpp>
#include <string>
#include <vector>

#include "Component.h"
namespace olivera
{
  /******************************************************************
  @brief Class to handle generating a DepthMap to create shadows

  *******************************************************************/
  class ShadowsFBO
  {
    public:

      /*****************************************************
      @brief Call OpenGL Methods to configure Framebuffer
      that will be used to create a depthMap.
      
      ******************************************************/
      void configureFBO();

      /******************************************************************
      @brief Assign shadowCubemap transformations using light positions

      *******************************************************************/
      void createCubemapTransformationMatrices(glm::vec3 _lightPos);

      /*****************************************************
      @brief Bind FBO, using shadow Resutiolon, and then 
      assign uniform values for shadow Matracies
      
      ******************************************************/
      void bindFBO(std::shared_ptr<ResourceManager> _resourceManager, std::string _shader);

      /****************************************************************
      @brief Draw into a single face of the cubemap

      *Browsers have no geometry shaders, so there the faces are drawn
      one after the other

      @param unsigned int face, from 0 to 5

      *****************************************************************/
        void bindFace(unsigned int _face);

      /****************************************************************
      @brief Setter for whether the shadows are still those of an
      earlier frame. Nobody has to draw them then

      @param bool false unless this is called

      *****************************************************************/
        void setIsKept(bool _isKept);

      /****************************************************************
      @brief Getter for whether nobody has to draw the shadows

      @return bool

      *****************************************************************/
        bool getIsKept();

      /*************************************************
      @brief Getter for the transformation of a face

      @param unsigned int face, from 0 to 5

      @return matrix from world to the face's clip space

      **************************************************/
        glm::mat4 getShadowTransform(unsigned int _face);

      /****************************
      @brief Getter for near plane

      @return nearPlane

      *****************************/
       float getNearPlane();

      /****************************
      @brief Getter for far plane
                                 
      @return farPlane           

      *****************************/
        float getFarPlane();

      /********************************
      @brief Getter for Depth Cubemap
     
      @return depthCubemap
     
      *********************************/
        int getDepthCubemap();


    private:
      /********************************************************************************************************************/
     
      const unsigned int resolution = 2048;                                                         //</ Shadows Resolution

      unsigned int depthCubemap = 0;                                                           //</ Texture CubeMap for Shadows
      unsigned int FBO = 0;                                                                             //</ Framebuffer Object
      bool isKept = false;                                                       //</ The shadows of an earlier frame still do

      const float farPlane = 100.f;                                                              //</ Far plane for shadows
      const float nearPlane = 0.1f;                                                             //</ Near plane for shadpws

      std::vector<glm::mat4> shadowTransforms;                                    //</Vector to hold shadow Transformations

      /********************************************************************************************************************/

  };



}


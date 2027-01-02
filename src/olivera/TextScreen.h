#ifndef OLIVERA_TEXTSCREEN_H
#define OLIVERA_TEXTSCREEN_H

#include "Component.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>

namespace olivera
{
  class CurrentCamera;

  class ShaderProgram;

  /*******************************************************************************
  @brief Component derived class for post-processing that turns everything a camera
  sees into text

  *Works on any scene. The camera needs a framebuffer with the text screen shader,
  and draws its whole view into it at a few pixels per character

  *It can share the window with another camera that looks the same way. The text
  then starts at the divider, and both halves line up as one picture

  ********************************************************************************/
  class TextScreen : public Component
  {
    public:

      /****************************************************************************
      @brief Initialise with the camera to turn into text

      @param std::shared_ptr<CurrentCamera> camera that already has a framebuffer
      @param std::string name of the shader that the framebuffer uses
      @param std::string name of the texture with the characters

      *****************************************************************************/
        void onInitialise(std::shared_ptr<CurrentCamera> _camera, std::string _shader, std::string _characters);

      /***************************************************************
      @brief Fit the framebuffer and the viewport to the window every
      tick, and set the uniforms

      ****************************************************************/
        void onTick();

      /*********************************************************************
      @brief Setter for the size of a character

      @param glm::vec2 width and height, in pixels before the pixel ratio

      **********************************************************************/
        void setCharacterSize(glm::vec2 _characterSize);

      /*******************************************************
      @brief Setter for the colors, each from 0 to 1

      @param glm::vec3 background
      @param glm::vec3 characters in the darkest parts
      @param glm::vec3 characters in the lightest parts
      @param glm::vec3 characters that run along an edge

      ********************************************************/
        void setColors(glm::vec3 _background, glm::vec3 _dark, glm::vec3 _light, glm::vec3 _edge);

      /******************************************************************
      @brief Getter for where the text starts

      @return 0 is the left of the window, 1 is the right and hides it

      *******************************************************************/
        float getDivider();

      /****************************************
      @brief Setter for where the text starts

      @param float from 0 to 1

      *****************************************/
        void setDivider(float _divider);

      /**********************************************************************
      @brief Setter for the camera that shows left of the divider. Both then
      only draw what is on their side

      @param std::shared_ptr<CurrentCamera> camera without a framebuffer

      ***********************************************************************/
        void setNeighbour(std::shared_ptr<CurrentCamera> _neighbour);

      /**********************************************************************
      @brief Setter for the part of the window that can turn into text

      *The whole window, unless this is called

      @param glm::vec4 left, bottom, width and height, each from 0 to 1

      ***********************************************************************/
        void setArea(glm::vec4 _area);

      /***********************************************************************
      @brief Setter for how much of its own color a colorful place keeps

      *Gray places always get the colors from setColors

      @param float from 0, the same colors everywhere, to 1

      ************************************************************************/
        void setTint(float _tint);

      /***********************************************************************
      @brief Setter for a gap in the text, where characters are missing and
      the other camera shows

      @param glm::vec2 middle in the window, from 0 to 1, from the bottom left
      @param float radius in pixels before the pixel ratio, 0 for no gap
      @param float heat of the characters around it, from 0 to 1

      ************************************************************************/
        void setGap(glm::vec2 _middle, float _radius, float _heat);

    private:
    /****************************************************************************************************/

      std::weak_ptr<Core> core;                                                 //!< Weak pointer to core
      std::shared_ptr<CurrentCamera> camera;                             //!< Camera that turns into text
      std::shared_ptr<CurrentCamera> neighbour;                 //!< Camera that shows left of the divider
      std::weak_ptr<ShaderProgram> shader;                                    //!< Weak pointer to shader

      glm::vec2 characterSize;                              //!< Size of a character before the pixel ratio

      glm::vec3 background;                                               //!< Color behind the characters
      glm::vec3 dark;                                               //!< Color of the darkest characters
      glm::vec3 light;                                             //!< Color of the lightest characters
      glm::vec3 edge;                                               //!< Color of characters along an edge

      float divider;                                     //!< Where the text starts, from 0 to 1
      float tint;                                       //!< How much of its color a colorful place keeps
      glm::vec2 gapMiddle;                                                 //!< Middle of the gap, 0 to 1
      float gapRadius;                                  //!< Radius of the gap before the pixel ratio
      float gapHeat;                              //!< How much the characters around the gap glow
      glm::vec4 area;                                       //!< Part of the window that can be text

    /****************************************************************************************************/
  };

}

#endif

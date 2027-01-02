#include <GL/glew.h>
#include <glm/glm.hpp>

#include "Resource.h"

#include <fstream>
#include <sstream>
#include <iostream>
#include <vector>
#include <string>

namespace olivera
{
  /******************************************************************
  @brief Resource derived class that generates a shader program 
  from a .frag and .vert file.

  *******************************************************************/
  class ShaderProgram : public Resource
  {
    public:
      /****************************
      @brief Getter for shader ID
    
      *****************************/
        GLuint getID();
    
      /*************************
      @brief use Shader Program

      **************************/
        void useShader();
    
      /**********************************************************************
      @brief Create a shader program by loading in the .vert and .frag files

      ***********************************************************************/
        void loadShaderProgram(std::string _path);
    
      /***********************************************
      @brief Call loadShaderProgram when constructing

      ************************************************/
        ShaderProgram(std::string _path);

      /***********************************************************
      @brief Take a program that is compiled and linked already

      *A browser can do that in the background, while the page
      goes on

      @param GLuint ID of the program

      ************************************************************/
        ShaderProgram(GLuint _program);

      /***********************************************************
      @brief Ask whether it is compiled, without waiting for that

      @return true if it is, or if this graphics card can't say

      ************************************************************/
        bool getIsCompiled();
    
      // utility uniform functions
      // ------------------------------------------------------------------------
        void setBool(const std::string &name, bool value) const
        {
          glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
        }
      // ------------------------------------------------------------------------
        void setInt(const std::string &name, int value) const
        {
          glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
        }
      // ------------------------------------------------------------------------
        void setFloat(const std::string &name, float value) const
        {
          glUniform1f(glGetUniformLocation(ID, name.c_str()), value);
        }
      // ------------------------------------------------------------------------
        void setVec2(const std::string &name, const glm::vec2 &value) const
        {
          glUniform2fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
        }
      // ------------------------------------------------------------------------
        void setVec2(const std::string &name, float x, float y) const
        {
          glUniform2f(glGetUniformLocation(ID, name.c_str()), x, y);
        }
      // ------------------------------------------------------------------------
        void setVec3(const std::string &name, const glm::vec3 &value) const
        {
          glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
        }
      // ------------------------------------------------------------------------
        void setVec3(const std::string &name, float x, float y, float z) const
        {
          glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z);
        }
      // ------------------------------------------------------------------------
        void setVec4(const std::string &name, const glm::vec4 &value) const
        {
          glUniform4fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
        }
      // ------------------------------------------------------------------------
      void setVec4(const std::string &name, float x, float y, float z, float w)
        {
          glUniform4f(glGetUniformLocation(ID, name.c_str()), x, y, z, w);
        }
      // ------------------------------------------------------------------------
      void setMat2(const std::string &name, const glm::mat2 &mat) const
        {
          glUniformMatrix2fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
        }
      // ------------------------------------------------------------------------
      void setMat3(const std::string &name, const glm::mat3 &mat) const
        {
          glUniformMatrix3fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
        }
      // ------------------------------------------------------------------------
      void setMat4(const std::string &name, const glm::mat4 &mat) const
        {
          glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
        }
    private:
    /******************************************************************************************************/

      /************************************************************************************
      @brief Private function that checks for compile errors in the .vert and .frag files
    
      *************************************************************************************/
        void checkCompileErrors(GLuint, std::string);

      /************************************************************
      @brief Wait until the program is linked, and say what went
      wrong with it. Called when it is used for the first time

      *************************************************************/
        void finish();

        std::vector<std::pair<GLuint, std::string>> shaders;                  //!<Shaders of a program that isn't finished

      /************************************************************
      @brief Swap the first line, #version 330 core, for the one of
      OpenGL ES 3.0 that browsers understand

      @param std::string shader code

      *************************************************************/
        void convertToES(std::string &_code);


      GLuint ID;                                                             //!< Id for the ShaderProgram

    /******************************************************************************************************/
  };

}
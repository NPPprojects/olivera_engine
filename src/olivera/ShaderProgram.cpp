#include "ShaderProgram.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/html5.h>
#endif

namespace olivera

{


  void ShaderProgram::loadShaderProgram(std::string _path)
  {
    std::string vertPath;
    std::string fragPath;
    std::string geoPath;
    
    bool isGeometryShader = false;
    
  
      std::ifstream file(_path);
    
    if (!file.is_open())
    {
      std::cout << "ERROR::SHADER::FILE_NOT_SUCCESFULLY_READ" << std::endl;
    }
    else
    {
      std::string line;
      std::getline(file, line);
      vertPath += line;
      std::getline(file, line);
      fragPath += line;
      std::getline(file, line);
      geoPath += line;

      //Check if shader program contains geometry shader

      size_t foundGeometryShader = geoPath.find(".geo");
#ifndef __EMSCRIPTEN__
      // browsers have no geometry shaders
      if (foundGeometryShader != std::string::npos)
      {
        isGeometryShader = true;
      }
#endif
    }
    
    file.close();

    std::string vertexCode;
    std::string fragmentCode;
    std::string geometryCode;

    //.vert file reading

    file.open(vertPath);
    if (!file.is_open())
    {
      std::cout << "ERROR::SHADER.VERT::FILE_NOT_SUCCESFULLY_READ" << std::endl;
    }
    else
    {
      while (!file.eof())
      {
        std::string line;
        std::getline(file, line);
        vertexCode += line + "\n";
      }
    }
    file.close();
    
    //.frag file reading
    file.open(fragPath);

    if (!file.is_open())
    {
      std::cout << "ERROR::SHADER.FRAG::FILE_NOT_SUCCESFULLY_READ" << std::endl;
    }
    else
    {
      while (!file.eof())
      {
        std::string line;
        std::getline(file, line);
        fragmentCode += line + "\n";
      }
      
    }
    file.close();

    //.geo file reading
   
    if (isGeometryShader == true)
    {
      file.open(geoPath);

      if (!file.is_open())
      {
        std::cout << "ERROR::SHADER.GEOMETRY::FILE_NOT_SUCCESFULLY_READ" << std::endl;

      }
      else
      {
        while (!file.eof())
        {
          std::string line;
          std::getline(file, line);
          geometryCode += line + "\n";
        }

      }
      file.close();
    }


#ifdef __EMSCRIPTEN__
    // browsers use the ES version of GLSL
    convertToES(vertexCode);
    convertToES(fragmentCode);
#endif

    // 1. retrieve the vertex/fragment/Geometry source code from filePath
    std::ifstream vShaderFile;
    std::ifstream fShaderFile;
    std::ifstream gShaderFile;

    // ensure ifstream objects can throw exceptions:
    vShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    fShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
    gShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);

    try
    {
      // open files
      vShaderFile.open(vertexCode);
      fShaderFile.open(fragmentCode);
      gShaderFile.open(geometryCode);

      std::stringstream vShaderStream, fShaderStream, gShaderStream;
      // read file's buffer contents into streams
      vShaderStream << vShaderFile.rdbuf();
      fShaderStream << fShaderFile.rdbuf();
      gShaderStream << gShaderFile.rdbuf();

      // close file handlers
      vShaderFile.close();
      fShaderFile.close();
      gShaderFile.close();
      // convert stream into string
      vertexCode = vShaderStream.str();
      fragmentCode = fShaderStream.str();
      geometryCode = gShaderStream.str();
      // if geometry shader path is present, also load a geometry shader
      
    }
    catch (std::ifstream::failure e)
    {
    //  std::cout << "ERROR::SHADER::FILE_NOT_SUCCESFULLY_READ" << std::endl;
    }
    const char* vShaderCode = vertexCode.c_str();
    const char * fShaderCode = fragmentCode.c_str();
    const char * gShaderCode = geometryCode.c_str();

    // Variables to check if compilation for shaders have failed


    // 2. compile shaders
    unsigned int vertex, fragment;
    // vertex shader
    vertex = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertex, 1, &vShaderCode, NULL);
    glCompileShader(vertex);

    // fragment Shader
    fragment = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragment, 1, &fShaderCode, NULL);
    glCompileShader(fragment);

    // if geometry shader is given, compile geometry shader

    unsigned int geometry;
#ifndef __EMSCRIPTEN__
    if (isGeometryShader == true)
    {
      geometry = glCreateShader(GL_GEOMETRY_SHADER);
      glShaderSource(geometry, 1, &gShaderCode, NULL);
      glCompileShader(geometry);
    }
#endif
    // shader Program
    ID = glCreateProgram();
    glAttachShader(ID, vertex);
    glAttachShader(ID, fragment);
    if (isGeometryShader == true)
    {
     glAttachShader(ID, geometry);
    }

    glLinkProgram(ID);
    // asking how it went waits until it is done, so do that when it is used. All the programs of a scene compile at the same time then
    shaders = { { vertex, "VERTEX" }, { fragment, "FRAGMENT" } };
    if (isGeometryShader == true)
    {
      shaders.push_back({ geometry, "GEOMETRY" });
    }
    //Reset shader state
    glUseProgram(0);
  }

   ShaderProgram::ShaderProgram(std::string _path)
  {
    loadShaderProgram(_path);
  }

  ShaderProgram::ShaderProgram(GLuint _program)
  {
    ID = _program;
  }

 

  void ShaderProgram::convertToES(std::string &_code)
  {
    size_t lineEnd = _code.find('\n');
    _code = "#version 300 es\nprecision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp samplerCube;" + _code.substr(lineEnd);
  }

  void ShaderProgram::finish()
  {
    if (shaders.empty())
    {
      return;
    }

    GLint isLinked = 0;
    glGetProgramiv(ID, GL_LINK_STATUS, &isLinked);
    for (auto it : shaders)
    {
      if (!isLinked)
      {
        checkCompileErrors(it.first, it.second);
      }
      // delete the shaders as they're linked into our program now and no longer necessery
      glDeleteShader(it.first);
    }
    shaders.clear();
    checkCompileErrors(ID, "PROGRAM");
  }

  bool ShaderProgram::getIsCompiled()
  {
#ifdef __EMSCRIPTEN__
    const GLenum COMPLETION_STATUS = 0x91B1;
    if (emscripten_webgl_enable_extension(emscripten_webgl_get_current_context(), "KHR_parallel_shader_compile"))
    {
      GLint isCompiled = 0;
      glGetProgramiv(ID, COMPLETION_STATUS, &isCompiled);
      return isCompiled != 0;
    }
#endif
    return true;
  }

  void ShaderProgram::useShader()
  {
    finish();
    glUseProgram(ID);
  }

  GLuint ShaderProgram::getID()
  {
    finish();
    return ID;
  }

  void ShaderProgram::checkCompileErrors(GLuint shader, std::string type)
  {
    GLint success;
    GLchar infoLog[1024];
    if (type != "PROGRAM")
    {
      glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
      if (!success)
      {
        glGetShaderInfoLog(shader, 1024, NULL, infoLog);
        std::cout << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
      }
    }
    else
    {
      glGetProgramiv(shader, GL_LINK_STATUS, &success);
      if (!success)
      {
        glGetProgramInfoLog(shader, 1024, NULL, infoLog);
        std::cout << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
      }
    }
  }
}
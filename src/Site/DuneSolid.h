#ifndef DUNE_SOLID_H
#define DUNE_SOLID_H

#include <olivera/olivera.h>
#include "DuneGeometry.h"

#include <vector>

//A model on the graphics chip that knows how deep in its own folds every corner lies
class DuneSolid
{

public:
  DuneSolid(DuneGeometry _geometry);

  void draw();

  void drawLenses();

  //Some of the 72 directions at a time. True once all of them are done
  bool bakeOcclusion(std::shared_ptr<olivera::ShaderProgram> _depthShader, std::shared_ptr<olivera::ShaderProgram> _bakeShader, int _count);

private:
  GLuint VAO[2];
  GLuint VBO;
  GLuint EBO;
  GLuint occlusionVBO[2];
  int current;
  int baked;
  int vertexCount;
  int solidCount;
  int lensCount;
  glm::vec3 middle;
  float reach;
};

#endif

#include <olivera/olivera.h>

#include <vector>

//Like the engine's Mesh, but it gives its memory back. The picture makes new ones whenever it gets another size
class WizardMesh
{

public:
  WizardMesh(const std::vector<olivera::Vertex>& _vertices, const std::vector<unsigned int>& _indices);

  ~WizardMesh();

  WizardMesh(const WizardMesh& _other) = delete;

  WizardMesh& operator=(const WizardMesh& _other) = delete;

  void draw();

private:
  int count;

  GLuint VAO;
  GLuint VBO;
  GLuint EBO;
};

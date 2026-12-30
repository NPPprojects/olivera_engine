#include <olivera/olivera.h>

//Vertices that a scene makes itself and can change, and optionally one block of numbers for every copy of them
class MazeMesh
{

public:
  //How many floats each attribute has, those of the copies come after those of the vertices
  MazeMesh(std::vector<int> _vertexAttributes, std::vector<int> _copyAttributes);

  void setVertices(const std::vector<float> &_vertices);

  void setCopies(const std::vector<float> &_copies);

  void draw();

  //Six corners, two triangles, seen from where the normal points. The attributes are aPos, aNormal, aTexCoords from 0 to 1, aSize and aMaterial
  static void addFace(std::vector<float> &_vertices, glm::vec3 _corner, glm::vec3 _across, glm::vec3 _up, float _material);

  //The four sides and the top of a box that stands on something
  static void addBox(std::vector<float> &_vertices, glm::vec3 _minimum, glm::vec3 _maximum, float _topMaterial, float _sideMaterial);

private:
  int setAttributes(std::vector<int> _attributes, int _first, int _divisor);

  GLuint VAO;
  GLuint vertexVBO;
  GLuint copyVBO;

  int vertexStride;
  int copyStride;
  int vertexCount;
  int copyCount;
};

#include <olivera/olivera.h>

class ModelFile;

//Everything that the engraving needs to know about a model: its surface, and every edge with the two faces it joins
class ModelShape : public olivera::Resource
{

public:
  ModelShape(std::string _path);

  void drawSurface();

  void drawEdges();

  int getTriangles();

  glm::vec3 getSize();

  std::string getUnit();

  float getRadius();

  float getHalfHeight();

private:
  struct Edge
  {
    glm::vec3 start;
    glm::vec3 end;
    glm::vec4 normal; // of the first face, and what kind of edge it is
    glm::vec3 otherNormal;
  };

  struct EdgeFaces
  {
    int start;
    int end;
    int face;
    int otherFace;
    int count;
    int turn;
  };

  bool measure();

  void weld();

  void findFaces();

  void findEdges();

  void findBodies();

  void findNormals();

  void buildSurface();

  void buildEdges();

  void triangulate(const std::vector<glm::dvec2> &_points, std::vector<int> &_triangles);

  double turnOf(const glm::dvec2 &_a, const glm::dvec2 &_b, const glm::dvec2 &_c);

  int findGroup(int _point);

  std::vector<double> positions;
  std::vector<int> corners;
  std::vector<int> starts;
  std::string unit;

  glm::dvec3 lowest;
  glm::dvec3 highest;
  double biggest;
  float radius;

  std::vector<glm::dvec3> points; // the model fits in a box from -1 to 1
  std::vector<int> groups;        // which points belong to the same body
  std::vector<bool> isOpen;       // bodies with gaps show their inside too
  std::vector<glm::dvec3> faceNormals;
  std::vector<double> areas;
  std::vector<double> angles;
  std::vector<int> triangles;
  std::vector<EdgeFaces> edgeFaces;
  bool isInsideOut;

  std::vector<olivera::Vertex> vertices;
  std::vector<int> vertexOfCorner;

  std::shared_ptr<olivera::Mesh> closedMesh;
  std::shared_ptr<olivera::Mesh> openMesh;
  unsigned int VAO;
  unsigned int VBO;
  int triangleCount;
  int edgeCount;
};

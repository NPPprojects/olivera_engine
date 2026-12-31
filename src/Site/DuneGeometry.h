#ifndef DUNE_GEOMETRY_H
#define DUNE_GEOMETRY_H

#include <glm/glm.hpp>

#include <string>
#include <vector>

//The same numbers as in duneSolid.frag
enum DuneMaterial
{
  ACETATE, LENS, HINGE, SKIN, NAIL, RING, STONE, VELVET, HEM, CUFF, PLATE, EDGE, LEATHER, CABLE, COPPER, RUBBER, BOARD, GLOW, BOLT, PAD, MARK
};

//Triangles, and what every corner of them is made of
struct DuneGeometry
{
  struct Vertex
  {
    glm::vec3 position;
    glm::vec3 normal;
    glm::vec2 texCoords;
    float material;
    float shade;
  };

  struct Grain
  {
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 normal = glm::vec3(0.0f, 1.0f, 0.0f);
  };

  std::vector<Vertex> vertices;
  std::vector<unsigned int> indices;

  unsigned int addVertex(glm::vec3 _position, glm::vec3 _normal, glm::vec2 _texCoords, int _material, float _shade = 1.0f);

  void addTriangle(unsigned int _first, unsigned int _second, unsigned int _third);

  //Places all over the surface, as many on a small triangle as on a big one of the same size
  std::vector<Grain> getGrains(int _count, unsigned int _seed);

  //Reads a text OBJ. The names after usemtl say what is made of what
  bool loadFile(std::string _path, int _material);

  //Turns a pair of glasses from anywhere so that it faces the camera, 14.2 wide with its front in the middle
  void fitFrame(std::string _path);

private:
  int findMaterial(std::string _name, int _otherwise);

  void addNormals();

  float getSymmetry(int _axis);
};

#endif

#include "Mesh.h"
#include "ShaderProgram.h"

#include <cstdint>
#include <cstring>

namespace olivera
{
  Mesh::Mesh(std::vector<Vertex> vertices, std::vector<unsigned int> indices, std::vector<Textures> textures)
  {
    this->vertices = vertices;
    this->indices = indices;
    this->textures = textures;

    joinPoints();

    // now that we have all the required data, set the vertex buffers and its attribute pointers.
    setupMesh();
  }

  void Mesh::joinPoints()
  {
    //A table with room for twice as many, where a point's place comes from its numbers
    const unsigned int NOBODY = 0xFFFFFFFF;
    size_t size = 1;
    while (size < vertices.size() * 2)
    {
      size *= 2;
    }
    std::vector<unsigned int> table(size, NOBODY);
    std::vector<unsigned int> newIndex(vertices.size());
    std::vector<Vertex> different;
    for (size_t i = 0; i < vertices.size(); i++)
    {
      uint32_t numbers[sizeof(Vertex) / 4];
      std::memcpy(numbers, &vertices[i], sizeof(Vertex));
      uint32_t hash = 2166136261u;
      for (uint32_t number : numbers)
      {
        hash = (hash ^ number) * 16777619u;
        hash ^= hash >> 15;
      }

      size_t place = hash & (size - 1);
      while (table[place] != NOBODY && std::memcmp(&different[table[place]], &vertices[i], sizeof(Vertex)) != 0)
      {
        place = (place + 1) & (size - 1);
      }
      if (table[place] == NOBODY)
      {
        table[place] = different.size();
        different.push_back(vertices[i]);
      }
      newIndex[i] = table[place];
    }

    for (unsigned int& index : indices)
    {
      index = newIndex[index];
    }
    vertices = different;
  }

  // render the mesh
  void Mesh::draw(std::shared_ptr<ShaderProgram> shader, unsigned int _shadowCubemap = 0)
  {
    // bind appropriate textures
    unsigned int diffuseNr = 1;
    unsigned int specularNr = 1;
    unsigned int normalNr = 1;
    unsigned int heightNr = 1;
    for (unsigned int i = 0; i < textures.size(); i++)
    {
      glActiveTexture(GL_TEXTURE0 + i); // active proper texture unit before binding
      // retrieve texture number (the N in diffuse_textureN)
      std::string number;
      std::string name = textures[i].GetPath();
      if (name == "texture_diffuse")
        number = std::to_string(diffuseNr++);
      else if (name == "texture_specular")
        number = std::to_string(specularNr++); // transfer unsigned int to stream
      else if (name == "texture_normal")
        number = std::to_string(normalNr++); // transfer unsigned int to stream
      else if (name == "texture_height")
        number = std::to_string(heightNr++); // transfer unsigned int to stream

                           // now set the sampler to the correct texture unit
      glUniform1i(glGetUniformLocation(shader->getID(), (name + number).c_str()), i);
      // and finally bind the texture
      glBindTexture(GL_TEXTURE_2D, textures[i].id);
    }

    if (_shadowCubemap != 0)
    {
      // the last texture unit, OpenGL doesn't draw if a cubemap shares one with a texture like material.specular
      glActiveTexture(GL_TEXTURE0 + 15);
      glBindTexture(GL_TEXTURE_CUBE_MAP, _shadowCubemap);
    }

    // draw mesh
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indices.size(), indexType, 0);
    glBindVertexArray(0);

    // always good practice to set everything back to defaults once configured.
    glActiveTexture(GL_TEXTURE0);
  }
  void Mesh::draw()
  {
    // draw mesh
    glBindVertexArray(VAO);
    glDrawElements(GL_TRIANGLES, indices.size(), indexType, 0);

    // always good practice to set everything back to defaults once configured.
    glActiveTexture(GL_TEXTURE0);
    glBindVertexArray(0);
  }

  void Mesh::setupMesh()
  {
    // create buffers/arrays
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);
    glGenBuffers(1, &placeVBO);
    glGenBuffers(1, &EBO);

    glBindVertexArray(VAO);

    // the chips of phones work out where a triangle is before anything else, and then don't have to read the rest
    std::vector<glm::vec3> places;
    for (const Vertex& vertex : vertices)
    {
      places.push_back(vertex.Position);
    }
    glBindBuffer(GL_ARRAY_BUFFER, placeVBO);
    glBufferData(GL_ARRAY_BUFFER, places.size() * sizeof(glm::vec3), places.data(), GL_STATIC_DRAW);
    // vertex Positions
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);

    // load data into vertex buffers
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    // A great thing about structs is that their memory layout is sequential for all its items.
    // The effect is that we can simply pass a pointer to the struct and it translates perfectly to a glm::vec3/2 array which
    // again translates to 3/2 floats which translates to a byte array.
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), &vertices[0], GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    // 65535 is taken: it starts a new strip
    if (vertices.size() <= 65535)
    {
      std::vector<unsigned short> shortIndices(indices.begin(), indices.end());
      indexType = GL_UNSIGNED_SHORT;
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, shortIndices.size() * sizeof(unsigned short), shortIndices.data(), GL_STATIC_DRAW);
    }
    else
    {
      indexType = GL_UNSIGNED_INT;
      glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
    }

    // set the vertex attribute pointers
    // vertex normals
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
    // vertex texture coords
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));
    // vertex tangent
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Tangent));
    // vertex bitangent
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Bitangent));

    glBindVertexArray(0);
  }

}
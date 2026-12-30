#include "ChipsRenderer.h"
#include "ChipsCamera.h"
#include "ChipsTable.h"
#include <olivera/ShadowsFBO.h>

#include <algorithm>
#include <cmath>

void ChipsRenderer::onInitialise(std::shared_ptr<ChipsCamera> _camera, std::shared_ptr<ChipsTable> _table)
{
  core = getCore();
  camera = _camera;
  table = _table;
  shader = core.lock()->getResources()->load<olivera::ShaderProgram>("chipsShader");
  outlineShader = core.lock()->getResources()->load<olivera::ShaderProgram>("chipsOutlineShader");
  depthShader = core.lock()->getResources()->load<olivera::ShaderProgram>("chipsDepthShader");
  tableShader = core.lock()->getResources()->load<olivera::ShaderProgram>("chipsTableShader");
  signShader = core.lock()->getResources()->load<olivera::ShaderProgram>("chipsSignShader");

  shownChips = 0;
  isTallTable = false;
  digits = 0;
  digitShape = 0.0f;
  lamp = glm::vec3(-8.0f, 18.0f, -5.0f);
  setColors(glm::vec3(231, 230, 222) / 255.0f, glm::vec3(19, 18, 15) / 255.0f);

  createChip();
  glGenVertexArrays(1, &tableVAO);
  glGenBuffers(1, &tableVBO);
  createTable();
  createSigns();
}

void ChipsRenderer::createChip()
{
  //Half of a slice through the chip, turned around its axis. Every part has its own normals, so that the edges stay sharp
  const int sides = 72;
  const float half = ChipsPhysics::HEIGHT * 0.5f;
  const float bevel = 0.04f;
  std::vector<glm::vec2> profile = { glm::vec2(0.0f, -half), glm::vec2(1.0f - bevel, -half), glm::vec2(1.0f, bevel - half), glm::vec2(1.0f, half - bevel), glm::vec2(1.0f - bevel, half), glm::vec2(0.0f, half) };
  std::vector<float> vertices;
  for (int i = 0; i < sides; i++)
  {
    for (int j = 0; j + 1 < profile.size(); j++)
    {
      glm::vec2 along = profile.at(j + 1) - profile.at(j);
      glm::vec2 normal = glm::normalize(glm::vec2(along.y, -along.x));
      const int corners[6][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 1, 0 } };
      for (int k = 0; k < 6; k++)
      {
        float angle = (i + corners[k][0]) * 6.2831853f / sides;
        glm::vec2 point = profile.at(j + corners[k][1]);
        float values[6] = { std::cos(angle) * point.x, point.y, std::sin(angle) * point.x, std::cos(angle) * normal.x, normal.y, std::sin(angle) * normal.x };
        vertices.insert(vertices.end(), values, values + 6);
      }
    }
  }
  chipVertices = vertices.size() / 6;

  GLuint VBO;
  glGenVertexArrays(1, &chipVAO);
  glGenBuffers(1, &VBO);
  glGenBuffers(1, &placeVBO);
  glBindVertexArray(chipVAO);
  glBindBuffer(GL_ARRAY_BUFFER, VBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), &vertices.at(0), GL_STATIC_DRAW);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);

  //Where each chip is, how it is turned, and what it looks like
  glBindBuffer(GL_ARRAY_BUFFER, placeVBO);
  glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)0);
  glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(3 * sizeof(float)));
  glVertexAttribPointer(4, 2, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(7 * sizeof(float)));
  for (int i = 2; i < 5; i++)
  {
    glEnableVertexAttribArray(i);
    glVertexAttribDivisor(i, 1);
  }
  glBindVertexArray(0);
}

void ChipsRenderer::createTable()
{
  //Rings around the middle: the cloth, the padded rail, and the floor that the lamp still reaches
  ChipsView view = camera.lock()->getView();
  isTallTable = view.getIsTall();
  glm::vec2 size = view.getTable();
  const int sides = 160;
  std::vector<glm::vec4> rings;
  rings.push_back(glm::vec4(-1000.0f, 0.0f, 0.0f, 0.0f));
  rings.push_back(glm::vec4(0.0f, 0.0f, 0.0f, 0.0f));
  const int steps = 14;
  for (int i = 0; i <= steps; i++)
  {
    float angle = i * 3.1415927f / steps;
    rings.push_back(glm::vec4(0.55f - std::cos(angle) * 0.55f, std::sin(angle) * 0.42f, 1.0f, (float)i / steps));
  }
  rings.push_back(glm::vec4(1.1f, 0.0f, 2.0f, 0.0f));
  rings.push_back(glm::vec4(4.2f, 0.0f, 2.0f, 1.0f));

  std::vector<float> vertices;
  for (int i = 0; i < sides; i++)
  {
    for (int j = 0; j + 1 < rings.size(); j++)
    {
      if (rings.at(j).z != rings.at(j + 1).z)
      {
        continue;
      }
      const int corners[6][2] = { { 0, 0 }, { 1, 1 }, { 0, 1 }, { 0, 0 }, { 1, 0 }, { 1, 1 } };
      for (int k = 0; k < 6; k++)
      {
        float angle = (i + corners[k][0]) * 6.2831853f / sides;
        glm::vec4 ring = rings.at(j + corners[k][1]);
        glm::vec2 radius = glm::max(size + ring.x, glm::vec2(0.0f));
        float lean = -std::cos(ring.w * 3.1415927f) * 0.42f;
        float rise = std::sin(ring.w * 3.1415927f) * 0.55f;
        glm::vec3 normal = glm::vec3(0.0f, 1.0f, 0.0f);
        if (ring.z == 1.0f)
        {
          normal = glm::normalize(glm::vec3(std::cos(angle) * lean, rise + 0.001f, std::sin(angle) * lean));
        }
        float values[9] = { std::cos(angle) * radius.x, ring.y, std::sin(angle) * radius.y, normal.x, normal.y, normal.z, angle, ring.w, ring.z };
        vertices.insert(vertices.end(), values, values + 9);
      }
    }
  }
  tableVertices = vertices.size() / 9;

  glBindVertexArray(tableVAO);
  glBindBuffer(GL_ARRAY_BUFFER, tableVBO);
  glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), &vertices.at(0), GL_STATIC_DRAW);
  for (int i = 0; i < 3; i++)
  {
    glVertexAttribPointer(i, 3, GL_FLOAT, GL_FALSE, 9 * sizeof(float), (void*)(i * 3 * sizeof(float)));
    glEnableVertexAttribArray(i);
  }
  glBindVertexArray(0);
}

void ChipsRenderer::createSigns()
{
  glGenVertexArrays(1, &signVAO);
  glGenBuffers(1, &signVBO);
  glBindVertexArray(signVAO);
  glBindBuffer(GL_ARRAY_BUFFER, signVBO);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));
  glEnableVertexAttribArray(0);
  glEnableVertexAttribArray(1);
  glBindVertexArray(0);
}

void ChipsRenderer::setColors(glm::vec3 _paper, glm::vec3 _ink)
{
  paper = _paper;
  ink = _ink;
}

void ChipsRenderer::setDigits(const unsigned char* _pixels, int _width, int _height)
{
  if (digits == 0)
  {
    glGenTextures(1, &digits);
  }
  digitShape = _width / 10.0f / _height;
  glBindTexture(GL_TEXTURE_2D, digits);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, _width, _height, 0, GL_RED, GL_UNSIGNED_BYTE, _pixels);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void ChipsRenderer::uploadChips()
{
  std::vector<float> places;
  for (const Chip &chip : table.lock()->getPhysics().getChips())
  {
    if (chip.delay > 0.0f)
    {
      continue;
    }
    float values[9] = { chip.position.x, chip.position.y, chip.position.z, chip.rotation.x, chip.rotation.y, chip.rotation.z, chip.rotation.w, (float)chip.kind, (float)chip.suit };
    places.insert(places.end(), values, values + 9);
  }
  shownChips = places.size() / 9;
  if (shownChips > 0)
  {
    glBindBuffer(GL_ARRAY_BUFFER, placeVBO);
    glBufferData(GL_ARRAY_BUFFER, places.size() * sizeof(float), &places.at(0), GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
  }
}

void ChipsRenderer::onShadowDisplay()
{
  uploadChips();

  //The lamp hangs above everything, so only what is below it can throw a shadow
  std::shared_ptr<olivera::ShadowsFBO> shadows = core.lock()->getShadowFBO();
  depthShader.lock()->useShader();
  shadows->createCubemapTransformationMatrices(lamp);
  shadows->bindFBO(core.lock()->getResources(), "chipsDepthShader");
  shadows->bindFace(3);
  depthShader.lock()->setMat4("shadowMatrix", shadows->getShadowTransform(3));
  depthShader.lock()->setVec3("lightPos", lamp);
  depthShader.lock()->setFloat("far_plane", shadows->getFarPlane());
  drawChips();
  glUseProgram(0);
}

void ChipsRenderer::useScene(std::shared_ptr<olivera::ShaderProgram> _shader)
{
  ChipsView view = camera.lock()->getView();
  _shader->useShader();
  _shader->setMat4("projection", view.getProjection());
  _shader->setMat4("view", view.getView());
  _shader->setVec3("viewPos", view.getEye());
  _shader->setVec3("lightPos", lamp);
  _shader->setFloat("far_plane", core.lock()->getShadowFBO()->getFarPlane());
  _shader->setFloat("pixelRatio", core.lock()->getPixelRatio());
  _shader->setVec3("paper", paper);
  _shader->setVec3("ink", ink);
  _shader->setInt("depthMap", 1);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_CUBE_MAP, core.lock()->getShadowFBO()->getDepthCubemap());
  glActiveTexture(GL_TEXTURE0);
}

void ChipsRenderer::onDisplay()
{
  if (camera.lock()->getView().getIsTall() != isTallTable)
  {
    createTable();
  }
  drawTable();

  useScene(shader.lock());
  drawChips();

  //Everything a little bigger and only its back, so that just the edges stick out
  useScene(outlineShader.lock());
  outlineShader.lock()->setVec2("lineSize", glm::vec2(2.3f * core.lock()->getPixelRatio()) / glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()));
  glCullFace(GL_FRONT);
  drawChips();
  glCullFace(GL_BACK);

  drawSigns();
  glUseProgram(0);
}

void ChipsRenderer::drawTable()
{
  //The dark room first, which is as big as the window
  signs.clear();
  addQuad(glm::vec2(0.0f), glm::vec2(1.0f), glm::vec2(0.0f), glm::vec2(1.0f), PAPER);
  useScene(tableShader.lock());
  tableShader.lock()->setVec2("size", camera.lock()->getView().getTable());
  tableShader.lock()->setBool("isRoom", true);
  glDisable(GL_DEPTH_TEST);
  glBindVertexArray(signVAO);
  glBindBuffer(GL_ARRAY_BUFFER, signVBO);
  glBufferData(GL_ARRAY_BUFFER, signs.size() * sizeof(float), &signs.at(0), GL_DYNAMIC_DRAW);
  glDisable(GL_CULL_FACE);
  glDrawArrays(GL_TRIANGLES, 0, 6);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);

  tableShader.lock()->setBool("isRoom", false);
  glBindVertexArray(tableVAO);
  glDrawArrays(GL_TRIANGLES, 0, tableVertices);
  glBindVertexArray(0);
}

void ChipsRenderer::drawChips()
{
  if (shownChips == 0)
  {
    return;
  }
  glBindVertexArray(chipVAO);
  glDrawArraysInstanced(GL_TRIANGLES, 0, chipVertices, shownChips);
  glBindVertexArray(0);
}

void ChipsRenderer::drawSigns()
{
  signs.clear();
  addSigns();
  if (signs.empty())
  {
    return;
  }

  signShader.lock()->useShader();
  signShader.lock()->setVec2("halfWindow", glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) * 0.5f);
  signShader.lock()->setVec3("paper", paper);
  signShader.lock()->setVec3("ink", ink);
  signShader.lock()->setInt("digits", 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, digits);

  glDisable(GL_DEPTH_TEST);
  glDisable(GL_CULL_FACE);
  glEnable(GL_BLEND);
  glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glBindVertexArray(signVAO);
  glBindBuffer(GL_ARRAY_BUFFER, signVBO);
  glBufferData(GL_ARRAY_BUFFER, signs.size() * sizeof(float), &signs.at(0), GL_DYNAMIC_DRAW);
  glDrawArrays(GL_TRIANGLES, 0, signs.size() / 5);
  glBindVertexArray(0);
  glDisable(GL_BLEND);
  glEnable(GL_CULL_FACE);
  glEnable(GL_DEPTH_TEST);
  glBindTexture(GL_TEXTURE_2D, 0);
}

void ChipsRenderer::addSigns()
{
  float time = table.lock()->getSweepTime();
  if (table.lock()->getIsCounted() == false && time < 0.0f)
  {
    return;
  }

  //Everything here is in pixels from the middle of the window. A chip in the middle of the table has the size chipSize
  ChipsView view = camera.lock()->getView();
  ChipsPhysics &physics = table.lock()->getPhysics();
  const std::vector<Chip> &chips = physics.getChips();
  const std::vector<ChipsTable::Mark> &marks = table.lock()->getMarks();
  glm::vec2 halfWindow = glm::vec2(core.lock()->getScreenWidth(), core.lock()->getScreenHeight()) * 0.5f;
  float chipSize = halfWindow.x / view.getHalfSize().x;
  float unit = halfWindow.x / 330.0f;
  if (view.getIsTall() == true)
  {
    unit = halfWindow.x / 171.0f;
  }

  int total = 0;
  for (int i = 0; i < chips.size() && i < marks.size(); i++)
  {
    if (time >= 0.0f && marks[i].due > time)
    {
      continue;
    }
    total++;
    glm::vec3 out = chips[i].rotation * marks[i].place;
    glm::vec3 point = chips[i].position + out;
    if (glm::dot(out, view.getEye() - point) > 0.0f && !physics.isHidden(view.getEye(), point + out * 0.01f, i))
    {
      addQuad(glm::vec2(view.project(point)) * chipSize, glm::vec2(8.0f * unit), glm::vec2(-8.0f), glm::vec2(8.0f), TICK);
    }
  }

  std::vector<std::vector<int>> stacks = ChipsDealer::findStacks(physics);
  for (int i = 0; i < stacks.size(); i++)
  {
    int top = stacks.at(i).back();
    glm::vec3 point = chips[top].position + glm::vec3(0.0f, ChipsPhysics::HEIGHT * 0.5f, 0.0f);
    if (stacks.at(i).size() < 2 || physics.isHidden(view.getEye(), point, top))
    {
      continue;
    }

    //The number comes with the last chip of the stack
    bool isDue = true;
    for (int j = 0; j < stacks.at(i).size() && time >= 0.0f; j++)
    {
      isDue = isDue && marks.at(stacks.at(i).at(j)).due <= time;
    }
    if (isDue == true)
    {
      glm::vec3 seen = view.project(point);
      float flat = glm::normalize(view.getEye() - point).y;
      addQuad(glm::vec2(seen) * chipSize, glm::vec2(0.52f, 0.52f * std::max(flat, 0.72f)) * seen.z * chipSize * 1.1f, glm::vec2(-1.1f), glm::vec2(1.1f), LABEL);
      addNumber(stacks.at(i).size(), glm::vec2(seen) * chipSize, 18.0f * unit * seen.z);
    }
  }

  if (time >= 0.0f)
  {
    float edge = halfWindow.x + 14.0f * unit;
    float line = -edge + time / ChipsTable::SWEEP * edge * 2.0f;
    addQuad(glm::vec2(line, 0.0f), glm::vec2(3.0f * unit, halfWindow.y), glm::vec2(0.0f), glm::vec2(1.0f), PAPER);
    addQuad(glm::vec2(line, 0.0f), glm::vec2(0.75f * unit, halfWindow.y), glm::vec2(0.0f), glm::vec2(1.0f), INK);

    glm::vec2 box = glm::vec2(glm::clamp(line, -halfWindow.x + 27.0f * unit, halfWindow.x - 27.0f * unit), halfWindow.y - 25.0f * unit);
    addQuad(box, glm::vec2(24.75f, 16.75f) * unit, glm::vec2(0.0f), glm::vec2(1.0f), INK);
    addQuad(box, glm::vec2(23.25f, 15.25f) * unit, glm::vec2(0.0f), glm::vec2(1.0f), PAPER);
    addNumber(total, box, 22.0f * unit);
  }
}

void ChipsRenderer::addNumber(int _number, glm::vec2 _center, float _size)
{
  if (digits == 0)
  {
    return;
  }

  //The picture of a digit is 1.25 times as high as the letters
  std::string text = std::to_string(_number);
  float height = _size * 1.25f;
  float width = height * digitShape;
  for (int i = 0; i < text.size(); i++)
  {
    float digit = text.at(i) - '0';
    glm::vec2 center = _center + glm::vec2((i - (text.size() - 1) * 0.5f) * width, 0.0f);
    addQuad(center, glm::vec2(width, height) * 0.5f, glm::vec2(digit / 10.0f, 1.0f), glm::vec2((digit + 1.0f) / 10.0f, 0.0f), DIGIT);
  }
}

void ChipsRenderer::addQuad(glm::vec2 _center, glm::vec2 _halfSize, glm::vec2 _from, glm::vec2 _to, Sign _sign)
{
  const float corners[6][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } };
  for (int i = 0; i < 6; i++)
  {
    glm::vec2 corner = glm::vec2(corners[i][0], corners[i][1]);
    glm::vec2 place = _center + _halfSize * (corner * 2.0f - 1.0f);
    glm::vec2 coordinates = glm::mix(_from, _to, corner);
    float values[5] = { place.x, place.y, coordinates.x, coordinates.y, (float)_sign };
    signs.insert(signs.end(), values, values + 5);
  }
}

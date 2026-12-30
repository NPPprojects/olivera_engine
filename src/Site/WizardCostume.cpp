#include "WizardCostume.h"
#include "WizardLayout.h"
#include "WizardShape.h"

#include <algorithm>
#include <cmath>

const float WizardCostume::STAFF_DEPTH = -0.35f;

void WizardCostume::build(std::shared_ptr<WizardLayout> _layout, std::shared_ptr<WizardShape> _shape)
{
  layout = _layout;
  shape = _shape;
  hand = layout->toDepth(layout->hand, STAFF_DEPTH);

  //On a phone the wizard stands closer to the staff, and behind the screen
  body = hand + glm::vec3(-1.95f, 0.0f, -0.35f);
  if (layout->isTall == true)
  {
    body = hand + glm::vec3(-1.76f, 0.0f, -1.70f);
  }
  front = glm::normalize(glm::vec3(0.80f, 0.0f, -0.60f));
  side = glm::vec3(-front.z, 0.0f, front.x);

  addRobe();
  addMantle();
  addHood();
  addSleeve();
  addStaff();
  addHand();
  addScreen();
}

void WizardCostume::addHood()
{
  //Forwards, up, and how tall and wide it is there, from the tip at the back to the opening
  std::vector<glm::vec3> line = WizardShape::curve({ glm::vec3(-0.98f, 0.98f, 0.0f), glm::vec3(-0.84f, 1.24f, 0.0f), glm::vec3(-0.58f, 1.36f, 0.0f), glm::vec3(-0.28f, 1.31f, 0.0f), glm::vec3(0.02f, 1.24f, 0.0f), glm::vec3(0.32f, 1.20f, 0.0f), glm::vec3(0.50f, 1.18f, 0.0f) }, 9);
  std::vector<glm::vec3> size = WizardShape::curve({ glm::vec3(0.02f, 0.02f, 0.0f), glm::vec3(0.11f, 0.10f, 0.0f), glm::vec3(0.30f, 0.25f, 0.0f), glm::vec3(0.53f, 0.42f, 0.0f), glm::vec3(0.67f, 0.52f, 0.0f), glm::vec3(0.72f, 0.52f, 0.0f), glm::vec3(0.72f, 0.48f, 0.0f) }, 9);
  const int columns = 72;
  int rows = line.size();

  for (int layer = 0; layer < 2; layer++)
  {
    std::vector<glm::vec3> points;
    std::vector<glm::vec2> hem;
    std::vector<float> shade;
    for (int r = 0; r < rows; r++)
    {
      float along = (float)r / (rows - 1);
      for (int c = 0; c < columns; c++)
      {
        float turn = c * 6.2831853f / columns + 3.1415927f;
        float up = std::cos(turn);
        float out = std::sin(turn);

        //Cloth that is pulled back from the opening, and lies in folds at the back of the neck
        float fold = 0.045f * std::sin(along * 17.0f + out * 1.3f + up * 2.2f) * WizardLayout::smooth(0.15f, 0.45f, along) * WizardLayout::smooth(1.0f, 0.75f, along) * WizardLayout::smooth(0.7f, -0.6f, up);
        fold += 0.030f * std::sin(turn * 7.0f + along * 5.0f) * WizardLayout::smooth(0.2f, 0.6f, along) * WizardLayout::smooth(1.0f, 0.8f, along);
        float scale = 1.0f + fold;
        if (layer == 1)
        {
          scale = 0.88f;
        }
        float lean = -0.16f * up * along - 0.12f * (1.0f - up) * along;
        glm::vec3 center = body + front * (line.at(r).x + lean) + glm::vec3(0.0f, line.at(r).y, 0.0f);
        points.push_back(center + glm::vec3(0.0f, up * size.at(r).x * scale, 0.0f) + side * out * size.at(r).y * scale);
        hem.push_back(glm::vec2((1.0f - along) * 1.75f, turn * 0.62f));
        shade.push_back(0.30f * WizardLayout::smooth(-0.35f, -0.95f, up));
      }
    }

    if (layer == 0)
    {
      shape->setMaterial(WizardShape::CLOTH, 1.0f);
      shape->setPattern(hem);
      shape->setShade(shade);
      shape->setIsAlong(false);
      shape->addGrid(points, columns, true, false);
    }
    else
    {
      shape->setMaterial(WizardShape::LINING, 0.35f);
      shape->addGrid(points, columns, true, true);
    }
  }
}

void WizardCostume::addSkirt(const std::vector<glm::vec4>& _rings, float _folds, float _depth, float _hem, float _seed)
{
  //Each ring has its height, how far it reaches to the front and to the side, and how deep its folds are
  std::vector<glm::vec3> sizes;
  std::vector<glm::vec3> depths;
  for (glm::vec4 ring : _rings)
  {
    sizes.push_back(glm::vec3(ring.x, ring.y, ring.z));
    depths.push_back(glm::vec3(ring.w));
  }
  sizes = WizardShape::curve(sizes, 10);
  depths = WizardShape::curve(depths, 10);
  const int columns = 180;
  float bottom = sizes.back().x;

  std::vector<glm::vec3> points;
  std::vector<glm::vec2> hem;
  std::vector<float> shade;
  for (int r = 0; r < (int)sizes.size(); r++)
  {
    float along = (float)r / (sizes.size() - 1);
    for (int c = 0; c < columns; c++)
    {
      float turn = c * 6.2831853f / columns + 3.1415927f;
      float wave = std::sin(turn * _folds + 1.1f * std::sin(turn * 3.0f + _seed) + along * 0.9f) + 0.35f * std::sin(turn * _folds * 2.0f + _seed * 2.0f);
      float reach = 1.0f + wave * _depth * depths.at(r).x;
      glm::vec3 point = body + glm::vec3(0.0f, sizes.at(r).x + wave * _depth * depths.at(r).x * 0.35f, 0.0f);
      point += front * std::cos(turn) * sizes.at(r).y * reach + side * std::sin(turn) * sizes.at(r).z * reach;
      points.push_back(point);
      hem.push_back(glm::vec2((sizes.at(r).x - bottom) + 10.0f * (1.0f - _hem), turn * (sizes.back().y + sizes.back().z) * 0.5f));
      shade.push_back(0.24f * WizardLayout::smooth(0.1f, -1.1f, wave) * depths.at(r).x);
    }
  }
  shape->setPattern(hem);
  shape->setShade(shade);
  shape->addGrid(points, columns, true, false);
}

void WizardCostume::addMantle()
{
  shape->setMaterial(WizardShape::CLOTH, 0.98f);
  shape->setIsAlong(false);
  addSkirt({ glm::vec4(0.99f, 0.02f, 0.02f, 0.0f), glm::vec4(0.94f, 0.34f, 0.40f, 0.0f), glm::vec4(0.80f, 0.42f, 0.52f, 0.1f), glm::vec4(0.62f, 0.58f, 0.84f, 0.3f), glm::vec4(0.25f, 0.76f, 1.10f, 0.7f), glm::vec4(-0.12f, 0.84f, 1.20f, 1.0f), glm::vec4(-0.42f, 0.88f, 1.24f, 1.0f) }, 9.0f, 0.055f, 1.0f, 2.0f);
}

void WizardCostume::addRobe()
{
  shape->setMaterial(WizardShape::CLOTH, 0.90f);
  shape->setIsAlong(false);
  addSkirt({ glm::vec4(0.30f, 0.55f, 0.80f, 0.2f), glm::vec4(-0.40f, 0.62f, 0.86f, 0.5f), glm::vec4(-1.40f, 0.78f, 0.98f, 0.8f), glm::vec4(-2.60f, 1.02f, 1.16f, 1.0f), glm::vec4(-4.90f, 1.40f, 1.45f, 1.1f) }, 11.0f, 0.085f, 0.0f, 0.6f);
}

void WizardCostume::addSleeve()
{
  //Where the sleeve starts and ends, along its top and along the edge that hangs
  glm::vec3 shoulder = body + side * 0.62f + glm::vec3(0.05f, 0.42f, 0.0f) - hand;
  std::vector<glm::vec3> top = WizardShape::curve({ shoulder, glm::mix(shoulder, glm::vec3(-0.58f, 0.34f, 0.02f), 0.5f) + glm::vec3(0.0f, -0.04f, 0.12f), glm::vec3(-0.58f, 0.34f, 0.02f) }, 30);
  std::vector<glm::vec3> bottom = WizardShape::curve({ shoulder + glm::vec3(-0.10f, -1.25f, 0.10f), glm::mix(shoulder, glm::vec3(-0.80f, 0.0f, 0.04f), 0.5f) + glm::vec3(-0.05f, -1.85f, 0.16f), glm::vec3(-1.02f, -2.06f, 0.06f) }, 30);
  const int columns = 120;
  int rows = top.size();

  for (int layer = 0; layer < 2; layer++)
  {
    std::vector<glm::vec3> points;
    std::vector<glm::vec2> hem;
    std::vector<float> shade;
    for (int r = 0; r < rows; r++)
    {
      float along = (float)r / (rows - 1);
      float wide = glm::mix(0.34f, 0.30f, along);
      for (int c = 0; c < columns; c++)
      {
        float turn = c * 6.2831853f / columns;
        float down = 0.5f - 0.5f * std::cos(turn);
        float out = std::sin(turn);

        //The cloth hangs from the arm in folds that open towards the bottom
        float fold = 5.0f * along * along + 9.0f * along + 3.4f * down * (1.0f - along) + 0.8f * std::sin(down * 4.0f + along * 7.0f) - 1.5f;
        float wave = std::sin(fold + 1.2f * (1.0f - (float)(out > 0.0f)));
        float weight = WizardLayout::smooth(0.02f, 0.55f, down);
        float deep = 0.115f * wave * weight;

        glm::vec3 point = hand + glm::mix(top.at(r), bottom.at(r), down);
        float belly = std::pow(std::abs(out), 0.8f) * (1.0f - 0.45f * down);
        glm::vec3 across = glm::vec3(0.12f, 0.0f, 1.0f) * wide * belly;
        if (out < 0.0f)
        {
          across = -across;
        }
        float inwards = 1.0f;
        if (layer == 1)
        {
          inwards = 0.93f;
          point += glm::vec3(0.0f, -0.02f * std::cos(turn), 0.0f);
        }
        point += across * inwards + glm::vec3(0.3f * deep, -0.55f * deep * down, deep);
        point.x += 0.24f * along * along * along * std::sin(3.1415927f * std::min(1.0f, down * 1.04f));
        points.push_back(point);
        hem.push_back(glm::vec2((1.0f - along) * 1.55f, down * 2.45f));
        shade.push_back(0.34f * WizardLayout::smooth(0.1f, -1.0f, wave) * weight + 0.12f * WizardLayout::smooth(0.6f, 1.0f, down));
      }
    }

    if (layer == 0)
    {
      shape->setMaterial(WizardShape::CLOTH, 1.06f);
      shape->setPattern(hem);
      shape->setShade(shade);
      shape->setIsAlong(true);
      shape->addGrid(points, columns, true, false);
    }
    else
    {
      shape->setMaterial(WizardShape::LINING, 0.45f);
      shape->setIsAlong(true);
      shape->addGrid(points, columns, true, true);
    }
  }

  //The arm inside it
  shape->setMaterial(WizardShape::SKIN, 0.9f);
  shape->setIsAlong(false);
  glm::vec3 wrist = glm::vec3(-0.58f, 0.02f, -0.07f);
  glm::vec3 elbow = shoulder + glm::vec3(0.0f, -0.62f, -0.30f);
  std::vector<glm::vec3> arm = WizardShape::curve({ hand + glm::mix(wrist, elbow, 0.75f), hand + glm::mix(wrist, elbow, 0.35f), hand + wrist, hand + glm::vec3(-0.42f, 0.03f, 0.02f) }, 6);
  std::vector<float> thickness;
  for (int i = 0; i < (int)arm.size(); i++)
  {
    thickness.push_back(0.12f + 0.025f * WizardLayout::smooth(6.0f, 15.0f, i));
  }
  shape->addTube(arm, thickness, 20);
}

void WizardCostume::addHand()
{
  shape->setMaterial(WizardShape::SKIN, 1.16f);
  shape->setIsAlong(false);

  //The back of the hand
  std::vector<glm::vec3> palm = WizardShape::curve({ glm::vec3(-0.56f, 0.03f, -0.07f), glm::vec3(-0.44f, 0.04f, 0.0f), glm::vec3(-0.32f, 0.03f, 0.05f), glm::vec3(-0.20f, 0.02f, 0.08f) }, 6);
  std::vector<glm::vec3> points;
  const int columns = 28;
  for (int r = 0; r < (int)palm.size(); r++)
  {
    float along = (float)r / (palm.size() - 1);
    float tall = glm::mix(0.17f, 0.36f, WizardLayout::smooth(0.0f, 0.62f, along));
    float thick = glm::mix(0.135f, 0.125f, along);
    if (r == (int)palm.size() - 1)
    {
      tall = 0.02f;
      thick = 0.01f;
    }
    for (int c = 0; c < columns; c++)
    {
      float turn = c * 6.2831853f / columns;
      points.push_back(hand + palm.at(r) + glm::vec3(0.05f * std::cos(turn) * along, std::cos(turn) * tall, std::sin(turn) * thick));
    }
  }
  shape->addGrid(points, columns, true, false);

  //Four fingers around the staff
  const float heights[4] = { 0.285f, 0.095f, -0.090f, -0.262f };
  const float sizes[4] = { 0.092f, 0.098f, 0.093f, 0.080f };
  for (int i = 0; i < 4; i++)
  {
    float y = heights[i];
    float tuck = 0.02f * std::abs(i - 1.0f);
    std::vector<glm::vec3> finger = WizardShape::curve({ hand + glm::vec3(-0.38f + tuck, y * 0.92f + 0.05f, 0.055f), hand + glm::vec3(-0.27f, y + 0.065f, 0.180f), hand + glm::vec3(-0.10f, y + 0.040f, 0.240f), hand + glm::vec3(0.09f - tuck * 0.6f, y - 0.005f, 0.215f), hand + glm::vec3(0.205f - tuck, y - 0.045f, 0.09f), hand + glm::vec3(0.175f - tuck, y - 0.055f, -0.07f) }, 8);
    std::vector<float> thickness;
    for (int k = 0; k < (int)finger.size(); k++)
    {
      //Thicker at the joints
      float along = (float)k / (finger.size() - 1);
      float joint = std::exp(-std::pow((along - 0.22f) / 0.07f, 2.0f)) + 0.8f * std::exp(-std::pow((along - 0.60f) / 0.07f, 2.0f));
      thickness.push_back(sizes[i] * (0.93f + 0.13f * joint - 0.16f * WizardLayout::smooth(0.6f, 1.0f, along)));
    }
    shape->addTube(finger, thickness, 18);
  }

  //The thumb lies along the staff
  std::vector<glm::vec3> thumb = WizardShape::curve({ hand + glm::vec3(-0.40f, 0.20f, 0.03f), hand + glm::vec3(-0.30f, 0.40f, 0.09f), hand + glm::vec3(-0.17f, 0.55f, 0.13f), hand + glm::vec3(-0.08f, 0.72f, 0.12f), hand + glm::vec3(-0.05f, 0.82f, 0.10f) }, 7);
  std::vector<float> thickness;
  for (int k = 0; k < (int)thumb.size(); k++)
  {
    float along = (float)k / (thumb.size() - 1);
    float joint = std::exp(-std::pow((along - 0.52f) / 0.10f, 2.0f));
    thickness.push_back(0.100f * (0.94f + 0.12f * joint - 0.28f * WizardLayout::smooth(0.7f, 1.0f, along)));
  }
  shape->addTube(thumb, thickness, 18);
}

void WizardCostume::addStaff()
{
  //Old wood that curls round the ember at the top
  std::vector<glm::vec3> wood = WizardShape::curve({ glm::vec3(0.04f, -5.2f, 0.0f), glm::vec3(-0.06f, -4.2f, 0.0f), glm::vec3(-0.07f, -3.3f, 0.0f), glm::vec3(0.03f, -2.5f, 0.0f), glm::vec3(-0.03f, -1.6f, 0.0f), glm::vec3(0.02f, -0.8f, 0.0f), glm::vec3(0.0f, 0.0f, 0.0f),
    glm::vec3(-0.01f, 0.8f, 0.0f), glm::vec3(0.03f, 1.4f, 0.0f), glm::vec3(-0.03f, 1.78f, 0.0f), glm::vec3(-0.18f, 2.14f, 0.0f), glm::vec3(-0.22f, 2.54f, 0.02f), glm::vec3(-0.04f, 2.88f, 0.04f), glm::vec3(0.30f, 3.0f, 0.04f), glm::vec3(0.62f, 2.82f, 0.0f), glm::vec3(0.73f, 2.50f, -0.04f), glm::vec3(0.62f, 2.20f, -0.02f), glm::vec3(0.40f, 2.10f, 0.04f) }, 14);
  std::vector<float> thickness;
  for (int i = 0; i < (int)wood.size(); i++)
  {
    float along = (float)i / (wood.size() - 1);
    wood.at(i) += hand;
    thickness.push_back(0.5f * (0.25f - 0.03f * along + 0.024f * std::sin(along * 34.0f) + 0.016f * std::sin(along * 71.0f) - 0.13f * WizardLayout::smooth(0.72f, 1.0f, along)));
  }
  shape->setMaterial(WizardShape::WOOD, 1.0f);
  shape->setIsAlong(true);
  shape->addTube(wood, thickness, 22);

  //A twig that somebody broke off
  std::vector<glm::vec3> twig = WizardShape::curve({ hand + glm::vec3(0.0f, 1.18f, 0.02f), hand + glm::vec3(0.14f, 1.38f, 0.05f), hand + glm::vec3(0.19f, 1.55f, 0.07f), hand + glm::vec3(0.30f, 1.68f, 0.07f) }, 6);
  std::vector<float> thin;
  for (int i = 0; i < (int)twig.size(); i++)
  {
    thin.push_back(0.060f - 0.042f * i / (twig.size() - 1));
  }
  shape->addTube(twig, thin, 12);
}

void WizardCostume::addScreen()
{
  float unit = layout->unit;
  glm::vec3 corner = layout->toWorld(layout->frame);
  glm::vec3 end = layout->toWorld(layout->frame + layout->frameSize);

  shape->setMaterial(WizardShape::DEVICE, 1.0f);
  shape->addBox(glm::vec3(corner.x, end.y, -20.0f / unit), glm::vec3(end.x, corner.y, 0.0f));

  //Two straps hold it on the staff
  shape->setIsAlong(true);
  shape->setMaterial(WizardShape::METAL, 1.0f);
  for (int i = 0; i < 2; i++)
  {
    float y = layout->frame.y + 33.0f;
    if (i == 1)
    {
      y = layout->frame.y + layout->frameSize.y - 28.0f;
    }
    glm::vec3 center = layout->toDepth(glm::vec2(layout->hand.x, y), STAFF_DEPTH);
    std::vector<glm::vec3> points;
    const int columns = 28;
    for (int r = 0; r < 6; r++)
    {
      //In at the edges, so that it has some thickness
      float radius = 0.172f;
      if (r == 0 || r == 5)
      {
        radius = 0.10f;
      }
      float height = 0.075f * glm::clamp((r - 2.5f) / 1.5f, -1.0f, 1.0f);
      for (int c = 0; c < columns; c++)
      {
        float turn = c * 6.2831853f / columns;
        points.push_back(center + glm::vec3(std::cos(turn) * radius, height, std::sin(turn) * radius));
      }
    }
    shape->addGrid(points, columns, true, false);
    if (corner.x > center.x)
    {
      shape->addBox(glm::vec3(center.x + 0.10f, center.y - 0.072f, STAFF_DEPTH + 0.08f), glm::vec3(corner.x + 0.06f, center.y + 0.072f, STAFF_DEPTH + 0.16f));
    }
  }
}

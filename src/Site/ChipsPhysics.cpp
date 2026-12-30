#include "ChipsPhysics.h"

#include <algorithm>
#include <cmath>

const float ChipsPhysics::GRAVITY = 90.0f;
const float ChipsPhysics::FALL = 30.0f;
const float ChipsPhysics::CLOTH = 0.36f;
const float ChipsPhysics::CLAY = 0.42f;
const float ChipsPhysics::BRAKE = 0.36f * 90.0f;
const float ChipsPhysics::FLIP = 1.0f / (0.25f + 0.31f * 0.31f / 12.0f);
const float ChipsPhysics::WHEEL = 2.0f;
const float ChipsPhysics::HEIGHT = 0.31f;
const float ChipsPhysics::STEP = 1.0f / 120.0f;

void ChipsPhysics::setTable(glm::vec2 _size)
{
  table = _size;
}

void ChipsPhysics::setChips(std::vector<Chip> _chips)
{
  chips = _chips;
  contacts.clear();
  lastContacts.clear();
  restTime = 0.0f;
  isStill = false;
  grabbed = -1;
  for (int i = 0; i < chips.size(); i++)
  {
    chips.at(i).axis = chips.at(i).rotation * glm::vec3(0.0f, 1.0f, 0.0f);
  }
}

const std::vector<Chip>& ChipsPhysics::getChips()
{
  return chips;
}

bool ChipsPhysics::getIsStill()
{
  return isStill;
}

void ChipsPhysics::step()
{
  if (isStill == true)
  {
    return;
  }

  for (int i = 0; i < chips.size(); i++)
  {
    chips[i].delay -= STEP;
    chips[i].moved = glm::vec3(0.0f);
    chips[i].turned = glm::vec3(0.0f);
  }

  findContacts();
  keepPushes();

  float time = STEP / SUBSTEPS;
  for (int i = 0; i < SUBSTEPS; i++)
  {
    for (int j = 0; j < chips.size(); j++)
    {
      if (chips[j].delay <= 0.0f)
      {
        //The air holds a falling chip back
        chips[j].velocity.y = std::max(chips[j].velocity.y - GRAVITY * time, -FALL);
      }
    }
    pull(time);

    //Start from what held them up the last time
    for (int j = 0; j < contacts.size(); j++)
    {
      Contact &contact = contacts[j];
      push(contact, contact.normal * contact.push + contact.side * contact.sidePush + contact.across * contact.acrossPush);
    }
    solve(time, true);
    move(time);
    solve(time, false);
  }

  bounce();
  fallAsleep();
}

void ChipsPhysics::findContacts()
{
  lastContacts.swap(contacts);
  contacts.clear();

  for (int i = 0; i < chips.size(); i++)
  {
    if (chips[i].delay > 0.0f)
    {
      continue;
    }
    touchTable(i);
    touchRail(i);

    for (int j = i + 1; j < chips.size(); j++)
    {
      glm::vec3 between = chips[j].position - chips[i].position;
      if (chips[j].delay <= 0.0f && glm::dot(between, between) < 5.3f)
      {
        touchChips(i, j);
      }
    }
  }
}

void ChipsPhysics::touchTable(int _chip)
{
  const Chip &chip = chips[_chip];
  if (chip.position.y > 1.6f)
  {
    return;
  }

  glm::vec3 right = chip.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
  glm::vec3 front = chip.rotation * glm::vec3(0.0f, 0.0f, 1.0f);
  for (int i = 0; i < SAMPLES * 2; i++)
  {
    float angle = (i / 2) * 6.2831853f / SAMPLES;
    float side = (i % 2) - 0.5f;
    glm::vec3 point = chip.position + right * std::cos(angle) + front * std::sin(angle) + chip.axis * side * HEIGHT;
    if (point.y < 0.02f + std::max(0.0f, -chip.velocity.y) * STEP)
    {
      addContact(_chip * 1000000 + i, _chip, -1, point, glm::vec3(0.0f, 1.0f, 0.0f), point.y);
    }
  }
}

void ChipsPhysics::touchRail(int _chip)
{
  Chip &chip = chips[_chip];
  glm::vec2 inner = table - 1.0f;
  glm::vec2 place = glm::vec2(chip.position.x, chip.position.z) / inner;
  float away = glm::length(place);
  if (away < 0.97f)
  {
    chip.isInside = true;
  }
  if (away < 0.9f || chip.isInside == false)
  {
    return;
  }

  glm::vec2 slope = place / inner / away;
  glm::vec3 normal = glm::vec3(-slope.x, 0.0f, -slope.y) / glm::length(slope);
  addContact(_chip * 1000000 + 100, _chip, -1, chip.position - normal, normal, (1.0f - away) / glm::length(slope));
}

void ChipsPhysics::touchChips(int _first, int _second)
{
  //Far enough apart that they can't meet in this step
  const Chip &chip = chips[_first];
  const Chip &other = chips[_second];
  glm::vec3 between = chip.position - other.position;
  glm::vec3 speed = chip.velocity - other.velocity;
  float margin = 0.02f + glm::length(speed) * STEP;
  float tilt = std::sqrt(std::max(0.0f, 1.0f - chip.axis.y * chip.axis.y)) + std::sqrt(std::max(0.0f, 1.0f - other.axis.y * other.axis.y));
  if (std::abs(between.y) > HEIGHT * 1.05f + tilt + margin)
  {
    return;
  }

  int key = _first * 1000000 + (_second + 1) * 1000;
  touchSamples(_first, _second, key, margin);
  touchSamples(_second, _first, key + 500, margin);
}

void ChipsPhysics::touchSamples(int _first, int _second, int _key, float _margin)
{
  //Points around the first chip, against the round body of the second
  const Chip &chip = chips[_first];
  const Chip &other = chips[_second];
  glm::vec3 right = chip.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
  glm::vec3 front = chip.rotation * glm::vec3(0.0f, 0.0f, 1.0f);
  glm::vec3 between = chip.position - other.position;
  float height = glm::dot(between, other.axis);
  bool isFlat = std::abs(glm::dot(chip.axis, other.axis)) > 0.985f;

  glm::vec3 towards = -between - chip.axis * glm::dot(-between, chip.axis);
  float distance = glm::length(towards);

  for (int i = 0; i < SAMPLES * 2 + 2; i++)
  {
    glm::vec3 arm;
    if (i < SAMPLES * 2)
    {
      float angle = (i / 2) * 6.2831853f / SAMPLES;
      arm = right * std::cos(angle) + front * std::sin(angle);
    }
    else
    {
      if (distance < 0.05f)
      {
        break;
      }
      arm = towards / distance;
    }
    glm::vec3 point = chip.position + arm + chip.axis * ((i % 2) - 0.5f) * HEIGHT;

    glm::vec3 local = point - other.position;
    float up = glm::dot(local, other.axis);
    glm::vec3 out = local - other.axis * up;
    float reach = glm::length(out);
    float above = std::abs(up) - HEIGHT * 0.5f;
    float beside = reach - 1.0f;
    if (above > _margin || beside > std::min(_margin, 0.12f))
    {
      continue;
    }

    //One on top of the other only touch with their faces, and two side by side only with their edges
    bool isFace = above > beside;
    if (isFlat == true)
    {
      isFace = std::abs(height) > HEIGHT * 0.6f;
    }

    if (isFace == true)
    {
      if (beside > 0.0f)
      {
        continue;
      }
      float side = 1.0f;
      if (up < 0.0f)
      {
        side = -1.0f;
      }
      if (isFlat == true)
      {
        side = 1.0f;
        if (height < 0.0f)
        {
          side = -1.0f;
        }
        above = up * side - HEIGHT * 0.5f;
        if (above > _margin || above < -HEIGHT * 0.7f)
        {
          continue;
        }
      }
      addContact(_key + i, _first, _second, point, other.axis * side, above);
    }
    else
    {
      if (above > 0.0f || reach < 0.05f)
      {
        continue;
      }
      addContact(_key + i, _first, _second, point, out / reach, beside);
    }
  }
}

void ChipsPhysics::addContact(int _key, int _first, int _second, glm::vec3 _point, glm::vec3 _normal, float _separation)
{
  Contact contact;
  contact.key = _key;
  contact.first = _first;
  contact.second = _second;
  contact.normal = _normal;
  contact.separation = _separation;
  contact.firstArm = _point - chips[_first].position;
  contact.secondArm = glm::vec3(0.0f);
  if (_second >= 0)
  {
    contact.secondArm = _point - chips[_second].position;
  }

  glm::vec3 helper = glm::vec3(1.0f, 0.0f, 0.0f);
  if (std::abs(_normal.x) > 0.7f)
  {
    helper = glm::vec3(0.0f, 0.0f, 1.0f);
  }
  contact.side = glm::normalize(glm::cross(_normal, helper));
  contact.across = glm::cross(_normal, contact.side);
  contact.normalMass = getMass(contact, contact.normal);
  contact.sideMass = getMass(contact, contact.side);
  contact.acrossMass = getMass(contact, contact.across);
  contact.hit = glm::dot(getSlip(contact), _normal);
  contacts.push_back(contact);
}

void ChipsPhysics::keepPushes()
{
  //Both lists are in the order of their keys
  int last = 0;
  for (int i = 0; i < contacts.size(); i++)
  {
    while (last < lastContacts.size() && lastContacts[last].key < contacts[i].key)
    {
      last++;
    }
    if (last < lastContacts.size() && lastContacts[last].key == contacts[i].key)
    {
      const Contact &before = lastContacts[last];
      glm::vec3 slide = before.side * before.sidePush + before.across * before.acrossPush;
      contacts[i].push = before.push;
      contacts[i].sidePush = glm::dot(slide, contacts[i].side);
      contacts[i].acrossPush = glm::dot(slide, contacts[i].across);
    }
  }
}

void ChipsPhysics::solve(float _time, bool _isSoft)
{
  for (int i = 0; i < contacts.size(); i++)
  {
    Contact &contact = contacts[i];
    const Chip &chip = chips[contact.first];
    glm::vec3 moved = chip.moved + glm::cross(chip.turned, contact.firstArm);
    float friction = CLOTH;
    if (contact.second >= 0)
    {
      const Chip &other = chips[contact.second];
      moved -= other.moved + glm::cross(other.turned, contact.secondArm);
      friction = CLAY;
    }

    //Not there yet: only slow down enough to arrive. Too deep: come out gently
    float gap = contact.separation + glm::dot(moved, contact.normal);
    float wanted = 0.0f;
    float mass = 1.0f;
    float give = 0.0f;
    if (gap > 0.0f)
    {
      wanted = gap / _time;
    }
    else if (_isSoft == true)
    {
      wanted = std::max((gap + 0.004f) * 38.0f, -5.0f);
      wanted = std::min(wanted, 0.0f);
      mass = 0.86f;
      give = 0.14f;
    }

    float change = -contact.normalMass * mass * (glm::dot(getSlip(contact), contact.normal) + wanted) - give * contact.push;
    float before = contact.push;
    contact.push = std::max(before + change, 0.0f);
    push(contact, contact.normal * (contact.push - before));

    glm::vec3 slip = getSlip(contact);
    glm::vec2 slide = glm::vec2(contact.sidePush - contact.sideMass * glm::dot(slip, contact.side), contact.acrossPush - contact.acrossMass * glm::dot(slip, contact.across));
    float length = glm::length(slide);
    if (length > friction * contact.push)
    {
      slide *= friction * contact.push / length;
    }
    push(contact, contact.side * (slide.x - contact.sidePush) + contact.across * (slide.y - contact.acrossPush));
    contact.sidePush = slide.x;
    contact.acrossPush = slide.y;
  }
}

void ChipsPhysics::bounce()
{
  for (int i = 0; i < contacts.size(); i++)
  {
    Contact &contact = contacts[i];
    if (contact.hit > -9.0f || contact.push <= 0.0f)
    {
      continue;
    }
    float change = -contact.normalMass * (glm::dot(getSlip(contact), contact.normal) + 0.10f * contact.hit);
    float before = contact.push;
    contact.push = std::max(before + change, 0.0f);
    push(contact, contact.normal * (contact.push - before));
  }
}

void ChipsPhysics::push(Contact &_contact, glm::vec3 _amount)
{
  Chip &chip = chips[_contact.first];
  chip.velocity += _amount;
  chip.spin += turnEasily(chip, glm::cross(_contact.firstArm, _amount));
  if (_contact.second >= 0)
  {
    Chip &other = chips[_contact.second];
    other.velocity -= _amount;
    other.spin -= turnEasily(other, glm::cross(_contact.secondArm, _amount));
  }
}

void ChipsPhysics::pull(float _time)
{
  if (grabbed < 0)
  {
    return;
  }

  //A spring from the finger to where it took hold, not strong enough to throw a chip off the table
  Chip &chip = chips[grabbed];
  glm::vec3 arm = chip.rotation * grabArm;
  glm::vec3 speed = chip.velocity + glm::cross(chip.spin, arm);
  glm::vec3 force = (grabTarget - chip.position - arm) * 500.0f - speed * 38.0f;
  float strength = glm::length(force);
  if (strength > 1500.0f)
  {
    force *= 1500.0f / strength;
  }
  force.y *= 0.3f;
  chip.velocity += force * _time;
  chip.spin += turnEasily(chip, glm::cross(arm, force * _time)) * 0.35f;
}

void ChipsPhysics::move(float _time)
{
  for (int i = 0; i < chips.size(); i++)
  {
    Chip &chip = chips[i];
    if (chip.delay > 0.0f)
    {
      continue;
    }
    chip.position += chip.velocity * _time;
    chip.moved += chip.velocity * _time;
    chip.turned += chip.spin * _time;
    glm::quat turn = glm::quat(0.0f, chip.spin.x, chip.spin.y, chip.spin.z) * chip.rotation;
    chip.rotation = glm::normalize(chip.rotation + turn * (0.5f * _time));
    chip.axis = chip.rotation * glm::vec3(0.0f, 1.0f, 0.0f);
  }
}

void ChipsPhysics::fallAsleep()
{
  bool isMoving = grabbed >= 0;
  for (int i = 0; i < chips.size(); i++)
  {
    Chip &chip = chips[i];

    //Clay rattles, and stops soon
    chip.spin *= 0.992f;
    float speed = glm::dot(chip.velocity, chip.velocity) + glm::dot(chip.spin, chip.spin);
    if (speed < 1.0f)
    {
      chip.velocity *= 0.85f;
      chip.spin *= 0.85f;
    }
    if (chip.delay > 0.0f || speed > 0.02f)
    {
      isMoving = true;
    }
  }

  restTime += STEP;
  if (isMoving == true)
  {
    restTime = 0.0f;
  }
  if (restTime > 0.15f)
  {
    stop();
  }
}

void ChipsPhysics::stop()
{
  isStill = true;
  grabbed = -1;
  for (int i = 0; i < chips.size(); i++)
  {
    chips[i].velocity = glm::vec3(0.0f);
    chips[i].spin = glm::vec3(0.0f);
  }
}

glm::vec3 ChipsPhysics::turnEasily(const Chip &_chip, glm::vec3 _amount)
{
  return _amount * FLIP + _chip.axis * (glm::dot(_chip.axis, _amount) * (WHEEL - FLIP));
}

float ChipsPhysics::getMass(const Contact &_contact, glm::vec3 _direction)
{
  const Chip &chip = chips[_contact.first];
  glm::vec3 turn = glm::cross(_contact.firstArm, _direction);
  float ease = 1.0f + glm::dot(turn, turnEasily(chip, turn));
  if (_contact.second >= 0)
  {
    turn = glm::cross(_contact.secondArm, _direction);
    ease += 1.0f + glm::dot(turn, turnEasily(chips[_contact.second], turn));
  }
  return 1.0f / ease;
}

glm::vec3 ChipsPhysics::getSlip(const Contact &_contact)
{
  const Chip &chip = chips[_contact.first];
  glm::vec3 slip = chip.velocity + glm::cross(chip.spin, _contact.firstArm);
  if (_contact.second >= 0)
  {
    const Chip &other = chips[_contact.second];
    slip -= other.velocity + glm::cross(other.spin, _contact.secondArm);
  }
  return slip;
}

void ChipsPhysics::grab(int _chip, glm::vec3 _point)
{
  if (_chip < 0 || _chip >= chips.size())
  {
    return;
  }
  grabbed = _chip;
  grabTarget = _point;
  grabArm = glm::inverse(chips.at(_chip).rotation) * (_point - chips.at(_chip).position);
  isStill = false;
  restTime = 0.0f;
}

void ChipsPhysics::drag(glm::vec3 _point)
{
  grabTarget = _point;
}

void ChipsPhysics::release()
{
  grabbed = -1;
}

void ChipsPhysics::knock(float _strength)
{
  //Everything on the table hops, a little to one side
  for (int i = 0; i < chips.size(); i++)
  {
    float turn = i * 2.39996f;
    chips[i].velocity += glm::vec3(std::cos(turn) * 0.18f, 1.0f, std::sin(turn) * 0.18f) * _strength;
    chips[i].spin += glm::vec3(std::sin(turn * 1.7f), 0.0f, std::cos(turn * 1.3f)) * _strength * 0.12f;
  }
  isStill = false;
  restTime = 0.0f;
}

bool ChipsPhysics::isHit(const Chip &_chip, glm::vec3 _from, glm::vec3 _direction, float &_distance)
{
  glm::vec3 offset = _from - _chip.position;
  float along = glm::dot(offset, _direction);
  if (glm::dot(offset, offset) - along * along > 1.03f)
  {
    return false;
  }

  //Inside the endless cylinder, and between the two faces
  float up = glm::dot(offset, _chip.axis);
  float rise = glm::dot(_direction, _chip.axis);
  glm::vec3 across = offset - _chip.axis * up;
  glm::vec3 slope = _direction - _chip.axis * rise;
  float a = glm::dot(slope, slope);
  float b = glm::dot(across, slope);
  float c = glm::dot(across, across) - 1.0f;
  float enter = -1.0e9f;
  float leave = 1.0e9f;
  if (a > 1.0e-7f)
  {
    float root = b * b - a * c;
    if (root < 0.0f)
    {
      return false;
    }
    root = std::sqrt(root);
    enter = (-b - root) / a;
    leave = (-b + root) / a;
  }
  else if (c > 0.0f)
  {
    return false;
  }
  if (std::abs(rise) > 1.0e-7f)
  {
    float bottom = (-HEIGHT * 0.5f - up) / rise;
    float top = (HEIGHT * 0.5f - up) / rise;
    enter = std::max(enter, std::min(bottom, top));
    leave = std::min(leave, std::max(bottom, top));
  }
  else if (std::abs(up) > HEIGHT * 0.5f)
  {
    return false;
  }

  _distance = enter;
  return enter < leave && enter > 0.0f;
}

int ChipsPhysics::findChip(glm::vec3 _from, glm::vec3 _direction, float &_distance)
{
  int nearest = -1;
  _distance = 1.0e9f;
  for (int i = 0; i < chips.size(); i++)
  {
    float distance = 0.0f;
    if (isHit(chips[i], _from, _direction, distance) && distance < _distance)
    {
      _distance = distance;
      nearest = i;
    }
  }
  return nearest;
}

bool ChipsPhysics::isHidden(glm::vec3 _from, glm::vec3 _to, int _chip)
{
  glm::vec3 direction = _to - _from;
  float length = glm::length(direction);
  direction /= length;
  for (int i = 0; i < chips.size(); i++)
  {
    float distance = 0.0f;
    if (i != _chip && isHit(chips[i], _from, direction, distance) && distance < length)
    {
      return true;
    }
  }
  return false;
}

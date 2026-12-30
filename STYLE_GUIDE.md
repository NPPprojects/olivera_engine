# Olivera Engine style guide

How the code in this repo is written, so that new code looks and reads like the rest of it. Every rule comes from the existing source. Where the source does something two ways, the guide says which one to use for new code.

Two rules come before all the others:

1. **Match the file you are in.** If a file differs from this guide, follow the file.
2. **Don't restyle code you aren't changing.** No re-indenting, renaming or typo fixing along the way.

## Which code to copy from

| Code | Copy its style? |
|---|---|
| Engine: `SoundSource` (component), `Sound` (resource), `CurrentCamera` (plain class)<br>Game: `Flashlight` (component), `GameObject` (plain class), `LowPoly` (scene) | Yes. None of them follows every rule, so in a new file this guide wins |
| `Mesh`, `Model`, `ShaderProgram`, `Loader`, `FPSCamera` | Only when editing those files. They follow the LearnOpenGL tutorials: some `if` bodies have no braces, many parameters have no `_`, and comments are long and lower case |
| `BoxCollider`, `StaticModelCollider`, `InputManager` | No. They aren't in `CMakeLists.txt`, and need headers that aren't in the repo |
| `stb_image.h`, `tribox.cpp`, everything in `contrib` | No. Third-party code, leave it as it is |

## Files

- One class per pair of files, named after the class: `SoundSource.h` and `SoundSource.cpp`. The engine is in `src/olivera`, the game in `src/TestScreen`, without subfolders.
- Every function and constant belongs to a class. Function bodies go in the `.cpp`, even one-line getters. Only templates and empty destructors stay in the header.
- A file starts with its include guard or its includes, without a comment for author, date or licence.
- A small struct that serves one class goes above it in the engine, like `Attenuation` in `Light.h`, and inside it in the game, like `KeyHeld` in `BoxInputManager.h`.
- Add both files to `CMakeLists.txt` by hand, as a pair with a blank line around it: engine files under `add_library(olivera`, game files under `add_executable(TestScreen`. Add an engine header to `olivera.h` too if games use the class. New entries go at the end.
- A new engine header gets an include guard named like `OLIVERA_CURRENTCAMERA_H`, not `#pragma once`. Most older headers have none, so a `.cpp` that gets one twice, directly or through another header, doesn't compile. Add a guard to a header before another header includes it.

### Includes

Headers from the same folder use quotes and no path, like `"Core.h"`. Everything else uses angle brackets.

**In a `.cpp`:** its own header and other engine headers, then libraries like `<GL/glew.h>`, then standard headers. Blank lines between the groups are optional.

```cpp
#include "SoundSource.h"
#include "Core.h"
#include "Entity.h"
#include "Transform.h"
#include "CurrentCamera.h"

#include "Sound.h"
#include "ResourceManager.h"

#include <iostream>
```

**In a new header:** only what the declarations need, starting with the base class, then libraries, then standard headers. Most older headers include more than that. Forward declare other engine classes inside the namespace, with a blank line between them. `Core` and `Entity` already come with `Component.h`.

```cpp
namespace olivera
{
  class ShaderProgram;

  class VertexArray;
```

**In the game:** a header includes the whole engine with `#include <olivera/olivera.h>`, so its `.cpp` doesn't have to. Game headers have no guard and never include each other. `CameraInputManager.h` forward declares `class FPSCamera;`, and its `.cpp` includes `FPSCamera.h`.

## Formatting

- Indent with 2 spaces. Some files still have tabs (`VertexArray`, `Transform.cpp`, `CameraInputManager`, `Resource`, `ResourceManager`), and `RoomDemo.cpp` uses 3 spaces. Match those when you edit them, but don't start new files that way.
- Braces go on their own line for everything: namespaces, classes, functions, `if`, `else` and loops. Use them for single statements too. Only an empty destructor stays on one line: `virtual ~Resource() {}`.
- Put a space after `if`, `for` and `while`, after commas and around operators. Leave none inside brackets or before `<`: `std::weak_ptr<Core>`.
- Leave one blank line between functions. Inside a function, use blank lines to separate steps, but not right after `{` or before `}`.
- There is no line limit. Keep a declaration, a GL call or a `glm` expression on one line, even a long one. If you do break it, indent the rest by 2 spaces.
- Pointers and `const` references sit against the type: `const char* _texturePath`, `const glm::vec3& _offset`. Other references sit against the name: `std::vector<std::shared_ptr<Entity>> &_lightEntities`.
- Write `std::` out in full, and `olivera::` too in game code. There is no `using namespace` anywhere.
- Write floats as `1.0f`.
- `case` lines up with `switch`, and its body goes 2 further in.

Engine classes are inside `namespace olivera`, and every level is indented. A function sits 2 further in than its comment:

```cpp
namespace olivera
{
  /******************************************************
  @brief Resource derived class for playing audio files

  *******************************************************/
  class Sound : public Resource
  {
    public:
     
      /*******************************************
      @brief Constructor that calls load function.

      @param std::string path to file

      ********************************************/
        Sound(std::string _path);
```

Game classes have no namespace, and `public:` and `private:` line up with the class:

```cpp
class Flashlight : public olivera::Component
{

public:
  void onInitialise();

  void onTick();
```

`public:` always comes before `private:`.

## Naming

| What | Style | Examples |
|---|---|---|
| Classes and their files | PascalCase | `MeshRenderer`, `ShadowsFBO` |
| Functions | camelCase, starting with a verb | `getDeltaTime`, `setFrameBuffer`, `loadCubemap` |
| Component events | `on` + event | `onInitialise`, `onTick`, `onDisplay` |
| Parameters | `_` + camelCase, with the name of the member they set | `_windowWidth`, `_lightPos` |
| Members and local variables | camelCase, no prefix | `lastPosition`, `bufferData` |
| Flags | camelCase, some with `is` in front | `running`, `isPlaying`, `isMouseMoving` |
| OpenGL vertex arrays, buffers and framebuffers | Capitals, inside longer names too | `VAO`, `VBO`, `FBO`, `getVAO` |
| OpenGL textures and render buffers | camelCase, like other members | `textureColorBuffer`, `depthCubemap` |
| Enum values | Capitals | `FORWARD`, `LEFTSHIFT` |

- The getter and setter of a flag keep its whole name: `setIsPlaying` for `isPlaying`.
- Use the names the code already has for the same thing. In a component, `core` is the engine, `entitySelf` the entity it belongs to, `transform` and `shader` are what they say, `mesh` is a `VertexArray` and `cameraContext` a `CurrentCamera`. In a scene the engine is called `engine`.
- Spell with British `-ise` (`onInitialise`), but write `Color` and `center`.
- Some names have typos (`isVisable`, `getVerticiesCount`, `objectResouces`), and some functions and game members start with a capital (`DrawBox`, `GetEntities`, `ProcessKeyboard`, `Keys`). Use them as they are, and don't copy the pattern into new names.

## Comments

### Doc boxes

In engine headers, each class, struct and function has a Doxygen comment in a box of stars. (`Scene`, `Skybox`, `Loader` and a few single functions don't have theirs yet.) The `.cpp` doesn't repeat them, and game code has none.

```cpp
      /*******************************************
      @brief Adds an entity to the entity vector.

      @return pointer to the entity.

      ********************************************/
        std::shared_ptr<Entity> addEntity();
```

- **Size:** the top line ends one character after the longest line of text, and the bottom line is one longer than the top. (Older boxes vary by a character or two.) Wrap the text at about 80 characters.
- **`@brief`** comes first, with a capital letter. Getters and setters read `@brief Getter for the scale vector` and `@brief Setter for specularColor`.
- **More explanation**, if it helps, starts with a `*` directly in front of its first word.
- **`@param`** gives the type and what it is, without the `_`: `@param std::string path to file`.
- **`@return`** says what comes back.
- Put a blank line between these parts, but not between two `@param` lines, and one before the closing stars.
- Leave out full stops at the end. Older boxes are split on this.

### Private members

In engine headers, everything after `private:` sits between two full-width lines of stars. Private functions come first, each with a doc box. Then each variable has a `//!<` comment on the same line, pushed right so that all the comments end together, one character before the stars do:

```cpp
    private:
    /********************************************************************************************/

      glm::mat4 view;                                                    //!<Camera's view matrix
      glm::mat4 projection;                                        //!<Camera's projection matrix
      glm::vec4 viewport;                                      //!< Camera's viewport coordinates
    
      std::shared_ptr<PostProcessing> framebuffer;                      //!< Camera's framebuffer

    /********************************************************************************************/
```

Make the stars wide enough to leave about 15 spaces or more in front of every comment. Write `//!< ` with a space, and not `//</`, which Doxygen ignores. Game classes have neither the stars nor the comments.

### Inside functions

Most functions need no comment. Where one helps, say what the next step does, on its own line above it, with a capital letter and no full stop. The code writes these with and without a space. In a new file leave it out:

```cpp
      //Set the main Viewport
```

`PostProcessing.cpp`, `ShadowsFBO.cpp` and the tutorial classes mostly use a space and lower case instead: `// create depth cubemap texture`. Keep to that there. A closing brace never gets a comment.

## How classes are built

### Components

Components are the features of an entity. They inherit from `Component` and use its events, written without `virtual` or `override`:

| Event | When it runs | Use it to |
|---|---|---|
| `onInitialise(...)` | Once, from `addComponent`, with up to 4 parameters | Set the members. Components have no constructor |
| `onStart()` | Once, right before the component's first `onTick()` | Read the entity's starting position. Scenes set it after adding the components, so `onInitialise` is too early |
| `onTick()` | Every frame | Move things and read input |
| `onShadowDisplay()` | Every frame, while drawing the depth map | Draw into the depth map |
| `onDisplay()` | Every frame, once per camera | Draw |

- All functions of a component are `public:`, helpers too.
- Multiply movement by `getDeltaTime()`, as `CameraInputManager` and `FPSCamera` do.
- Read input through `getKeyboard()` and `getMouse()` of `core`. Keys are scancodes: `SDL_SCANCODE_W`, not `SDLK_w`. Check the whole list, because several keys can arrive in the same frame, and a key that is held down is reported again and again.
- `getComponent` and `load` throw if they find nothing, so don't check what they return. Add what a component needs before the component itself.

### Resources

Resources are files loaded from disk. They inherit from `Resource`, and their constructor takes a `std::string _path` and loads the file. Each one is created with a name and a path, usually by the scene, and `ResourceManager` stores both in it. Everything else loads it by that name:

```cpp
    sound = core.lock()->getResources()->load<Sound>(_name);
```

A component that sets uniforms on a `GameObject` takes that object's `ResourceManager` as its last parameter and loads the shader from there, as `Light` does. Each `GameObject` has its own copy of its shaders. A component with a fixed mesh and shader of its own, like `Collision` and `Skybox`, creates them in a `ResourceManager` member. Everything else comes from `core`.

Images are loaded with `stb_image.h`, whose code is already in `stb_image.cpp`. Call `stbi_set_flip_vertically_on_load` before every `stbi_load`: it stays the way the last class set it.

### Ownership

- `Core`, `Entity` and `ResourceManager` own things with `std::shared_ptr`, created with `std::make_shared`. A scene and a `GameObject` go in a `std::unique_ptr`, created with `std::make_unique`. There is no `new` in the code.
- A component keeps `std::weak_ptr` members to everything it only uses. It gets them in `onInitialise`, and calls `.lock()->` each time it needs one:

```cpp
    entitySelf = getEntity();
    core = getCore();
    transform = entitySelf.lock()->getComponent<Transform>();
```

### Habits

- Set members in the body of `onInitialise` or the constructor, not in an initialiser list. Constants get their value where they are declared: `const float nearPlane = 1.0f;`.
- Getters return by value and aren't `const`. Strings, smart pointers and `glm` types are passed by value too. Lists of entities are passed by reference.
- Compare flags with `true`: `if (isPlaying == true)`. Use `!` for the opposite, for failures and for lists that aren't empty: `if (!isColliding(_position, _size))`, `if (!core->device)`, `if (!gameObjects.empty())`. There is no `== false`.
- Use `nullptr` for smart pointers, and `NULL` when talking to a C library such as OpenGL, SDL or OpenAL.
- Spell types out. `auto` is only for loops: `for (auto it : entities)`.
- When you need the index, use `for (int i = 0; i < texture.size(); i++)` with `.at(i)`.
- Cast the short way: `(float)resolution`.
- There are no ternaries (`? :`), lambdas, `using` or `typedef`. Write them out.

### Errors

- If the program can't go on, `throw std::exception();`. Nothing catches it, so it ends the program. If you can say what went wrong, print it first, as `Sound::loadOggFile` does.
- A missing texture, shader or model doesn't end the program. Print it with `std::cout` and carry on, for new kinds of assets too. (Missing sounds and `.data` files do end it.)

```cpp
      std::cout << "Texture failed to load at path: " << _path << std::endl;
```

- Shader, framebuffer and model errors start with `ERROR::` and the area in capitals: `ERROR::FRAMEBUFFER:: Framebuffer is not complete!`

### OpenGL

Drawing follows the same order every time: use the shader, set the uniforms through `ShaderProgram`, bind, draw, then unbind. Call `useShader()` before setting a uniform even if you don't draw, because the `set` functions write to whichever shader is in use.

```cpp
      shader.lock()->useShader();
      glBindVertexArray(mesh.lock()->getVAO());
      glDrawArrays(GL_LINES, 0, mesh.lock()->getVerticiesCount());
      glBindVertexArray(0);
      glUseProgram(0);
```

## Scenes

A scene inherits from `olivera::Scene` and builds everything in `sceneSetup()`. `LowPoly.cpp` is the model:

1. **Engine:** `olivera::Core::initialise(windowWidth, windowHeight)`, then `loadingScreen`.
2. **Resources**, grouped by kind. Shaders, models and sounds start and end with a line of stars and their name in capitals, even for a single one. Textures, meshes and anything new get a short comment, like `//Texture Resources`. Wrap both arguments of `create` in `std::string(...)`.

```cpp
  /**********************************************************SOUND RESOURCES*************************************************************************/

  engine->getResources()->create<olivera::Sound>(std::string("Horn"), std::string("../resources/sound/dixie_horn1.ogg"));

  /**********************************************************SOUND RESOURCES*************************************************************************/
```

3. **Cameras**, before anything that is drawn. Each gets `Transform`, `FPSCamera`, `CameraInputManager` and `Flashlight`. Call `setViewport` before `setFrameBuffer`, which takes its size from it.
4. **Entities**, one at a time under a comment with their name. `Transform` is the first component, and only the skybox has none. Write the full type for every variable, and set positions and scales after adding the components.

```cpp
  //LightCube2
  std::shared_ptr<olivera::Entity> cube2 = engine->addEntity();
  std::shared_ptr<olivera::Transform> shapeTransform2 = cube2->addComponent<olivera::Transform>();
  std::shared_ptr<olivera::MeshRenderer> mr1 = cube2->addComponent<olivera::MeshRenderer>(TextureContainer, "ColoredCubeMesh", "cubeShader1");
```

5. **Models with lights and shadows** use `GameObject`, between two lines of stars with the scene's name in capitals, like `ISLAND DEMO`. Call `addLight` right after creating one. It has to exist until the scene ends, so keep it in a local variable:

```cpp
  std::unique_ptr<GameObject> samus = std::make_unique<GameObject>(engine, "ShadowShader", "depthShader", "Samus");
  samus->addLight(lightSources, cameraEntities);
  samus->getTransform()->setPosition(glm::vec3(0.0f, 0.0f, 0.0f));
  samus->getTransform()->setScale(glm::vec3(0.4f));
```

6. **`engine->start()`**, which runs until the player leaves the scene. Don't add entities or components after that.

Write sizes and viewports for the window the scene asks for. The engine scales the picture if the real window is smaller or larger.

`main.cpp` runs the scenes: create one with `std::make_unique`, call `onInitialise(windowWidth, windowHeight)`, then `sceneSetup()`.

## Shaders, models and other assets

- **Paths** start from the `bin` folder with `../resources/`. Use `/`, never `\`, match upper and lower case exactly, and leave no space at the end. Windows forgives most of that, macOS only wrong upper and lower case.
- **Folders:** textures are in `resources/textures`, sounds (`.ogg` only) in `resources/sound`. An `.obj` model goes in a folder in `resources/objects`, together with its `.mtl` file and textures.
- **A shader program** is a `.txt` file in `resources/shaders` with the paths of its `.vert`, `.frag` and, if it has one, `.geo` file, one per line in that order. Those files share a name and are in `resources/shaders/VertFragFiles`. The name of the resource ends in `Shader`.
- **GLSL** starts with `#version 330 core` and is indented with 4 spaces. The C++ rules for parameters, floats and `if` don't apply: write `fragPos`, `1.0` and `if(`.
- **Shader names:** the engine sets uniforms by name, and a wrong name gives no error. Reuse `aPos`, `aNormal` and `aTexCoords` for inputs, `FragPos`, `Normal` and `TexCoords` between stages, `FragColor` for the output, and `model`, `view`, `projection`, `viewPos`, `texture0`, `texture1`, `material`, `pointLight`, `pointLights`, `shadows`, `depthMap` and `far_plane` for uniforms. A shader for the depth map also gets `lightPos` and `shadowMatrices`. A post-processing shader reads the picture from `screenTexture`.
- **Inputs** have a fixed `layout (location = N)`. The position is 0. A model's normals are 1 and its texture coordinates 2. For a `.data` file the numbers follow the order of its attributes.
- **A `.data` file** in `resources/objects` holds a simple shape. The first line has the number of attributes, the number of vertices, the floats per vertex, and then the size of each attribute. The second has the total number of floats. The floats follow, one vertex per line with spaces between them. Commas, an `f` as in `0.5f`, or a wrong total break the shape without an error. `TexturedCube.data` starts with `2 36 5 3 2` and `180`.

## Windows and macOS

The engine is meant to build on both, but their compilers and OpenGL drivers don't accept the same things. If you can only test on one of them, check this list:

- **Forward declarations** are not enough where a template uses the class, like `GetEntities` in `Core.h`, or where `std::make_shared` creates one. Include its header, or move the code to the `.cpp`. Newer compilers let some of this through, older versions of Xcode don't.
- **References** that aren't `const` can't take a temporary value like `std::string("Horn")`. Make them `const` unless the function changes them.
- **Standard functions** need their header, like `<cstring>` for `std::strcmp`, even if the code compiles without it. Each system brings in different ones by accident.
- **OpenGL:** macOS stops at 4.1. The engine asks for a 3.3 core profile there, in which old calls like `glBegin` still compile but draw nothing.
- **GLSL:** Apple's compiler accepts no `;` after a function.
- **Texture units:** two samplers of different types, like `sampler2D` and `samplerCube`, can't share one. The draw call fails.
- **Geometry shaders** are slow on macOS, and each draw call adds to it. Draw as much as possible at once, as `Model` does for shadows.
- **Code for one system** goes in `#ifdef __APPLE__` or `#ifdef _WIN32`.

## Example: a new component

`Follow` doesn't exist in the engine. It shows how a component is put together.

`src/olivera/Follow.h`

```cpp
#ifndef OLIVERA_FOLLOW_H
#define OLIVERA_FOLLOW_H

#include "Component.h"

#include <memory>

namespace olivera
{
  class Transform;

  /**************************************************************
  @brief Component derived class to move an entity after another

  *Moves in a straight line and stops on the target

  ***************************************************************/
  class Follow : public Component
  {
    public:

      /*************************************************
      @brief Initialise with the entity to move towards

      @param std::shared_ptr<Entity> target
      @param float units moved per second

      **************************************************/
        void onInitialise(std::shared_ptr<Entity> _target, float _speed);

      /*******************************************
      @brief Move closer to the target every tick

      ********************************************/
        void onTick();

      /******************************
      @brief Getter for speed

      @return units moved per second

      *******************************/
        float getSpeed();

      /***********************************
      @brief Setter for speed

      @param float units moved per second

      ************************************/
        void setSpeed(float _speed);

    private:
    /**********************************************************************************************************/

      std::weak_ptr<Core> core;                                                       //!< Weak pointer to core
      std::weak_ptr<Entity> entitySelf;                   //!< Weak pointer to entity this component belongs to
      std::weak_ptr<Transform> transform;                     //!< Weak pointer to entity's transform component
      std::weak_ptr<Transform> targetTransform;               //!< Weak pointer to target's transform component

      float speed;                                                                  //!< Units moved per second

    /**********************************************************************************************************/
  };

}

#endif
```

`src/olivera/Follow.cpp`

```cpp
#include "Follow.h"
#include "Core.h"
#include "Entity.h"
#include "Environment.h"
#include "Transform.h"

namespace olivera
{
  void Follow::onInitialise(std::shared_ptr<Entity> _target, float _speed)
  {
    entitySelf = getEntity();
    core = getCore();
    transform = entitySelf.lock()->getComponent<Transform>();
    targetTransform = _target->getComponent<Transform>();
    speed = _speed;
  }

  void Follow::onTick()
  {
    glm::vec3 direction = targetTransform.lock()->getPosition() - transform.lock()->getPosition();
    float step = speed * core.lock()->getEnvironment()->getDeltaTime();

    //Stop on the target instead of moving past it
    if (glm::length(direction) <= step)
    {
      transform.lock()->setPosition(targetTransform.lock()->getPosition());
    }
    else
    {
      transform.lock()->setPosition(transform.lock()->getPosition() + glm::normalize(direction) * step);
    }
  }

  float Follow::getSpeed()
  {
    return speed;
  }

  void Follow::setSpeed(float _speed)
  {
    speed = _speed;
  }

}
```

It would also need these lines in `CMakeLists.txt`, under `add_library(olivera`, and `#include "Follow.h"` in `olivera.h`:

```cmake
src/olivera/Follow.h
src/olivera/Follow.cpp
```

Once `cube` and `cameraEntity` have a `Transform`, a scene would use it like this:

```cpp
  std::shared_ptr<olivera::Follow> follow = cube->addComponent<olivera::Follow>(cameraEntity, 2.0f);
```

## Before you commit

- Does the new code look like the code above and below it?
- Do parameters start with `_`, and are braces on their own lines?
- Does every new engine class, function and private member have its comment, with the stars lined up?
- Are the new files in `CMakeLists.txt`, and in `olivera.h` if games use them?
- Does the diff contain only lines you meant to change?

Commit messages are short and say what was done: `Added Texture Class`, `Fixed collision class, made changes to materials class and sound source`.

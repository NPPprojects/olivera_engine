#include "Core.h"
#include "Entity.h"
#include "Keyboard.h"
#include "Mouse.h"
#include "Environment.h"
#include "CameraContext.h"
#include <GL/glew.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include "ResourceManager.h"

#include "PostProcessing.h"
#include "ShaderProgram.h"
#include "VertexArray.h"
#include "ShadowsFBO.h"

#include "stb_image.h"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

namespace olivera
{
  std::shared_ptr<Core> Core::initialise(int _windowWidth, int _windowHeight)
  {
    std::shared_ptr<Core> core = std::make_shared<Core>();

    core->running = false;
    core->self = core;
    core->windowWidth = _windowWidth;
    core->windowHeight = _windowHeight;

    core->cameraContext = std::make_shared<CameraContext>();
    core->resources = std::make_shared<ResourceManager>();
    core->environment = std::make_shared<Environment>();
    core->keyboard = std::make_shared<Keyboard>();
    core->mouse = std::make_shared<Mouse>();
    core->shadowFBO = std::make_shared<ShadowsFBO>();

#ifdef __EMSCRIPTEN__
    //Several engines can run on one page. Each draws on the canvas it was given, and only hears keys while that has the focus
    EM_ASM({ specialHTMLTargets['#canvas'] = Module['canvas']; });
    SDL_SetHint(SDL_HINT_EMSCRIPTEN_KEYBOARD_ELEMENT, "#canvas");
#endif

    if (SDL_Init(SDL_INIT_VIDEO) < 0)
    {
      throw std::exception();
    }

#ifdef __EMSCRIPTEN__
    //Ask for WebGL 2, which is OpenGL ES 3.0
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif

#ifdef __APPLE__
    //Ask for OpenGL 3.3, macOS gives 2.1 otherwise
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif

    //Open a smaller window if the screen has no room for this one
    SDL_Rect screen;
    if (SDL_GetDisplayUsableBounds(0, &screen) == 0)
    {
      float scale = std::min((float)screen.w / _windowWidth, (float)screen.h / _windowHeight);
      if (scale < 1.0f)
      {
        _windowWidth = _windowWidth * scale;
        _windowHeight = _windowHeight * scale;
      }
    }

    std::string title = "Olivera Engine";
#ifdef __EMSCRIPTEN__
    //The title of a window is the title of the page, which has its own
    title = emscripten_run_script_string("document.title");
#endif

    core->window = SDL_CreateWindow(title.c_str(),
      SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
      _windowWidth, _windowHeight,
      SDL_WINDOW_RESIZABLE | SDL_WINDOW_OPENGL | SDL_WINDOW_INPUT_GRABBED);
 
	core->environment->initialise();
    if (!SDL_GL_CreateContext(core->window))
    {
      throw std::exception();

    }

    if (glewInit() != GLEW_OK)
    {
      throw std::exception();
    }
    
    return core;
  }
  
  std::shared_ptr<Keyboard> Core::getKeyboard()
  {
    return keyboard;
  }

  std::shared_ptr<CameraContext> Core::getCameraList()
  {
    return cameraContext;
  }

  std::shared_ptr<ResourceManager> Core::getResources()
  {
	  return resources;
  }

  std::shared_ptr<ShadowsFBO> Core::getShadowFBO()
  {
    return shadowFBO;
  }

  void Core::loadingScreen(const char* _texturePath)
  {
    int width, height, channels;
    stbi_set_flip_vertically_on_load(true);
    unsigned char* data = stbi_load(_texturePath, &width, &height, &channels, STBI_rgb_alpha);
    if (data == NULL)
    {
      SDL_Log("Loading image failed: %s", stbi_failure_reason());
      exit(1);
    }

    //Put the image in a framebuffer
    unsigned int imageTexture;
    glGenTextures(1, &imageTexture);
    glBindTexture(GL_TEXTURE_2D, imageTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    stbi_image_free(data);

    unsigned int FBO;
    glGenFramebuffers(1, &FBO);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, FBO);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, imageTexture, 0);

    //Stretch it over the whole window
    int actualWidth, actualHeight;
    SDL_GL_GetDrawableSize(window, &actualWidth, &actualHeight);
    glBlitFramebuffer(0, 0, width, height, 0, 0, actualWidth, actualHeight, GL_COLOR_BUFFER_BIT, GL_LINEAR);
    SDL_GL_SwapWindow(window);

    //macOS only shows it once events are handled
    SDL_PumpEvents();

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &FBO);
    glDeleteTextures(1, &imageTexture);
  }

  std::shared_ptr<Mouse> Core::getMouse()
  {
    return mouse;
  }

  std::shared_ptr<Environment> Core::getEnvironment()
  {
    return environment;
  }

  void Core::prepare(std::function<bool()> _part)
  {
    preparations.push_back(_part);
  }

  void Core::prepareShaders()
  {
    prepare([this]()
    {
      for (auto it : resources->getResources())
      {
        std::shared_ptr<ShaderProgram> shader = std::dynamic_pointer_cast<ShaderProgram>(it);
        if (shader != nullptr && !shader->getIsCompiled())
        {
          return false;
        }
      }
      return true;
    });

    //Asking a program for the first time waits for all that the graphics chip still has to do, so not all of them in one frame
    prepare([this]()
    {
      for (auto it : resources->getResources())
      {
        std::shared_ptr<ShaderProgram> shader = std::dynamic_pointer_cast<ShaderProgram>(it);
        if (shader != nullptr)
        {
          glGetUniformLocation(shader->getID(), "model");
          if (!getHasTime())
          {
            return false;
          }
        }
      }
      return true;
    });
  }

  void Core::prepareNewFrame()
  {
    std::shared_ptr<bool> isNew = std::make_shared<bool>(false);
    prepare([isNew]()
    {
      bool isFinished = *isNew;
      *isNew = true;
      return isFinished;
    });
  }

  void Core::giveTime(float _seconds)
  {
    timeBegin = SDL_GetPerformanceCounter();
    timeGiven = _seconds;
  }

  bool Core::getHasTime()
  {
    return (SDL_GetPerformanceCounter() - timeBegin) / (float)SDL_GetPerformanceFrequency() < timeGiven;
  }

  float Core::getFrameTime()
  {
#ifdef __EMSCRIPTEN__
    //The page knows how often the screen shows one
    return EM_ASM_DOUBLE({ return Module['frameLength'] ? Module['frameLength']() : 1 / 60; });
#else
    return 1.0f / 60.0f;
#endif
  }

  void Core::prepareStep(float _seconds)
  {
    giveTime(_seconds);
    while (!preparations.empty())
    {
      //It can add others, a list keeps its place meanwhile
      bool isFinished = preparations.front()();
      if (isFinished == true)
      {
        preparations.pop_front();
      }
      if (!isFinished || !getHasTime())
      {
        return;
      }
    }
  }

  void Core::start()
  {
    running = true;

    //Only when there is something to look around in, until then somebody may still need it
    prepare([]() { SDL_SetRelativeMouseMode(SDL_TRUE); return true; });

    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
     

#ifdef __EMSCRIPTEN__
    //The browser calls every frame itself, a loop that doesn't return would freeze the page
    EM_ASM({ Module['isPreparing'] = true; });
    emscripten_set_main_loop_arg(browserFrame, this, 0, true);
#else
    while (!preparations.empty())
    {
      prepareStep(1.0f);
    }
    while (running)
    {
      frame();
    }

    //Close the window, the next scene opens its own
    SDL_GL_DeleteContext(SDL_GL_GetCurrentContext());
    SDL_DestroyWindow(window);
#endif
  }

#ifdef __EMSCRIPTEN__
  void Core::browserFrame(void* _core)
  {
    Core* core = (Core*)_core;

    if (!core->preparations.empty())
    {
      //More than half of the frame. The rest is for the page
      core->prepareStep(0.6f * core->getFrameTime());
      if (core->preparations.empty() == true)
      {
        EM_ASM({ if (Module['prepared']) Module['prepared'](); });
      }
      return;
    }

    //The page can leave out frames, for example on a screen that shows more of them than anyone needs. The canvas keeps
    //the last one until something else is drawn
    if (!EM_ASM_INT({ return Module['frameStart'] ? Module['frameStart']() !== false : true; }))
    {
      return;
    }
    core->frame();

    if (!core->running)
    {
      emscripten_cancel_main_loop();
    }
  }
#endif

  void Core::frame()
  {
    SDL_Event event;

    while (SDL_PollEvent(&event))
    {
      switch (event.type)
      {
      case SDL_KEYDOWN:
        keyboard->isKeyPressed(event.key.keysym.scancode);
        break;
      case SDL_KEYUP:
        keyboard->isKeyReleased(event.key.keysym.scancode);
        break;
      case SDL_MOUSEMOTION:
        mouse->tick(event.motion.xrel, event.motion.yrel);
        break;
      case SDL_MOUSEWHEEL:
        mouse->addScroll(event.wheel.preciseY, event.wheel.preciseX);
        break;
      case SDL_QUIT:
        exit(0);
        break;
      }

      for (auto it : keyboard->getKeyPressed())
      {
        if (it == SDL_SCANCODE_ESCAPE)
        {
          running = false;
        }
      }
    }
    //Removes Cursor mouse position will be at the center of the window, use relative motion

    //Set relativeMotion
    
   
    
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

    for (auto it : entities)
    {
      (it)->tick();
    }


    environment->tick();
    keyboard->clearKey();

    for (auto it : entities)
    {
      (it)->shadowDisplay();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    //Clear keys after each frame
   //Set delta Time and set frame rate to 60fps




    //A camera with a framebuffer clears the window when it is done with that, and a phone's chip takes long to come back to
    //the window for nothing
    if (cameraContext->getCameraList().empty() == true || cameraContext->getCameraList().at(0)->getFrameBuffer() == nullptr)
    {
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    //The window isn't always the size the game asked for, so fit the picture inside it
    glm::vec4 area = getPictureArea();
    float scale = area.z / windowWidth;
    glm::vec2 border = glm::vec2(area.x, area.y);

    //Set smaller viewports to which to draw each camera's output
    for (int i = 0; i < cameraContext->getCameraList().size(); i++)
    {

      cameraContext->getCameraList().at(i)->activeFrameBuffer();

      //Set the main Viewport
      if (cameraContext->getCameraList().at(i)->getFrameBuffer() != nullptr)
      {
        cameraContext->getCameraList().at(i)->getFrameBuffer()->useViewport(windowWidth, windowHeight);
      }
      else
      {
        glViewport(border.x, border.y, windowWidth * scale, windowHeight * scale);
      }

      if (cameraContext->getCameraList().at(i)->getIsSeen() == true)
      {
        cameraContext->getCameraList().at(i)->usePart();
        for (auto it : entities)
        {
          (it)->display();
        }
        cameraContext->getCameraList().at(i)->endPart();
      }

      cameraContext->getCameraList().at(i)->clear();
     
    }

   
    for (int i = 0; i < cameraContext->getCameraList().size(); i++)
    {
      //Round the edges and not the size, so that no gap shows between two cameras
      glm::vec4 viewport = cameraContext->getCameraList().at(i)->getViewport() * scale;
      int left = std::round(border.x + viewport.x);
      int bottom = std::round(border.y + viewport.y);
      int right = std::round(border.x + viewport.x + viewport.z);
      int top = std::round(border.y + viewport.y + viewport.w);
      glViewport(left, bottom, right - left, top - bottom);

      if (cameraContext->getCameraList().at(i)->getIsSeen() == true)
      {
        cameraContext->getCameraList().at(i)->useFrameBuffer();
      }
      
    }


    SDL_GL_SwapWindow(window);

#ifdef __EMSCRIPTEN__
    //The page can use the canvas as a picture somewhere else, but only right after it was drawn
    EM_ASM({ if (Module['frameDrawn']) Module['frameDrawn'](); });
#endif
  }

  void Core::stop()
  {
    running = false;
  }

  void Core::fillWindow()
  {
#ifdef __EMSCRIPTEN__
    //The page decides the size of the canvas, in pixels that can be bigger than those of the screen
    double pageWidth, pageHeight;
    emscripten_get_element_css_size("#canvas", &pageWidth, &pageHeight);
    float pixelRatio = getPixelRatio();
    int width = std::round(pageWidth * pixelRatio);
    int height = std::round(pageHeight * pixelRatio);

    int currentWidth, currentHeight;
    SDL_GetWindowSize(window, &currentWidth, &currentHeight);
    if (width != currentWidth || height != currentHeight)
    {
      SDL_SetWindowSize(window, width, height);
    }
#endif
    SDL_GL_GetDrawableSize(window, &windowWidth, &windowHeight);
  }

  glm::vec4 Core::getPictureArea()
  {
    int actualWidth, actualHeight;
    SDL_GL_GetDrawableSize(window, &actualWidth, &actualHeight);
    float scale = std::min((float)actualWidth / windowWidth, (float)actualHeight / windowHeight);
    return glm::vec4((actualWidth - windowWidth * scale) / 2.0f, (actualHeight - windowHeight * scale) / 2.0f, windowWidth * scale, windowHeight * scale);
  }

  float Core::getPixelRatio()
  {
#ifdef __EMSCRIPTEN__
    return std::min(emscripten_get_device_pixel_ratio(), 2.0);
#else
    return 1.0f;
#endif
  }

  int Core::getScreenWidth()
  {
    return windowWidth;
  }

  int Core::getScreenHeight()
  {
    return windowHeight;
  }

  std::shared_ptr<Entity> Core::addEntity()
  {
    std::shared_ptr<Entity> entity = std::make_shared<Entity>();
    entities.push_back(entity);
    entity->self = entity;
    entity->core = self;

    return entity;
  }
 
}
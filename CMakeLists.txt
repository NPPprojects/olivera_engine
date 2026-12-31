cmake_minimum_required(VERSION 3.10)
project(OLIVERA)




include_directories(
src
contrib
)

set(EXECUTABLE_OUTPUT_PATH ${PROJECT_SOURCE_DIR}/bin)

if(MSVC)
  include_directories(
    contrib/msvc-2017-windows-x86/glew/include
    contrib/msvc-2017-windows-x86/SDL2/include
    contrib/msvc-2017-windows-x86/openal-soft/include
    contrib/msvc-2017-windows-x86/ogg/include
    contrib/msvc-2017-windows-x86/vorbis/include
	contrib/msvc-2017-windows-x86/assimp/include
  )

  link_directories(
    ${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/SDL2/lib
    ${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/glew/lib
    ${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/openal-soft/lib
    ${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/ogg/lib
    ${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/vorbis/lib
	${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/assimp/lib
  )
elseif(EMSCRIPTEN)
  set(CMAKE_CXX_STANDARD 17)

  # SDL, OpenAL, ogg and vorbis come with Emscripten, assimp is built by tools/build_web.sh
  set(WEB_ASSIMP ${PROJECT_SOURCE_DIR}/tools/assimp-web)
  set(WEB_PORTS -sUSE_SDL=2 -sUSE_OGG=1 -sUSE_VORBIS=1)
  add_compile_options(${WEB_PORTS} -fexceptions)
  include_directories(${WEB_ASSIMP}/include)
  link_directories(${WEB_ASSIMP}/lib)
elseif(APPLE)
  # Older versions of Xcode use C++98 by default
  set(CMAKE_CXX_STANDARD 14)

  # Xcode adds a folder for Debug or Release, but the resources are found from bin itself
  set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/bin/$<0:>)

  # Homebrew is in /opt/homebrew on Apple Silicon and in /usr/local on Intel
  if(EXISTS /opt/homebrew)
    set(HOMEBREW /opt/homebrew)
  else()
    set(HOMEBREW /usr/local)
  endif()

  include_directories(
    ${HOMEBREW}/include
    ${HOMEBREW}/opt/openal-soft/include
  )

  link_directories(
    ${HOMEBREW}/lib
    ${HOMEBREW}/opt/openal-soft/lib
  )
else()
  include_directories(
    /usr/X11R6/include
    /usr/local/include
  )

  link_directories(
    /usr/X11R6/lib
    /usr/local/lib
  )
endif()

if(MSVC)
  add_definitions(-DSDL_MAIN_HANDLED)
endif()
add_library(olivera 
src/olivera/Core.cpp
src/olivera/Core.h

src/olivera/Entity.cpp
src/olivera/Entity.h

src/olivera/Component.cpp
src/olivera/Component.h

src/olivera/olivera.h

src/olivera/ShaderProgram.cpp
src/olivera/ShaderProgram.h

src/olivera/MeshRenderer.cpp
src/olivera/MeshRenderer.h

src/olivera/Mesh.cpp
src/olivera/Mesh.h

src/olivera/Model.cpp
src/olivera/Model.h

src/olivera/Sound.cpp
src/olivera/Sound.h

src/olivera/Keyboard.cpp
src/olivera/Keyboard.h

src/olivera/Texture.h
src/olivera/Texture.cpp

src/olivera/VertexArray.h
src/olivera/VertexArray.cpp

src/olivera/stb_image.cpp

src/olivera/CurrentCamera.h
src/olivera/CurrentCamera.cpp

src/olivera/Mouse.h
src/olivera/Mouse.cpp

src/olivera/Transform.h
src/olivera/Transform.cpp

src/olivera/Environment.h
src/olivera/Environment.cpp

src/olivera/Resource.h
src/olivera/Resource.cpp

src/olivera/ResourceManager.h
src/olivera/ResourceManager.cpp

src/olivera/Collision.h
src/olivera/Collision.cpp

src/olivera/PostProcessing.h
src/olivera/PostProcessing.cpp

src/olivera/SoundSource.cpp
src/olivera/SoundSource.h

src/olivera/Materials.h
src/olivera/Materials.cpp

src/olivera/Light.h
src/olivera/Light.cpp

src/olivera/CameraContext.h
src/olivera/CameraContext.cpp

src/olivera/ShadowsFBO.h
src/olivera/ShadowsFBO.cpp

src/olivera/Shadows.h
src/olivera/Shadows.cpp

src/olivera/Scene.h
src/olivera/Scene.cpp

src/olivera/Skybox.h
src/olivera/Skybox.cpp

src/olivera/Loader.h
src/olivera/Loader.cpp

src/olivera/TextScreen.h
src/olivera/TextScreen.cpp
)


if(MSVC)
  target_link_libraries(olivera 
    SDL2 glew32 opengl32 OpenAL32 ogg vorbis vorbisfile assimp-vc140-mt
  )
elseif(EMSCRIPTEN)
  target_link_libraries(olivera
    assimp openal
  )
elseif(APPLE)
  target_link_libraries(olivera
    SDL2 GLEW openal ogg vorbis vorbisfile assimp "-framework OpenGL"
  )
else()
  target_link_libraries(olivera
    SDL2 GLU GLEW GL openal ogg vorbis vorbisfile assimp-vc140-mt
  )
endif()

add_executable(TestScreen

src/TestScreen/FPSCamera.cpp
src/TestScreen/FPSCamera.h

src/TestScreen/CameraInputManager.cpp
src/TestScreen/CameraInputManager.h

src/TestScreen/SoundInputManager.cpp
src/TestScreen/SoundInputManager.h

src/TestScreen/GameObject.cpp
src/TestScreen/GameObject.h

src/TestScreen/BoxInputManager.cpp
src/TestScreen/BoxInputManager.h
  
src/TestScreen/Flashlight.cpp
src/TestScreen/Flashlight.h

src/TestScreen/main.cpp

src/TestScreen/LowPoly.h
src/TestScreen/LowPoly.cpp

src/TestScreen/RoomDemo.h
src/TestScreen/RoomDemo.cpp
)

target_link_libraries(TestScreen olivera)

# Every scene of the website, and what belongs to it
file(GLOB SITE_SOURCES CONFIGURE_DEPENDS src/Site/*.h src/Site/*.cpp)

add_executable(Site

src/Gym/GymCamera.h
src/Gym/GymCamera.cpp

src/Gym/GymLamp.h
src/Gym/GymLamp.cpp

src/Gym/DividerInputManager.h
src/Gym/DividerInputManager.cpp

src/Gym/RoomWithin.h
src/Gym/RoomWithin.cpp

src/Gym/GymScene.h
src/Gym/GymScene.cpp

${SITE_SOURCES}
)

target_link_libraries(Site olivera)

if(EMSCRIPTEN)
  set_target_properties(TestScreen Site PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${PROJECT_SOURCE_DIR}/web)
  foreach(PROGRAM TestScreen Site)
    target_link_options(${PROGRAM} PRIVATE ${WEB_PORTS} -fexceptions
      -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=64MB -sSTACK_SIZE=1MB -sENVIRONMENT=web
    )
  endforeach()

  # What the scenes of the site load. Add a file here when a scene needs it
  file(GLOB SITE_FILES CONFIGURE_DEPENDS RELATIVE ${PROJECT_SOURCE_DIR}/resources
    resources/shaders/DepthShader.txt resources/shaders/engravingShader.txt resources/shaders/outlineShader.txt resources/shaders/textScreenShader.txt
    resources/shaders/picture*Shader.txt resources/shaders/model*Shader.txt resources/shaders/dune*Shader.txt resources/shaders/sky*Shader.txt resources/shaders/chips*Shader.txt resources/shaders/wizard*Shader.txt resources/shaders/maze*Shader.txt resources/shaders/sneeze*Shader.txt resources/shaders/film*Shader.txt
    resources/shaders/VertFragFiles/pointLShadowsDepth.* resources/shaders/VertFragFiles/engraving.* resources/shaders/VertFragFiles/outline.*
    resources/shaders/VertFragFiles/textScreen.frag resources/shaders/VertFragFiles/framebufferScreen.vert
    resources/shaders/VertFragFiles/picture* resources/shaders/VertFragFiles/model* resources/shaders/VertFragFiles/dune* resources/shaders/VertFragFiles/sky.* resources/shaders/VertFragFiles/chips* resources/shaders/VertFragFiles/wizard* resources/shaders/VertFragFiles/maze* resources/shaders/VertFragFiles/sneeze* resources/shaders/VertFragFiles/film*
    resources/objects/Gym/Gym.obj resources/objects/Site/* resources/textures/Site/* resources/objects/postProcessingSquare.data resources/textures/characters.png
  )
  # Only shown by the desktop build, a page brings its own model
  list(FILTER SITE_FILES EXCLUDE REGEX modelNut)
  # Only the Journey page needs the hands, they come in a file of their own: tools/pack_hands.py
  list(FILTER SITE_FILES EXCLUDE REGEX "dune(Magus|Smith|Hands)")
  foreach(FILE ${SITE_FILES})
    target_link_options(Site PRIVATE "SHELL:--embed-file ${PROJECT_SOURCE_DIR}/resources/${FILE}@/resources/${FILE}")
    set_property(TARGET Site APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/resources/${FILE})
  endforeach()

  # Only the files that the room uses
  set(WEB_FILES
    shaders sound/dixie_horn1.ogg
    textures/LoadingScreen.jpeg textures/BetterBox.png textures/awesomeface.png
    objects/cube.data objects/TexturedCube.data objects/CollisionBox.data objects/postProcessingSquare.data
    objects/Room/Rom.obj objects/Room/Rom.mtl objects/Room/House.png objects/Room/Worker.png objects/Room/pexels-photo-762687.png
    objects/obj_mesa/obj_mesa.obj objects/obj_mesa/obj_mesa.mtl objects/obj_mesa/Mesa_texture.png
    objects/coffeeMug objects/Samus
  )
  foreach(FILE ${WEB_FILES})
    target_link_options(TestScreen PRIVATE "SHELL:--preload-file ${PROJECT_SOURCE_DIR}/resources/${FILE}@/resources/${FILE}")
  endforeach()

  # One file for every scene, that also runs without a server. A page starts as many as it has canvases
  set_target_properties(Site PROPERTIES OUTPUT_NAME olivera)
  target_link_options(Site PRIVATE -sSINGLE_FILE=1 -sMODULARIZE=1 -sEXPORT_NAME=createOlivera -sEXPORTED_RUNTIME_METHODS=cwrap,ccall,HEAPU8,HEAPF32,FS,GL,JSEvents -sEXPORTED_FUNCTIONS=_main,_malloc,_free)
endif()

if(MSVC)
  add_custom_command(TARGET TestScreen POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/SDL2/bin/SDL2.dll"
      "$<TARGET_FILE_DIR:TestScreen>"
  )
  add_custom_command(TARGET TestScreen POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/assimp/bin/assimp-vc140-mt.dll"
      "$<TARGET_FILE_DIR:TestScreen>"
  )

  add_custom_command(TARGET TestScreen POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/glew/bin/glew32.dll"
      "$<TARGET_FILE_DIR:TestScreen>"
  )

  add_custom_command(TARGET TestScreen POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${CMAKE_SOURCE_DIR}/contrib/msvc-2017-windows-x86/openal-soft/bin/OpenAL32.dll"
      "$<TARGET_FILE_DIR:TestScreen>"
  )
endif()

cmake_minimum_required(VERSION 3.16)
project(Afterboost LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Use an installed SDL2 if there is one; otherwise download and build it.
find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
  include(FetchContent)
  set(SDL_SHARED OFF CACHE BOOL "" FORCE)
  set(SDL_STATIC ON CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
  FetchContent_Declare(SDL2
    GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
    GIT_TAG release-2.32.10
    GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(SDL2)
endif()

add_executable(Afterboost src/main.cpp)
add_custom_command(TARGET Afterboost POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/Barlow-OFL.txt" "$<TARGET_FILE_DIR:Afterboost>/Barlow-OFL.txt"
  VERBATIM)

if(TARGET SDL2::SDL2main)
  target_link_libraries(Afterboost PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2)
  target_link_libraries(Afterboost PRIVATE SDL2::SDL2)
elseif(TARGET SDL2::SDL2-static)
  target_link_libraries(Afterboost PRIVATE SDL2::SDL2-static)
else()
  target_include_directories(Afterboost PRIVATE ${SDL2_INCLUDE_DIRS})
  target_link_libraries(Afterboost PRIVATE ${SDL2_LIBRARIES})
endif()

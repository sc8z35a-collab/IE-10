cmake_minimum_required(VERSION 3.22.1)
project(ie10_vulkan LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ie10_vulkan SHARED
  android_bridge.cpp
  voxel/VoxelSceneBuilder.cpp
  story/StoryEngine.cpp
  ep2/PbrTextureBank.cpp
  ep2/PbrMeshBuilder.cpp
  ep2/Ep2Engine.cpp
  audio/NativeSynthAudio.cpp
  vulkan/VulkanRenderer.cpp
)

target_include_directories(ie10_vulkan PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_compile_options(ie10_vulkan PRIVATE -O3 -fno-exceptions -Wall -Wextra -Wno-missing-field-initializers)

# Android 15/16/17 mandatory 16 KB memory page-size ELF alignment!
target_link_options(ie10_vulkan PRIVATE
  -Wl,-z,max-page-size=16384
  -Wl,-z,common-page-size=16384
)

find_library(log-lib log)
find_library(android-lib android)
find_library(vulkan-lib vulkan)
find_library(aaudio-lib aaudio)

target_link_libraries(ie10_vulkan PRIVATE
  ${vulkan-lib}
  ${android-lib}
  ${aaudio-lib}
  ${log-lib}
)

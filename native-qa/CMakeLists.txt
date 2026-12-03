cmake_minimum_required(VERSION 3.22)
project(ie10_vulkan_qa LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Vulkan REQUIRED)

set(CPP_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../android/app/src/main/cpp")

add_executable(ie10_vulkan_qa
  main_qa.cpp
  "${CPP_ROOT}/voxel/VoxelSceneBuilder.cpp"
  "${CPP_ROOT}/story/StoryEngine.cpp"
  "${CPP_ROOT}/ep2/PbrTextureBank.cpp"
  "${CPP_ROOT}/ep2/PbrMeshBuilder.cpp"
  "${CPP_ROOT}/ep2/Ep2Engine.cpp"
  "${CPP_ROOT}/audio/NativeSynthAudio.cpp"
  "${CPP_ROOT}/vulkan/VulkanRenderer.cpp"
)

target_include_directories(ie10_vulkan_qa PRIVATE "${CPP_ROOT}")
target_link_libraries(ie10_vulkan_qa PRIVATE Vulkan::Vulkan)
target_compile_options(ie10_vulkan_qa PRIVATE -O2 -fno-exceptions -Wall -Wextra -Wno-missing-field-initializers)

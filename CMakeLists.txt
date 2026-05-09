cmake_minimum_required(VERSION 3.22)

project(FrameForgeVK LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(Vulkan REQUIRED)

add_library(FrameForgeVKLayer SHARED
    src/layer/Layer.cpp
    src/config/Config.cpp
    src/diagnostics/Diagnostics.cpp
    src/pipeline/PresentTracker.cpp
)

target_include_directories(FrameForgeVKLayer PRIVATE
    src
    ${Vulkan_INCLUDE_DIRS}
)

target_link_libraries(FrameForgeVKLayer PRIVATE Vulkan::Vulkan)

set_target_properties(FrameForgeVKLayer PROPERTIES
    OUTPUT_NAME "FrameForgeVKLayer"
    PREFIX "lib"
)

add_executable(frameforge-vk-cli
    src/cli/main.cpp
    src/config/Config.cpp
    src/diagnostics/Diagnostics.cpp
)

target_include_directories(frameforge-vk-cli PRIVATE
    src
    ${Vulkan_INCLUDE_DIRS}
)

target_link_libraries(frameforge-vk-cli PRIVATE Vulkan::Vulkan)

install(TARGETS FrameForgeVKLayer frameforge-vk-cli
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(FILES manifests/frameforge_vk_layer.explicit.json
    DESTINATION share/vulkan/explicit_layer.d
)

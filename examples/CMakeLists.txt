cmake_minimum_required(VERSION 3.10)

project(ImGuiVulkanResourceManagerExample)

# Set C++ standard
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find Vulkan
find_package(Vulkan REQUIRED)

# Find GLFW
find_package(glfw3 REQUIRED)

# Add ImGui source files
set(IMGUI_SOURCES
    ../imgui.cpp
    ../imgui_draw.cpp
    ../imgui_widgets.cpp
    ../imgui_tables.cpp
    ../imgui_demo.cpp
    ../backends/imgui_impl_glfw.cpp
    ../backends/imgui_impl_vulkan.cpp
    ../backends/imgui_impl_vulkan_resource_manager.cpp
)

# Add example executable
add_executable(example_vulkan_resource_manager
    example_vulkan_resource_manager.cpp
    ${IMGUI_SOURCES}
)

# Include directories
target_include_directories(example_vulkan_resource_manager PRIVATE
    ../
    ../backends/
    ${Vulkan_INCLUDE_DIRS}
)

# Link libraries
target_link_libraries(example_vulkan_resource_manager PRIVATE
    ${Vulkan_LIBRARIES}
    glfw
)

# Platform-specific settings
if(WIN32)
    # Windows-specific settings
    target_compile_definitions(example_vulkan_resource_manager PRIVATE
        VK_USE_PLATFORM_WIN32_KHR
    )
elseif(UNIX)
    # Linux-specific settings
    target_compile_definitions(example_vulkan_resource_manager PRIVATE
        VK_USE_PLATFORM_XLIB_KHR
    )
    find_package(X11 REQUIRED)
    target_link_libraries(example_vulkan_resource_manager PRIVATE
        ${X11_LIBRARIES}
    )
endif()

# Debug build settings
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(example_vulkan_resource_manager PRIVATE
        IMGUI_DEBUG
        IMGUI_VULKAN_DEBUG
    )
endif()
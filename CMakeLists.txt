cmake_minimum_required(VERSION 3.25)
project(3DConsoleBridge-AR VERSION 1.0 LANGUAGES CXX)
set(EXEC_NAME "3DConsoleBridge-AR")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED True)

# Optional: Add compiler flags for MSVC (e.g., warning levels)
if(MSVC)
    add_compile_options(/W3 /Zc:__cplusplus)
endif()

# Fetch Dear ImGui
include(FetchContent)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG        master
)
FetchContent_MakeAvailable(imgui)

# Create the executable
add_executable(${EXEC_NAME} WIN32
    src/main.cpp
    src/App.cpp
    src/Renderer.cpp
    src/Capture.cpp
    src/app.rc
)

# ImGui sources we need for DX11 and Win32
target_sources(${EXEC_NAME} PRIVATE
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp
)

# Include directories
target_include_directories(${EXEC_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)

# Link Windows libraries
target_link_libraries(${EXEC_NAME} PRIVATE
    d3d11
    d3dcompiler
    dxgi
    mf
    mfplat
    mfuuid
    mfreadwrite
    user32
    gdi32
    dwmapi
)


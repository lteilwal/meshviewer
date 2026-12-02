# build configuration

# required versions
cmake_minimum_required (VERSION 3.17)
project ("MeshViewer" LANGUAGES CXX) # create project called MeshViewer
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# put executables and libraries in build/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# locates cuda toolkit
find_package(CUDAToolkit REQUIRED)

# compile cuda kernel with native gpu architecture flags
set(CUDA_KERNEL_OBJ "${CMAKE_CURRENT_BINARY_DIR}/kernelCalc.obj")
add_custom_command(
    OUTPUT ${CUDA_KERNEL_OBJ}
    COMMAND ${CUDAToolkit_NVCC_EXECUTABLE} -c "${CMAKE_CURRENT_SOURCE_DIR}/src/kernelCalc.cu"
            -I "${CMAKE_CURRENT_SOURCE_DIR}/inc"
            -o "${CUDA_KERNEL_OBJ}"
            -std=c++17
            -arch=native
            $<$<CONFIG:Debug>:-Xcompiler=/MDd>
            $<$<CONFIG:Release>:-Xcompiler=/MD>
            $<$<CONFIG:Debug>:-g>
            $<$<CONFIG:Release>:-O3>
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/kernelCalc.cu" 
            "${CMAKE_CURRENT_SOURCE_DIR}/inc/kernelCalc.h" 
            "${CMAKE_CURRENT_SOURCE_DIR}/inc/calc.h" 
            "${CMAKE_CURRENT_SOURCE_DIR}/inc/point.h"
    COMMENT "compiling cuda kernel kernelCalc.cu with native architecture"
)

# one target owns the kernel build so both MeshViewer and core_tests can link the object
add_custom_target(cuda_kernel DEPENDS ${CUDA_KERNEL_OBJ})
set_source_files_properties(${CUDA_KERNEL_OBJ} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)

# 4. builds MeshViewer executable and links sdl3 and cudart
add_subdirectory(ext/SDL EXCLUDE_FROM_ALL)

# dear imgui (vendored in third_party/imgui) with its sdl3 + sdl renderer backends
add_library(imgui STATIC
    third_party/imgui/imgui.cpp
    third_party/imgui/imgui_draw.cpp
    third_party/imgui/imgui_tables.cpp
    third_party/imgui/imgui_widgets.cpp
    third_party/imgui/imgui_impl_sdl3.cpp
    third_party/imgui/imgui_impl_sdlrenderer3.cpp
)
target_include_directories(imgui PUBLIC third_party/imgui)
target_link_libraries(imgui PUBLIC SDL3::SDL3)

add_executable(MeshViewer 
    "src/main.cpp" 
    "src/win.cpp" 
    "src/mesh.cpp" 
    "src/input.cpp"
    "src/fileprocessor.cpp" 
    "src/calc.cpp" 
    "src/render.cpp" 
    "src/benchmark.cpp"
    "src/settings.cpp"
    "src/viewport.cpp"
    "src/gui.cpp"
    ${CUDA_KERNEL_OBJ}
    "inc/point.h" 
    "inc/renderdata.h" 
    "inc/enum.h"
    "inc/kernelCalc.h"
)
add_dependencies(MeshViewer cuda_kernel)

target_include_directories(${PROJECT_NAME} PRIVATE inc ${CUDAToolkit_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE SDL3::SDL3 CUDA::cudart imgui)

# core checks (loader, camera, clipping, settings, input dispatch, benchmark, cpu vs cuda). run: core_tests
add_executable(core_tests
    tests/core_tests.cpp
    src/calc.cpp
    src/mesh.cpp
    src/fileprocessor.cpp
    src/settings.cpp
    src/viewport.cpp
    src/input.cpp
    src/benchmark.cpp
    ${CUDA_KERNEL_OBJ}
)
add_dependencies(core_tests cuda_kernel)
target_include_directories(core_tests PRIVATE inc ${CUDAToolkit_INCLUDE_DIRS})
target_link_libraries(core_tests PRIVATE SDL3::SDL3 CUDA::cudart)

enable_testing()
add_test(NAME core_tests COMMAND core_tests WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

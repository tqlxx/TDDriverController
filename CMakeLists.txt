cmake_minimum_required(VERSION 3.16)
if(POLICY CMP0091)
    cmake_policy(SET CMP0091 NEW)
endif()
project(TDDriverController LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(TDDriverController WIN32
    src/main.cpp
    src/driver_client.cpp
    resource.rc
)

target_compile_definitions(TDDriverController PRIVATE
    UNICODE
    _UNICODE
    _WIN32_WINNT=0x0601
    WIN32_LEAN_AND_MEAN
    NOMINMAX
)

if(MINGW)
    target_compile_options(TDDriverController PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -O2
        -finput-charset=UTF-8
        -fexec-charset=UTF-8
    )
    target_link_options(TDDriverController PRIVATE
        -municode
        -static
        -static-libgcc
        -static-libstdc++
    )
elseif(MSVC)
    target_compile_definitions(TDDriverController PRIVATE
        _CRT_SECURE_NO_WARNINGS
    )
    target_compile_options(TDDriverController PRIVATE
        /W4
        /utf-8
    )
    set_property(TARGET TDDriverController PROPERTY
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_link_options(TDDriverController PRIVATE
        /MANIFEST:NO
    )
endif()

target_link_libraries(TDDriverController PRIVATE
    fltlib
    comctl32
    ws2_32
    comdlg32
    advapi32
    shell32
    gdi32
    user32
)

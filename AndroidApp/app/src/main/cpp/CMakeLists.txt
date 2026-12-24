cmake_minimum_required(VERSION 3.22.1)
project("UnrealEngineMobile")

# Biblioteca nativa do app: interface em C++ (OpenGL ES 2.0) adaptada do
# editor desktop da Epic. Os modulos do motor (Engine/Source) serao
# ligados aqui nas proximas etapas da integracao Android.
add_library(UnrealEngineMobile SHARED
        main.cpp)

find_library(log-lib log)
find_library(gles-lib GLESv2)

target_link_libraries(UnrealEngineMobile
        ${log-lib}
        ${gles-lib})

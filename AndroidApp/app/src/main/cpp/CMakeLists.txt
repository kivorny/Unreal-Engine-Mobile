cmake_minimum_required(VERSION 3.22.1)
project("UnrealEngineMobile")

# Biblioteca nativa do app. Os modulos do motor (Engine/Source) serao
# ligados aqui nas proximas etapas da integracao Android.
add_library(UnrealEngineMobile SHARED
        main.cpp)

find_library(log-lib log)

target_link_libraries(UnrealEngineMobile
        ${log-lib})

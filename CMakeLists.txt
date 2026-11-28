cmake_minimum_required(VERSION 3.16)

project(Geant4_Project5)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Geant4 REQUIRED)
include(${Geant4_USE_FILE})

add_executable(VisTest vis_test.cc)
target_link_libraries(VisTest ${Geant4_LIBRARIES})

add_executable(Project5 main.cc)
target_link_libraries(Project5 ${Geant4_LIBRARIES})

add_executable(Project5Plot Project5Plot.cc)
target_link_libraries(Project5Plot ${Geant4_LIBRARIES})

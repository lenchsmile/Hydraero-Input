cmake_minimum_required(VERSION 3.16)
project(HydraeroInput VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_library(hydraero_input STATIC
    src/PinyinEngine.h
    src/PinyinEngine.cpp
    src/PinyinData.h
    src/KeyboardPanel.h
    src/KeyboardPanel.cpp
)
target_include_directories(hydraero_input PUBLIC src)
target_link_libraries(hydraero_input PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)

add_executable(HydraeroInputDemo src/main.cpp)
target_link_libraries(HydraeroInputDemo PRIVATE hydraero_input Qt6::Widgets)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(HydraeroInputTest
        tests/tst_hydraeroinput.cpp
    )
    target_link_libraries(HydraeroInputTest PRIVATE hydraero_input Qt6::Test)
    add_test(NAME HydraeroInputTest COMMAND HydraeroInputTest)
endif()

cmake_minimum_required(VERSION 3.20)

project(MYCHRISTMASTXUI LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)

FetchContent_Declare(
        ftxui
        GIT_REPOSITORY https://github.com/ArthurSonzogni/FTXUI.git
        GIT_TAG v7.0.3
)

FetchContent_MakeAvailable(ftxui)

add_executable(MYCHRISTMASTXUI1
        asd.cpp

)

add_executable(MYCHRISTMASTXUI2 EXAMPLE.cpp)
target_link_libraries(MYCHRISTMASTXUI1 PRIVATE
        ftxui::ftxui
)
target_link_libraries(MYCHRISTMASTXUI2 PRIVATE
        ftxui::ftxui
)
add_executable(MTOPALT
        FTXUIBTOP.cpp
)

target_link_libraries(MTOPALT PRIVATE
            ftxui::ftxui
)




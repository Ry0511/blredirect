cmake_minimum_required(VERSION 4.0)
project(
    blredirect
    VERSION 1.1.0
    LANGUAGES CXX C
)

include(FetchContent)
FetchContent_Declare(
    blcore
    GIT_REPOSITORY https://github.com/Ry0511/blcore.git
    GIT_TAG v0.2.1
)
FetchContent_MakeAvailable(blcore)

file(GLOB_RECURSE BLREDIRECT_SOURCE_LIST CONFIGURE_DEPENDS src/blredirect/*.cpp src/blredirect/*.h)

add_library(blredirect SHARED ${BLREDIRECT_SOURCE_LIST})
target_include_directories(blredirect PRIVATE src)
target_link_libraries(blredirect PRIVATE blcore::blcore)
target_compile_definitions(
    blredirect
    PRIVATE
    BLREDIRECT_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    BLREDIRECT_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    BLREDIRECT_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

if(MSVC)
    target_compile_options(blredirect PRIVATE /W4 /EHsc /utf-8)
endif()

install(TARGETS blredirect RUNTIME DESTINATION .)

if(MSVC)
    install(FILES $<TARGET_PDB_FILE:blredirect> DESTINATION . OPTIONAL)
endif()

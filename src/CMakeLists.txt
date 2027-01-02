file(GLOB SOURCES *.cpp)
file(GLOB_RECURSE HEADERS ${PROJECT_SOURCE_DIR}/include/${PROJECT_NAME}/*.h)

if(MSVC)
    add_compile_options($<$<CONFIG:Release>:/W3>)
else()
    add_compile_options(-Wall -march=native $<$<CONFIG:Release>:-O3>)
endif()

add_executable(${PROJECT_NAME}
    ${SOURCES}
    ${HEADERS}
)

# Name executable based on operating system
if(WIN32)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "${PROJECT_NAME}-windows-x86-64")
elseif(UNIX)
    set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "${PROJECT_NAME}-linux-x86-64")
endif()

target_include_directories(${PROJECT_NAME} PRIVATE ${PROJECT_SOURCE_DIR}/include/${PROJECT_NAME})

source_group("Source Files" FILES ${SOURCES})
source_group("Header Files" FILES ${HEADERS})

if(BUILD_TESTING OR BUILD_BENCHMARKS)
    file(GLOB LIB_SOURCES *.cpp)

    list(REMOVE_ITEM LIB_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Main.cpp")
    add_library(${PROJECT_NAME}lib STATIC ${LIB_SOURCES})
    target_include_directories(${PROJECT_NAME}lib PUBLIC ${PROJECT_SOURCE_DIR}/include/${PROJECT_NAME})
endif()
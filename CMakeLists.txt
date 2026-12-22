cmake_minimum_required(VERSION 3.10)
project(TaskPipeline CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)

add_executable(pipeline src/main.cpp)
target_include_directories(pipeline PRIVATE src)
target_link_libraries(pipeline PRIVATE Threads::Threads)

enable_testing()
add_executable(queue_test tests/queue_test.cpp)
target_include_directories(queue_test PRIVATE src)
target_link_libraries(queue_test PRIVATE Threads::Threads)
add_test(NAME queue_test COMMAND queue_test)

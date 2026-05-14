cmake_minimum_required(VERSION 3.12)
project(EngineParser)

set(CMAKE_CXX_STANDARD 17)

find_package(OpenCV REQUIRED)
find_package(pybind11 REUIRED)

find_library(MUPDF_LIB mupdf)
find_library(MUPDF_THIRD mupdf-third) 

target_include_directories(core_parser PRIVATE include)
target_link_libraries(core_parser PRIVATE 
    ${OpenCV_LIBS} 
    pybind11::module 
    ${MUPDF_LIB} 
    ${MUPDF_THIRD} \\ так импортируем 
)

set_target_properties(core_parser PROPERTIES PREFIX "")
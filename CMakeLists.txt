cmake_minimum_required(VERSION 3.5)
project(search_system LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# connect sub directories
add_subdirectory(Indexer)
add_subdirectory(Searcher)

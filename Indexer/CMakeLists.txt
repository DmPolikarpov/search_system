find_package(Qt5 COMPONENTS Core REQUIRED)

set(SOURCES
    main.cpp
)

add_executable(Indexer ${SOURCES})

target_link_libraries(Indexer PRIVATE
    Qt5::Core
)
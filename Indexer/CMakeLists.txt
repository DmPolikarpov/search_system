find_package(Qt5 COMPONENTS Core Sql REQUIRED)

set(SOURCES
    main.cpp
)

add_executable(Indexer ${SOURCES})

target_link_libraries(Indexer PRIVATE
    Qt5::Core
    Qt5::Sql
)

add_custom_command(TARGET Indexer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_SOURCE_DIR}/config.ini"
    "$<TARGET_FILE_DIR:Indexer>/config.ini"
)

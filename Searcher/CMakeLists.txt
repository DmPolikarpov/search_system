set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt5 COMPONENTS Core Gui Widgets REQUIRED)

set(SOURCES
    main.cpp
    mainwindow.cpp
)

set(HEADERS
    mainwindow.h
)

set(FORMS
    mainwindow.ui
)

add_executable(Searcher ${SOURCES} ${HEADERS} ${FORMS})

target_link_libraries(Searcher PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
)
cmake_minimum_required(VERSION 3.16)
project(DesktopSqliteApp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Sql)

add_executable(DesktopSqliteApp
    main.cpp
    DataBase.h
    DataBase.cpp
    mainwindow.h
    mainwindow.cpp
    FileException.h
    DbException.h
    Auth.h
    Auth.cpp
    LoginDialog.h
    LoginDialog.cpp
)

# Копируем базу знаний (CSV) в папку сборки, рядом с программой
configure_file(${CMAKE_SOURCE_DIR}/ports_security.csv
               ${CMAKE_BINARY_DIR}/ports_security.csv COPYONLY)

target_link_libraries(DesktopSqliteApp PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
)
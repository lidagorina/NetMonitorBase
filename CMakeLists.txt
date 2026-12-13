cmake_minimum_required(VERSION 3.21)
project(NetMonitor VERSION 1.0.0 LANGUAGES CXX)

# Если тип сборки не указан — собираем Release
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Тип сборки" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Нужен Qt 6.8+ (в main.cpp используется QStyleHints::setColorScheme)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Sql)

add_executable(NetMonitor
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

target_link_libraries(NetMonitor PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Widgets
    Qt6::Sql
)

# macOS — приложение-бандл NetMonitor.app, Windows — без консольного окна
set_target_properties(NetMonitor PROPERTIES
    MACOSX_BUNDLE ON
    WIN32_EXECUTABLE ON
    MACOSX_BUNDLE_BUNDLE_NAME "NetMonitor"
    MACOSX_BUNDLE_GUI_IDENTIFIER "ru.netmonitor.app"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
)

# Исходники в UTF-8 (русские строки), компилятору Visual Studio это нужно указать явно
if(MSVC)
    target_compile_options(NetMonitor PRIVATE /utf-8)
endif()

# Копируем базу знаний (CSV): на macOS — в NetMonitor.app/Contents/Resources,
# на Windows и Linux — рядом с программой
if(APPLE)
    set(CSV_DEST_DIR "$<TARGET_BUNDLE_CONTENT_DIR:NetMonitor>/Resources")
else()
    set(CSV_DEST_DIR "$<TARGET_FILE_DIR:NetMonitor>")
endif()
add_custom_command(TARGET NetMonitor POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CSV_DEST_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_SOURCE_DIR}/ports_security.csv "${CSV_DEST_DIR}/ports_security.csv"
)

# ===== Установка и упаковка релиза (cmake --install) =====
include(GNUInstallDirs)

install(TARGETS NetMonitor
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

if(APPLE)
    install(FILES ports_security.csv DESTINATION NetMonitor.app/Contents/Resources)
else()
    install(FILES ports_security.csv DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

# Копирование библиотек Qt и плагинов (в т.ч. драйвера PostgreSQL) рядом с программой.
# Windows — windeployqt, Linux — встроенный механизм Qt.
# На macOS macdeployqt запускается из build-release.sh: стандартный вызов Qt
# использует режим App Store, в котором выбрасывается драйвер PostgreSQL.
if(NOT APPLE)
    qt_generate_deploy_app_script(
        TARGET NetMonitor
        OUTPUT_SCRIPT deploy_script
        NO_UNSUPPORTED_PLATFORM_ERROR
    )
    install(SCRIPT ${deploy_script})
endif()

# Windows: драйверу PostgreSQL для Qt нужна libpq.dll и её зависимости,
# они не входят в Qt — берём из папки bin установленного PostgreSQL
if(WIN32)
    set(PG_BIN_DIR "$ENV{PGBIN}" CACHE PATH "Папка bin PostgreSQL, где лежит libpq.dll")
    if(PG_BIN_DIR AND EXISTS "${PG_BIN_DIR}/libpq.dll")
        file(GLOB PG_DLLS
            "${PG_BIN_DIR}/libpq.dll"
            "${PG_BIN_DIR}/libssl*.dll"
            "${PG_BIN_DIR}/libcrypto*.dll"
            "${PG_BIN_DIR}/libintl*.dll"
            "${PG_BIN_DIR}/libiconv*.dll"
            "${PG_BIN_DIR}/libwinpthread*.dll"
            "${PG_BIN_DIR}/zlib*.dll"
            "${PG_BIN_DIR}/liblz4*.dll"
            "${PG_BIN_DIR}/libzstd*.dll"
        )
        install(FILES ${PG_DLLS} DESTINATION ${CMAKE_INSTALL_BINDIR})
    else()
        message(WARNING "libpq.dll не найдена: укажите -DPG_BIN_DIR=\"C:/Program Files/PostgreSQL/16/bin\"")
    endif()
endif()

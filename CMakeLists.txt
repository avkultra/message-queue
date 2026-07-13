cmake_minimum_required(VERSION 3.12)

project(message-queue-qt LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Поиск Qt (поддерживаем Qt5 и Qt6)
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core)

# Включаем автоматическую обработку moc/uic/rcc
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Перечисляем все исходные файлы
set(SOURCES
    main.cpp
    messagequeue.cpp
    writer.cpp
    reader.cpp
)

set(HEADERS
    messagequeue.h
    writer.h
    reader.h
)

add_executable(message-queue-qt ${SOURCES} ${HEADERS})

target_link_libraries(message-queue-qt Qt${QT_VERSION_MAJOR}::Core)

# Кладём исполняемый файл прямо в build/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Установка (опционально)
include(GNUInstallDirs)
install(TARGETS message-queue-qt
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

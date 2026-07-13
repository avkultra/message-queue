cmake_minimum_required(VERSION 3.12)   # для CONFIGURE_DEPENDS и других фич

project(message-queue LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Опции включения инструментов
option(ENABLE_CLANG_FORMAT "Enable clang-format target" ON)
option(ENABLE_CLANG_TIDY   "Enable clang-tidy target"   ON)

# Поиск pthread
find_package(Threads REQUIRED)

# Исходные файлы (добавляйте сюда все свои .cpp)
set(SOURCES
    main.cpp
)

add_executable(message-queue ${SOURCES})
target_link_libraries(message-queue Threads::Threads)

# Исполняемый файл кладём прямо в build/
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# Установка (опционально)
include(GNUInstallDirs)
install(TARGETS message-queue
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# ------------------------------------------------------------
#  Инструменты статического анализа и форматирования
# ------------------------------------------------------------

if(ENABLE_CLANG_FORMAT)
    find_program(CLANG_FORMAT_PATH
        NAMES clang-format-19 clang-format-18 clang-format-17 clang-format-16 clang-format
        REQUIRED
    )
    message(STATUS "Found clang-format: ${CLANG_FORMAT_PATH}")

    # Собираем все исходные файлы проекта (рекурсивно)
    file(GLOB_RECURSE ALL_SOURCE_FILES
        "${CMAKE_SOURCE_DIR}/*.cpp"
        "${CMAKE_SOURCE_DIR}/*.cxx"
        "${CMAKE_SOURCE_DIR}/*.cc"
        "${CMAKE_SOURCE_DIR}/*.h"
        "${CMAKE_SOURCE_DIR}/*.hpp"
    )
    # Исключаем папку сборки (чтобы не форматировать сгенерированные файлы)
    list(FILTER ALL_SOURCE_FILES EXCLUDE REGEX "${CMAKE_BINARY_DIR}/")

    add_custom_target(format
        COMMAND ${CLANG_FORMAT_PATH} -style=file -i ${ALL_SOURCE_FILES}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Applying clang-format to all source files"
    )
endif()

if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_PATH
        NAMES clang-tidy-19 clang-tidy-18 clang-tidy-17 clang-tidy-16 clang-tidy
        REQUIRED
    )
    message(STATUS "Found clang-tidy: ${CLANG_TIDY_PATH}")

    # Требуем генерацию compile_commands.json для clang-tidy
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

    # Создаём цель для каждого исходного файла (из SOURCES)
    set(TIDY_COMMANDS)
    foreach(SOURCE_FILE ${SOURCES})
        get_filename_component(FILE_ABS "${SOURCE_FILE}" ABSOLUTE)
        list(APPEND TIDY_COMMANDS
            COMMAND ${CLANG_TIDY_PATH} ${FILE_ABS}
                -p ${CMAKE_BINARY_DIR}
                -- -std=c++17
        )
    endforeach()

    add_custom_target(tidy
        ${TIDY_COMMANDS}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Running clang-tidy on source files"
        VERBATIM
    )
endif()

# Общая цель "check", запускает format и tidy (если они определены)
if(TARGET format AND TARGET tidy)
    add_custom_target(check
        DEPENDS format tidy
        COMMENT "Running format and tidy checks"
    )
elseif(TARGET format)
    add_custom_target(check
        DEPENDS format
        COMMENT "Running format check (tidy not available)"
    )
elseif(TARGET tidy)
    add_custom_target(check
        DEPENDS tidy
        COMMENT "Running tidy check (format not available)"
    )
else()
    add_custom_target(check
        COMMENT "No tools enabled (format/tidy disabled)"
    )
endif()

cmake_minimum_required(VERSION 3.15)
project(MiniObsidian VERSION 1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MINGW OR CMAKE_COMPILER_IS_GNUCXX)
    set(CMAKE_EXE_LINKER_FLAGS "-static -static-libgcc -static-libstdc++")
endif()

# cpp-httplib requires Windows 10+ APIs (CreateFile2). Tell MinGW to target Win10.
add_compile_definitions(_WIN32_WINNT=0x0A00 WINVER=0x0A00)

add_compile_definitions(SQLITE_ENABLE_FTS5)

include_directories(include)

add_library(sqlite3 STATIC src/sqlite3.c)

add_executable(mini_obsidian
    main.cpp
    src/FileIO.cpp
    src/NoteStore.cpp
    src/CLI.cpp
    src/PreviewEngine.cpp
    src/PdfExport.cpp
    src/Server.cpp
)
target_link_libraries(mini_obsidian PRIVATE sqlite3 ws2_32)

add_executable(run_tests
    tests/test_flow.cpp
    src/FileIO.cpp
    src/NoteStore.cpp
    src/PreviewEngine.cpp
    src/PdfExport.cpp
)
target_link_libraries(run_tests PRIVATE sqlite3)
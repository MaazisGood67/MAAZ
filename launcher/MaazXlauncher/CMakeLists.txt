cmake_minimum_required(VERSION 3.16)
project(MaazXlauncher LANGUAGES CXX)

add_executable(MaazXlauncher MaazXlauncher.cpp)
target_compile_features(MaazXlauncher PRIVATE cxx_std_17)

if(WIN32)
    target_link_libraries(MaazXlauncher PRIVATE user32 gdi32 shell32 comctl32)
    set_target_properties(MaazXlauncher PROPERTIES WIN32_EXECUTABLE TRUE)
    # The entry point is wWinMain (Unicode). MinGW's -mwindows looks for WinMain
    # unless -municode is passed, which is why the cloud link failed.
    if(MINGW)
        target_link_options(MaazXlauncher PRIVATE -municode)
    endif()
    # Prefer UTF-8 source on MSVC
    if(MSVC)
        target_compile_options(MaazXlauncher PRIVATE /utf-8)
    endif()
endif()

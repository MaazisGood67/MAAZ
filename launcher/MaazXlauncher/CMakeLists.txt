cmake_minimum_required(VERSION 3.16)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
project(MaazXlauncher LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

get_filename_component(FALCON_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../.." ABSOLUTE)

add_executable(MaazXlauncher MaazXlauncher.cpp)
target_compile_features(MaazXlauncher PRIVATE cxx_std_20)

if(WIN32)
    include(FetchContent)
    find_package(nlohmann_json CONFIG QUIET)
    if(NOT TARGET nlohmann_json::nlohmann_json)
        FetchContent_Declare(nlohmann_json
            URL      https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
            URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d)
        FetchContent_MakeAvailable(nlohmann_json)
    endif()

    set(FALCON_STB_COMMIT 9600522de53973336fa033a289858a4354cbb04c)
    FetchContent_Declare(stb_image
        URL https://raw.githubusercontent.com/nothings/stb/${FALCON_STB_COMMIT}/stb_image.h
        URL_HASH SHA256=deb4f18c9ca21b751a1323019031c94c0bf5ca1d2929ef5913cc56f00aab6e91
        DOWNLOAD_NO_EXTRACT TRUE)
    FetchContent_Declare(stb_image_write
        URL https://raw.githubusercontent.com/nothings/stb/${FALCON_STB_COMMIT}/stb_image_write.h
        URL_HASH SHA256=a8e7f77f0ccfdc9bac09a71268b131931ff81aafca82c393aeb6aaba10d9e7ca
        DOWNLOAD_NO_EXTRACT TRUE)
    FetchContent_MakeAvailable(stb_image stb_image_write)

    add_library(maazx_offline_core STATIC
        offline_game.cpp
        "${FALCON_ROOT}/launcher/src/game_files.cpp"
        "${FALCON_ROOT}/launcher/src/http.cpp"
        "${FALCON_ROOT}/launcher/src/sha1.cpp"
        "${FALCON_ROOT}/launcher/src/stb_impl.cpp"
        "${FALCON_ROOT}/launcher/src/util.cpp"
        "${FALCON_ROOT}/src/assets/zip_archive.cpp"
        "${FALCON_ROOT}/src/platform/mapped_file.cpp")
    target_include_directories(maazx_offline_core PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}"
        "${FALCON_ROOT}/launcher/src"
        "${FALCON_ROOT}/include"
        SYSTEM "${stb_image_SOURCE_DIR}" "${stb_image_write_SOURCE_DIR}")
    target_link_libraries(maazx_offline_core PUBLIC nlohmann_json::nlohmann_json winhttp bcrypt shell32)
    target_compile_definitions(maazx_offline_core PUBLIC UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0A00)

    add_executable(maazx_offline_tests EXCLUDE_FROM_ALL offline_game_tests.cpp)
    target_link_libraries(maazx_offline_tests PRIVATE maazx_offline_core)
    enable_testing()
    add_test(NAME maazx_offline_tests COMMAND maazx_offline_tests)

    target_link_libraries(MaazXlauncher PRIVATE maazx_offline_core user32 gdi32 shell32 comctl32 ole32)
    set_target_properties(MaazXlauncher PROPERTIES WIN32_EXECUTABLE TRUE)
    if(MINGW)
        target_link_options(MaazXlauncher PRIVATE -municode)
    endif()
    if(MSVC)
        target_compile_options(MaazXlauncher PRIVATE /utf-8)
    endif()
endif()

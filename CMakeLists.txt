cmake_minimum_required(VERSION 3.22)
project(TingJi VERSION 1.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets Multimedia MultimediaWidgets Svg)
set(iconRes "${CMAKE_CURRENT_BINARY_DIR}/app.res")
add_custom_command(OUTPUT "${iconRes}" COMMAND rc.exe /nologo "/fo${iconRes}" app.rc
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" DEPENDS app.rc app.ico VERBATIM)
set_source_files_properties("${iconRes}" PROPERTIES GENERATED TRUE EXTERNAL_OBJECT TRUE)
qt_add_executable(TingJi WIN32 main.cpp window.h window.cpp tasks.cpp design.h design.cpp "${iconRes}")
target_link_libraries(TingJi PRIVATE Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets Qt6::Svg)
if(MSVC)
    # Localized /showIncludes output can be misread by Ninja on Windows.
    set_property(SOURCE main.cpp window.cpp tasks.cpp design.cpp APPEND PROPERTY OBJECT_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/design.h" "${CMAKE_CURRENT_SOURCE_DIR}/window.h")
    target_compile_options(TingJi PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8;/permissive-;/W4>")
    target_compile_definitions(TingJi PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()


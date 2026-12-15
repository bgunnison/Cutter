cmake_minimum_required(VERSION 3.25)
project(CutterVST3 VERSION 0.4.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT VST3_SDK_ROOT)
    set(VST3_SDK_ROOT "$ENV{VST3_SDK_ROOT}")
endif()
if(NOT EXISTS "${VST3_SDK_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Set VST3_SDK_ROOT to the Steinberg VST3 SDK checkout.")
endif()
file(TO_CMAKE_PATH "${VST3_SDK_ROOT}" VST3_SDK_ROOT)
list(APPEND CMAKE_MODULE_PATH "${VST3_SDK_ROOT}/cmake/modules")
include(SMTG_VST3_SDK)
include(SMTG_AddVST3Library)
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VST3_HOSTING_EXAMPLES OFF CACHE BOOL "" FORCE)
set(SMTG_ADD_VST3_UTILITIES OFF CACHE BOOL "" FORCE)
set(SMTG_ENABLE_VSTGUI_SUPPORT ON CACHE BOOL "" FORCE)
set(SMTG_RUN_VST_VALIDATOR OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_MODULE_INFO OFF CACHE BOOL "" FORCE)
set(SMTG_CREATE_PLUGIN_LINK OFF CACHE BOOL "" FORCE)
add_subdirectory("${VST3_SDK_ROOT}" "${CMAKE_BINARY_DIR}/vst3sdk")
smtg_add_vst3plugin(Cutter PACKAGE_NAME "Cutter" SOURCES_LIST
    src/CutterEngine.cpp src/CutterProcessor.cpp src/CutterController.cpp
    src/CutterPluginFactory.cpp "${VST3_SDK_ROOT}/public.sdk/source/main/dllmain.cpp")
target_include_directories(Cutter PRIVATE "${VST3_SDK_ROOT}")
target_link_libraries(Cutter PRIVATE sdk sdk_common base pluginterfaces vstgui_support)
target_compile_definitions(Cutter PRIVATE $<$<CONFIG:Debug>:CUTTER_DEBUG>)
set_target_properties(Cutter PROPERTIES OUTPUT_NAME "Cutter")
smtg_target_add_plugin_resources(Cutter RESOURCES cutter.uidesc logo_strip.png)
add_custom_command(TARGET Cutter POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "$<TARGET_FILE_DIR:Cutter>/../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/cutter.uidesc" "${CMAKE_CURRENT_SOURCE_DIR}/logo_strip.png"
        "$<TARGET_FILE_DIR:Cutter>/../Resources"
    COMMAND ${CMAKE_COMMAND}
        "-DOUTPUT_FILE=$<TARGET_FILE_DIR:Cutter>/../Resources/build_info.txt"
        "-DCONFIG=$<CONFIG>" "-DBUNDLE_BINARY=$<TARGET_FILE_NAME:Cutter>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/write_build_info.cmake" VERBATIM)
include(CTest)
if(BUILD_TESTING)
    add_executable(CutterTests tests/CutterTests.cpp src/CutterEngine.cpp src/CutterProcessor.cpp
        "${VST3_SDK_ROOT}/public.sdk/source/common/memorystream.cpp"
        "${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/parameterchanges.cpp"
        "${VST3_SDK_ROOT}/public.sdk/source/vst/hosting/eventlist.cpp")
    target_include_directories(CutterTests PRIVATE src "${VST3_SDK_ROOT}")
    target_link_libraries(CutterTests PRIVATE sdk sdk_common base pluginterfaces)
    add_test(NAME CutterBehavior COMMAND CutterTests)
endif()

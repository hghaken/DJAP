# The native VirtualDJ plug-in: build\VDJ\DJAP-VDJ.dll, next to - never instead of - the VST(R)3 plug-in. Built only when
# their SDK's two headers are in third_party\vdjsdk ((c) Atomix Productions, used with their permission and never committed:
# THIRD_PARTY.md, tools\get_vdjsdk.ps1).
project(DJAPVdj VERSION ${AP_VERSION_MAJOR}.${AP_VERSION_MINOR}.${AP_BUILD} LANGUAGES CXX)

# The core and the window are the VST(R)3 plug-in's own (src/plugin), compiled into this DLL as well: a plain object
# here, so its SDK's base classes (MIT) come along, but no VST entry point.
set(DJAP_CORE "${CMAKE_SOURCE_DIR}/src/plugin")
include(${DJAP_CORE}/windows.cmake) # DJAP_WINDOW_SOURCES
add_library(DJAPVdj SHARED
    vdjplugin.cpp
    vdjentry.cpp
    vdjplugin.rc
    ${DJAP_CORE}/plugin.manifest
    ${DJAP_CORE}/plugin.cpp
    ${DJAP_CORE}/pluginview.cpp
    ${DJAP_CORE}/pluginsetup.cpp
    ${VST3SDK}/public.sdk/source/vst/vstsinglecomponenteffect.cpp
    ${DJAP_WINDOW_SOURCES})
target_include_directories(DJAPVdj PRIVATE ${DJAP_CORE} ${CMAKE_SOURCE_DIR}/src/app ${VDJSDK} "${CMAKE_BINARY_DIR}/generated")
target_link_libraries(DJAPVdj PRIVATE sdk apcore comctl32 gdi32 gdiplus user32 uxtheme dwmapi shell32 ole32 advapi32 winhttp)
target_compile_definitions(DJAPVdj PRIVATE ${AP_DEFINES} ISOLATION_AWARE_ENABLED=1
    DJAP_PLUGIN_LOG="DJAP-VDJ-log.txt" DJAP_PLUGIN_WHO="VirtualDJ plug-in"
    DJAP_FOR_VIRTUALDJ # the About window's trademark line (aboutwnd.cpp)
    DJAP_TIPS_ALONE) # the tooltips without an owner (tooltips.cpp)
target_compile_options(DJAPVdj PRIVATE ${AP_OPTIONS} /W4 /WX /fp:precise /EHsc)
target_link_options(DJAPVdj PRIVATE /PDBALTPATH:%_PDB%)
set_target_properties(DJAPVdj PROPERTIES OUTPUT_NAME "DJAP-VDJ" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/VDJ")

# vdjplugin_test: loads the built DLL the way VirtualDJ does (DllGetClassObject, the callbacks, OnStart /
# OnProcessSamples) and compares it sample for sample with the program's own deck.
add_executable(vdjplugin_test vdjplugin_test.cpp)
target_include_directories(vdjplugin_test PRIVATE ${CMAKE_SOURCE_DIR}/tests ${CMAKE_SOURCE_DIR}/src/app ${VDJSDK})
target_link_libraries(vdjplugin_test PRIVATE apcore user32 gdi32)
target_compile_definitions(vdjplugin_test PRIVATE UNICODE _UNICODE NOMINMAX _CRT_SECURE_NO_WARNINGS
    AP_VDJ_DLL="$<TARGET_FILE:DJAPVdj>")
target_compile_options(vdjplugin_test PRIVATE ${AP_OPTIONS} /W4 /WX /fp:precise /EHsc)
set_target_properties(vdjplugin_test PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
add_dependencies(vdjplugin_test DJAPVdj)
add_test(NAME vdjplugin_test COMMAND vdjplugin_test)

# The program's window parts that a plug-in's window is made of: one list for the VST(R)3 plug-in and the native
# VirtualDJ one (src/vdjplugin), which holds the same core and shows the same window.
set(DJAP_WINDOW_SOURCES
    # the program's window parts: the brushed metal, the meter panel, the tooltips, the preset window (with the
    # settings file's place and centred message boxes)
    ${CMAKE_SOURCE_DIR}/src/app/theme.cpp
    ${CMAKE_SOURCE_DIR}/src/app/meterview.cpp
    ${CMAKE_SOURCE_DIR}/src/app/spectrumdraw.cpp
    ${CMAKE_SOURCE_DIR}/src/app/tooltips.cpp
    ${CMAKE_SOURCE_DIR}/src/app/editwnd.cpp
    ${CMAKE_SOURCE_DIR}/src/app/soundwnd.cpp
    ${CMAKE_SOURCE_DIR}/src/app/compgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/graphstrip.cpp
    ${CMAKE_SOURCE_DIR}/src/app/levgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/noisegraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/mbgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/dessgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/widthgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/limgraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/tonegraph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/autograph.cpp
    ${CMAKE_SOURCE_DIR}/src/app/placement.cpp
    ${CMAKE_SOURCE_DIR}/src/app/appstate.cpp
    ${CMAKE_SOURCE_DIR}/src/app/applog.cpp
    ${CMAKE_SOURCE_DIR}/src/app/sysreport.cpp
    # the About window with the update check (client, 2026-10-28: a plug-in installed on its own got no update notice)
    ${CMAKE_SOURCE_DIR}/src/app/aboutwnd.cpp
    # the Graphs button's analysis window (client, 2026-10-29)
    ${CMAKE_SOURCE_DIR}/src/app/analysiswnd.cpp
    # the spectrum window with the bass sliders, and the plug-in's Setup window (client, 2026-10-29)
    ${CMAKE_SOURCE_DIR}/src/app/spectrumwnd.cpp
    ${CMAKE_SOURCE_DIR}/src/app/bassctl.cpp
    ${CMAKE_SOURCE_DIR}/src/app/updater.cpp)

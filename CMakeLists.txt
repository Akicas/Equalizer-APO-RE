cmake_minimum_required(VERSION 3.25)
project(EapoRE VERSION 1.4.2 LANGUAGES C CXX RC)
if(NOT MSVC OR NOT CMAKE_CXX_COMPILER_ARCHITECTURE_ID STREQUAL "x64")
  message(FATAL_ERROR "Use the MSVC x64 developer environment")
endif()
set(CMAKE_CXX_STANDARD 17)
add_compile_definitions(UNICODE _UNICODE WIN32 _CRT_SECURE_NO_WARNINGS)
add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Svg Network)
find_package(FFTW3f CONFIG REQUIRED)
find_package(SndFile CONFIG REQUIRED)
find_path(TCLAP_INCLUDE_DIR tclap/CmdLine.h REQUIRED)

# This fork uses glue_port.h unconditionally. Keep native backends out of the target.
set(jdsp third_party/jamesdsp/jdsp)
file(GLOB_RECURSE numeric CONFIGURE_DEPENDS ${jdsp}/Effects/eel2/numericSys/*.c)
file(GLOB james CONFIGURE_DEPENDS ${jdsp}/generalDSP/*.c ${jdsp}/Effects/eel2/*.c)
list(APPEND james ${numeric} third_party/jamesdsp/cpthread.c
  ${jdsp}/Effects/dynamic.c ${jdsp}/Effects/liveprogWrapper.c ${jdsp}/Effects/stereoEnhancement.c)
list(FILTER james EXCLUDE REGEX "/eel2/cpthread.c$")
add_library(jamesdsp_core STATIC ${james} filters/JamesBridge.c)
target_compile_definitions(jamesdsp_core PRIVATE EEL_TARGET_PORTABLE _USE_MATH_DEFINES)
target_compile_options(jamesdsp_core PRIVATE /W0 /Gy)

file(GLOB parser CONFIGURE_DEPENDS third_party/muparserx/parser/*.cpp)
add_library(muparserx STATIC ${parser})
target_include_directories(muparserx PUBLIC third_party/muparserx/parser)

file(GLOB_RECURSE dsp CONFIGURE_DEPENDS filters/*.cpp parser/*.cpp helpers/*.cpp)
list(FILTER dsp EXCLUDE REGEX "/(MemoryHelper|TaskSchedulerHelper)\\.cpp$")
file(GLOB common CONFIGURE_DEPENDS *.cpp)
add_library(FilterEngine STATIC ${common} ${dsp} libHybridConv-0.1.1/libHybridConv_eapo.cpp)
target_include_directories(FilterEngine PUBLIC .)
target_precompile_headers(FilterEngine PRIVATE stdafx.h)
target_link_libraries(FilterEngine PUBLIC jamesdsp_core muparserx FFTW3::fftw3f SndFile::sndfile
  version shlwapi authz crypt32 dbghelp winmm)

add_library(EqualizerAPO SHARED EqualizerAPO/ClassFactory.cpp EqualizerAPO/DllMain.cpp
  EqualizerAPO/EqualizerAPO.cpp EqualizerAPO/EqualizerAPO.def EqualizerAPO/EqualizerAPO64.rc)
target_compile_definitions(EqualizerAPO PRIVATE USE_WINDDK EQUALIZERAPO_EXPORTS _USRDLL)
target_link_libraries(EqualizerAPO PRIVATE audioeng wmcodecdspuuid audiobaseprocessingobject
  legacy_stdio_definitions audiomediatypecrt atls)
add_executable(Benchmark Benchmark/Benchmark.cpp)
target_include_directories(Benchmark PRIVATE ${TCLAP_INCLUDE_DIR})
add_executable(eapo_re_tests tests/smoke.cpp)
add_dependencies(eapo_re_tests EqualizerAPO)
foreach(app IN ITEMS DeviceSelector Editor)
  file(GLOB_RECURSE files CONFIGURE_DEPENDS ${app}/*.cpp ${app}/*.h ${app}/*.ui)
  add_executable(${app} WIN32 ${files} ${app}/${app}.qrc ${app}/${app}.rc)
  set_target_properties(${app} PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON)
  target_include_directories(${app} BEFORE PRIVATE ${app})
  target_link_libraries(${app} PRIVATE Qt6::Widgets Qt6::Svg Qt6::Network)
endforeach()
target_precompile_headers(Editor PRIVATE Editor/stable.h)
target_link_options(Editor PRIVATE /STACK:32000000)
foreach(app IN ITEMS EqualizerAPO Benchmark DeviceSelector Editor eapo_re_tests)
  target_sources(${app} PRIVATE helpers/MemoryHelper.cpp)
  target_link_libraries(${app} PRIVATE FilterEngine)
endforeach()
enable_testing()
file(GLOB james_widgets CONFIGURE_DEPENDS Editor/guis/CompanderFilterGUI*.cpp
  Editor/guis/LiveprogFilterGUI*.cpp Editor/guis/SoundstageWidenessFilterGUI*.cpp)
add_executable(james_gui_tests tests/james_gui.cpp
  Editor/guis/ConvolutionFilterGUI.cpp Editor/widgets/ResizingLineEdit.cpp Editor/widgets/EscapableLineEdit.cpp
  Editor/Editor.qrc ${james_widgets} Editor/IFilterGUI.cpp
  Editor/IFilterGUIFactory.cpp Editor/FilterTemplate.cpp helpers/MemoryHelper.cpp)
set_target_properties(james_gui_tests PROPERTIES AUTORCC ON AUTOMOC ON AUTOUIC ON)
target_include_directories(james_gui_tests PRIVATE Editor)
target_precompile_headers(james_gui_tests PRIVATE Editor/stable.h)
target_link_libraries(james_gui_tests PRIVATE Qt6::Widgets FilterEngine)
add_test(NAME james_widgets COMMAND james_gui_tests -platform offscreen)
set_tests_properties(james_widgets PROPERTIES ENVIRONMENT
  "QT_PLUGIN_PATH=$ENV{EAPO_QT}/plugins" WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/examples")
configure_file(tests/smoke.txt smoke.txt COPYONLY)
add_test(NAME dsp COMMAND eapo_re_tests)
set_tests_properties(dsp PROPERTIES TIMEOUT 120)
add_test(NAME benchmark_help COMMAND Benchmark --help)
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/profiles/capture_config.txt" "Preamp: +3 dB\n")
add_test(NAME benchmark_capture COMMAND Benchmark --nopause -v --capture --config-dir
  "${CMAKE_CURRENT_BINARY_DIR}/profiles" -l 0.1 -o capture.wav)
set_tests_properties(benchmark_capture PROPERTIES PASS_REGULAR_EXPRESSION "capture_config[.]txt")
add_test(NAME benchmark_unicode_write COMMAND Benchmark --nopause --config-dir
  "${CMAKE_CURRENT_BINARY_DIR}/profiles" -l 0.1 -o "测试 音频.wav")
add_test(NAME benchmark_unicode_read COMMAND Benchmark --nopause --config-dir
  "${CMAKE_CURRENT_BINARY_DIR}/profiles" -i "测试 音频.wav" -o "输出.wav")
set_tests_properties(benchmark_unicode_read PROPERTIES DEPENDS benchmark_unicode_write)
find_package(Qt6 REQUIRED COMPONENTS LinguistTools)
foreach(app IN ITEMS Editor DeviceSelector)
  file(GLOB translations CONFIGURE_DEPENDS ${app}/translations/*.ts)
  qt_add_translations(TARGETS ${app} SOURCE_TARGETS ${app}
    TS_FILES ${translations} QM_FILES_OUTPUT_VARIABLE catalogs)
  foreach(target IN ITEMS ${app} james_gui_tests)
    qt_add_resources(${target} "${app}_catalogs" PREFIX "/translations"
      BASE "${CMAKE_CURRENT_BINARY_DIR}" FILES ${catalogs})
  endforeach()
endforeach()

target_sources(Editor PRIVATE tests/editor_e2e.cpp)
add_test(NAME editor_e2e COMMAND Editor --self-test -platform offscreen)
set_tests_properties(editor_e2e PROPERTIES TIMEOUT 30 ENVIRONMENT "QT_PLUGIN_PATH=$ENV{EAPO_QT}/plugins")

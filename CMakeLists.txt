cmake_minimum_required(VERSION 3.20)
project(OpenCASManager VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets Network Multimedia MultimediaWidgets OpenGL OpenGLWidgets)

set(OPENCAS_MANAGER_SOURCES
    src/ApiClient.cpp
    src/ApiClient.h
    src/EmotionMapper.cpp
    src/EmotionMapper.h
    src/EndpointManifest.cpp
    src/EndpointManifest.h
    src/Theme.h
    src/VoiceInteractionPolicy.cpp
    src/VoiceInteractionPolicy.h
    src/WindowManager.cpp
    src/WindowManager.h
    src/widgets/ApiPanelWidget.cpp
    src/widgets/ApiPanelWidget.h
    src/widgets/BodyDoubleProgramWindow.cpp
    src/widgets/BodyDoubleProgramWindow.h
    src/widgets/ChatWindow.cpp
    src/widgets/ChatWindow.h
    src/widgets/ConfigWindow.cpp
    src/widgets/ConfigWindow.h
    src/widgets/DistributionChartWidget.cpp
    src/widgets/DistributionChartWidget.h
    src/widgets/EndpointExplorerWindow.cpp
    src/widgets/EndpointExplorerWindow.h
    src/widgets/EmotionAvatarWidget.cpp
    src/widgets/EmotionAvatarWidget.h
    src/widgets/EmotionFaceWindow.cpp
    src/widgets/EmotionFaceWindow.h
    src/widgets/FloatingWindow.cpp
    src/widgets/FloatingWindow.h
    src/widgets/HealthWindow.cpp
    src/widgets/HealthWindow.h
    src/widgets/JsonViewWidget.cpp
    src/widgets/JsonViewWidget.h
    src/widgets/MemoryAtlasView.cpp
    src/widgets/MemoryAtlasView.h
    src/widgets/MemoryWindow.cpp
    src/widgets/MemoryWindow.h
    src/widgets/MetricCardWidget.cpp
    src/widgets/MetricCardWidget.h
    src/widgets/ProgramManagerWindow.cpp
    src/widgets/ProgramManagerWindow.h
    src/widgets/ProgramTemplateWindow.cpp
    src/widgets/ProgramTemplateWindow.h
    src/widgets/RadarChartWidget.cpp
    src/widgets/RadarChartWidget.h
    src/widgets/ScheduleTimelineWidget.cpp
    src/widgets/ScheduleTimelineWidget.h
    src/widgets/ScheduleWindow.cpp
    src/widgets/ScheduleWindow.h
    src/widgets/TrendChartWidget.cpp
    src/widgets/TrendChartWidget.h
    src/widgets/TuiPlaywrightProgramWindow.cpp
    src/widgets/TuiPlaywrightProgramWindow.h
    src/widgets/UsageWindow.cpp
    src/widgets/UsageWindow.h
    src/widgets/VisualSuiteWindow.cpp
    src/widgets/VisualSuiteWindow.h
    src/widgets/MusubiRadarWidget.cpp
    src/widgets/MusubiRadarWidget.h
    src/widgets/TomBeliefGraphWidget.cpp
    src/widgets/TomBeliefGraphWidget.h
    src/widgets/SomaticGaugeWidget.cpp
    src/widgets/SomaticGaugeWidget.h
    src/widgets/CreativeLadderWidget.cpp
    src/widgets/CreativeLadderWidget.h
    src/widgets/AffectiveHeatmapWidget.cpp
    src/widgets/AffectiveHeatmapWidget.h
    src/widgets/ConsolidationRiverWidget.cpp
    src/widgets/ConsolidationRiverWidget.h
    src/widgets/SessionSwimLanesWidget.cpp
    src/widgets/SessionSwimLanesWidget.h
    src/widgets/DaydreamSignalMapWidget.cpp
    src/widgets/DaydreamSignalMapWidget.h
    src/widgets/SystemHealthWidget.cpp
    src/widgets/SystemHealthWidget.h
    src/widgets/MemoryConstellation3D.cpp
    src/widgets/MemoryConstellation3D.h
)

add_executable(opencas-manager
    src/main.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(opencas-manager PRIVATE src)
target_link_libraries(opencas-manager PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)

enable_testing()

add_executable(manifest_smoke
    tests/manifest_smoke.cpp
    src/EndpointManifest.cpp
)
target_include_directories(manifest_smoke PRIVATE src)
target_link_libraries(manifest_smoke PRIVATE Qt6::Core)
add_test(NAME manifest_smoke COMMAND manifest_smoke)

add_executable(api_client_url_smoke
    tests/api_client_url_smoke.cpp
    src/ApiClient.cpp
)
target_include_directories(api_client_url_smoke PRIVATE src)
target_link_libraries(api_client_url_smoke PRIVATE Qt6::Core Qt6::Network)
add_test(NAME api_client_url_smoke COMMAND api_client_url_smoke)

add_executable(floating_window_smoke
    tests/floating_window_smoke.cpp
    src/widgets/FloatingWindow.cpp
)
target_include_directories(floating_window_smoke PRIVATE src)
target_link_libraries(floating_window_smoke PRIVATE Qt6::Widgets)
add_test(NAME floating_window_smoke COMMAND floating_window_smoke)

add_executable(program_manager_smoke
    tests/program_manager_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(program_manager_smoke PRIVATE src)
target_link_libraries(program_manager_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME program_manager_smoke COMMAND program_manager_smoke)

add_executable(memory_window_smoke
    tests/memory_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(memory_window_smoke PRIVATE src)
target_link_libraries(memory_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME memory_window_smoke COMMAND memory_window_smoke)

add_executable(health_window_smoke
    tests/health_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(health_window_smoke PRIVATE src)
target_link_libraries(health_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME health_window_smoke COMMAND health_window_smoke)

add_executable(visual_widgets_smoke
    tests/visual_widgets_smoke.cpp
    src/widgets/DistributionChartWidget.cpp
    src/widgets/RadarChartWidget.cpp
)
target_include_directories(visual_widgets_smoke PRIVATE src)
target_link_libraries(visual_widgets_smoke PRIVATE Qt6::Widgets)
add_test(NAME visual_widgets_smoke COMMAND visual_widgets_smoke)

add_executable(usage_window_smoke
    tests/usage_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(usage_window_smoke PRIVATE src)
target_link_libraries(usage_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME usage_window_smoke COMMAND usage_window_smoke)

add_executable(schedule_window_smoke
    tests/schedule_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(schedule_window_smoke PRIVATE src)
target_link_libraries(schedule_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME schedule_window_smoke COMMAND schedule_window_smoke)

add_executable(config_window_smoke
    tests/config_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(config_window_smoke PRIVATE src)
target_link_libraries(config_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME config_window_smoke COMMAND config_window_smoke)

add_executable(chat_window_smoke
    tests/chat_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(chat_window_smoke PRIVATE src)
target_link_libraries(chat_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME chat_window_smoke COMMAND chat_window_smoke)

add_executable(visual_suite_window_smoke
    tests/visual_suite_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(visual_suite_window_smoke PRIVATE src)
target_link_libraries(visual_suite_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME visual_suite_window_smoke COMMAND visual_suite_window_smoke)

add_executable(emotion_face_window_smoke
    tests/emotion_face_window_smoke.cpp
    ${OPENCAS_MANAGER_SOURCES}
)
target_include_directories(emotion_face_window_smoke PRIVATE src)
target_link_libraries(emotion_face_window_smoke PRIVATE Qt6::Widgets Qt6::Network Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGL Qt6::OpenGLWidgets)
add_test(NAME emotion_face_window_smoke COMMAND emotion_face_window_smoke)

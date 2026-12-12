cmake_minimum_required(VERSION 3.21)
project(wave-server-manager VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

option(SERVER_MANAGER_BUILD_TESTS "Build unit tests (needs Qt6::Test and python3)" OFF)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Qml Quick Network)

# Everything except main(), so the tests link the same code the app runs.
add_library(server-manager-core STATIC
    src/commandrunner.cpp src/commandrunner.h
    src/managedservice.cpp src/managedservice.h
    src/servicelist.cpp src/servicelist.h
    src/jellyfinadmin.cpp src/jellyfinadmin.h
    src/secretstore.cpp src/secretstore.h
    src/appsettings.cpp src/appsettings.h)
target_include_directories(server-manager-core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(server-manager-core PUBLIC Qt6::Core Qt6::Network Qt6::Qml)
if(WIN32)
    target_link_libraries(server-manager-core PUBLIC crypt32)
endif()

qt_add_resources(APP_RESOURCES qml/qml.qrc)
add_executable(wave-server-manager WIN32 src/main.cpp ${APP_RESOURCES})
target_link_libraries(wave-server-manager PRIVATE server-manager-core
    Qt6::Gui Qt6::Widgets Qt6::Qml Qt6::Quick)
set_target_properties(wave-server-manager PROPERTIES OUTPUT_NAME "WaveServerManager")
install(TARGETS wave-server-manager RUNTIME DESTINATION bin)

if(SERVER_MANAGER_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 REQUIRED COMPONENTS Test)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    set(FAKE_DEFS
        FAKE_JELLYFIN="${CMAKE_CURRENT_SOURCE_DIR}/tests/fake_jellyfin_admin.py"
        PYTHON_EXE="${Python3_EXECUTABLE}")

    foreach(t tst_managedservice tst_jellyfinadmin)
        add_executable(${t} tests/${t}.cpp)
        target_link_libraries(${t} PRIVATE server-manager-core Qt6::Test)
        target_compile_definitions(${t} PRIVATE ${FAKE_DEFS})
        add_test(NAME ${t} COMMAND ${t})
        set_tests_properties(${t} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
    endforeach()

    # Loads the real QML with the real backend objects and fails on any QML warning.
    add_executable(tst_ui tests/tst_ui.cpp ${APP_RESOURCES})
    target_link_libraries(tst_ui PRIVATE server-manager-core Qt6::Test Qt6::Gui Qt6::Quick)
    target_compile_definitions(tst_ui PRIVATE ${FAKE_DEFS})
    add_test(NAME tst_ui COMMAND tst_ui)
    set_tests_properties(tst_ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

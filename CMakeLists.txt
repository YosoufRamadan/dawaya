cmake_minimum_required(VERSION 3.21)

project(MedReminder VERSION 0.1.0 LANGUAGES CXX)

if(IOS)
    enable_language(OBJCXX) # src/platform/iosalarms.mm
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
qt_standard_project_setup(REQUIRES 6.8)

# ---------------------------------------------------------------------------
# Core logic (pure C++/QtCore): medicines, schedule, storage, Arabic texts.
# Shared by the app and the unit tests.
# ---------------------------------------------------------------------------
add_library(medcore STATIC
    src/core/medication.h      src/core/medication.cpp
    src/core/schedule.h        src/core/schedule.cpp
    src/core/storage.h         src/core/storage.cpp
    src/core/arabictext.h      src/core/arabictext.cpp
    src/core/sharelist.h       src/core/sharelist.cpp
)
target_include_directories(medcore PUBLIC src/core)
target_link_libraries(medcore PUBLIC Qt6::Core)

if(MSVC)
    target_compile_options(medcore PUBLIC /utf-8)
endif()

# ---------------------------------------------------------------------------
# The app
# ---------------------------------------------------------------------------
qt_add_executable(MedReminder
    src/main.cpp
    src/appcontroller.h        src/appcontroller.cpp
    src/platform/alarmplatform.h
    src/platform/alarmplatform.cpp
)

if(ANDROID)
    target_sources(MedReminder PRIVATE src/platform/androidalarms.cpp)
elseif(IOS)
    target_sources(MedReminder PRIVATE src/platform/iosalarms.mm)
    set_source_files_properties(src/platform/iosalarms.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(MedReminder PRIVATE "-framework UserNotifications" "-framework UIKit")
    # App icon (ios/Assets.xcassets) and the Arabic name under it (ios/Info.plist.in).
    set(ios_assets "${CMAKE_CURRENT_SOURCE_DIR}/ios/Assets.xcassets")
    target_sources(MedReminder PRIVATE "${ios_assets}")
    set_source_files_properties("${ios_assets}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(MedReminder PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "دوايا"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.medreminder.app"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.medreminder.app"
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
    )
else()
    target_sources(MedReminder PRIVATE src/platform/desktopalarms.cpp)
endif()

target_include_directories(MedReminder PRIVATE src src/platform)

# Must come before qt_add_qml_module.
set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(MedReminder
    URI MedReminder
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/TodayPage.qml
        qml/CalendarPage.qml
        qml/DoseCapsule.qml
        qml/MedicationsPage.qml
        qml/MedicationEditor.qml
        qml/TimePickerDialog.qml
        qml/SettingsPage.qml
        qml/PermissionRow.qml
        qml/ChoiceRow.qml
        qml/AlarmDialog.qml
        qml/ShareDialog.qml
        qml/ImportPage.qml
        qml/ListAddedDialog.qml
        qml/Glyph.qml
)

set_target_properties(MedReminder PROPERTIES
    WIN32_EXECUTABLE TRUE
    QT_ANDROID_PACKAGE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/android"
    QT_ANDROID_PACKAGE_NAME "com.medreminder.app"
    QT_ANDROID_VERSION_CODE 1
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}"
    QT_ANDROID_LEGACY_PACKAGING ON   # compress native libraries: much smaller APK to send
)

target_link_libraries(MedReminder PRIVATE
    medcore
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# ---------------------------------------------------------------------------
# Unit tests (desktop only)
# ---------------------------------------------------------------------------
if(NOT ANDROID AND NOT IOS)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    enable_testing()
    qt_add_executable(tst_core tests/tst_core.cpp)
    set_target_properties(tst_core PROPERTIES WIN32_EXECUTABLE FALSE)
    target_link_libraries(tst_core PRIVATE medcore Qt6::Test)
    add_test(NAME tst_core COMMAND tst_core)
endif()

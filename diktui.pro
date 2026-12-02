QT += core gui qml quick quickcontrols2 widgets svg

CONFIG += c++17 release
TARGET = diktui
TEMPLATE = app

HEADERS += \
    src/backend.h \
    src/theme.h \
    src/tray.h

SOURCES += \
    src/main.cpp \
    src/backend.cpp \
    src/theme.cpp \
    src/tray.cpp

RESOURCES += src/resources.qrc

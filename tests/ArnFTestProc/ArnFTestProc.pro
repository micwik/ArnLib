# ArnLib function test helper: runs one case per process (ArnM life, preemptive script jobs),
# used by ArnFTest1. Needs only Qt (script jobs use Qt Qml).

CONFIG += ArnLibCompile

QT       -= gui

TARGET = ArnFTestProc
CONFIG   += console
CONFIG   -= app_bundle
CONFIG   -= release
CONFIG   += debug  # Asserts on, a Q_ASSERT hit in ArnLib shows as a helper crash

TEMPLATE = app

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += core
    ARN += client  # Needed by the script part
    ARN += scriptjs
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnFTestProc needs ArnLibCompile")
}

SOURCES += ArnFTestProc.cpp

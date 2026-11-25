# ArnLib function test helper: runs one ArnM life case per process, used by ArnFTest1.
# Needs only Qt.

CONFIG += ArnLibCompile

QT       -= gui

TARGET = ArnFTestProc
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += core
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnFTestProc needs ArnLibCompile")
}

SOURCES += ArnFTestProc.cpp

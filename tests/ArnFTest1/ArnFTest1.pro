# ArnLib function tests 1: tests that start helper processes (ArnFTestProc), e.g. the ArnM life
# cases that need a fresh process each. Needs only Qt.

CONFIG += ArnLibCompile

QT       -= gui
QT       += testlib
greaterThan(QT_MAJOR_VERSION, 5): QT += core5compat

TARGET = ArnFTest1
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

!equals(PWD, $$OUT_PWD):exists($$PWD/ArnFTest1.moc) {
    warning("Stale in-source build files in $$PWD (e.g. ArnFTest1.moc) break this build, run 'make distclean' there or delete them")
}

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += core
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnFTest1 needs ArnLibCompile")
}

SOURCES += ArnFTest1.cpp \
    FtArnM.cpp

HEADERS += \
    ../common/UtestCommon.hpp

# The helper program, built by tests.pro next to this one
FT_PROC = $$OUT_PWD/../ArnFTestProc/ArnFTestProc
win32: FT_PROC = $${FT_PROC}.exe
DEFINES += FT_PROCPATH=\\\"$$FT_PROC\\\"

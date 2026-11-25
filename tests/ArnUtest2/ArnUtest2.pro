# ArnLib unit tests 2: network (ArnServer <-> ArnClient over loopback), login security with a
# man in the middle proxy, and persist.
# All tests run in this one process.

CONFIG += ArnLibCompile

QT       -= gui
QT       += testlib
greaterThan(QT_MAJOR_VERSION, 5): QT += core5compat

TARGET = ArnUtest2
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

!equals(PWD, $$OUT_PWD):exists($$PWD/ArnUtest2.moc) {
    warning("Stale in-source build files in $$PWD (e.g. ArnUtest2.moc) break this build, run 'make distclean' there or delete them")
}

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += server
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnUtest2 needs ArnLibCompile (uses ArnLib internals)")
}

SOURCES += ArnUtest2.cpp \
    UtNet.cpp \
    UtNet2.cpp \
    UtMitm.cpp \
    UtPersist.cpp \
    ../common/UtestPeek.cpp

HEADERS += \
    ../common/UtestCommon.hpp

# Test-only self-signed certificates and keys, used for the own server certificate and MITM tests
DEFINES += UT_CERTDIR=\\\"$$PWD/certs/\\\"

# ArnLib unit tests 2: network (ArnServer <-> ArnClient over loopback) and persist.
# All tests run in this one process.

CONFIG += ArnLibCompile

# Usage of internal mDNS code (no external dependency)
# CONFIG += mDnsIntern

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
    ARN += discover
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnUtest2 needs ArnLibCompile (uses ArnLib internals)")
}

!mDnsIntern {
    win32:CONFIG(release, debug|release): LIBS +=  -ldns_sd
    else:win32:CONFIG(debug, debug|release): LIBS +=  -ldns_sd
    else:unix: LIBS += -ldns_sd
}

SOURCES += ArnUtest2.cpp \
    UtNet.cpp \
    UtNet2.cpp \
    UtPersist.cpp \
    UtDiscover.cpp \
    ../common/UtestPeek.cpp

HEADERS += \
    ../common/UtestCommon.hpp

# Test-only self-signed certificate and key, used for the own server certificate tests
DEFINES += UT_CERTDIR=\\\"$$PWD/certs/\\\"

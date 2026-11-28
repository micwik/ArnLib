# ArnLib unit tests 3: tests needing external libs, ZeroConf (mDNS / DNS-SD) and ArnDiscover.
# Needs the dns_sd lib (e.g. avahi compat) and for most tests a running mDNS daemon.
# All tests run in this one process.

CONFIG += ArnLibCompile

# Usage of internal mDNS code (no external dependency)
# CONFIG += mDnsIntern

QT       -= gui
QT       += testlib
greaterThan(QT_MAJOR_VERSION, 5): QT += core5compat

TARGET = ArnUtest3
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

!equals(PWD, $$OUT_PWD):exists($$PWD/ArnUtest3.moc) {
    warning("Stale in-source build files in $$PWD (e.g. ArnUtest3.moc) break this build, run 'make distclean' there or delete them")
}

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += server
    ARN += client
    ARN += discover
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnUtest3 needs ArnLibCompile (uses ArnLib internals)")
}

!mDnsIntern {
    win32:CONFIG(release, debug|release): LIBS +=  -ldns_sd
    else:win32:CONFIG(debug, debug|release): LIBS +=  -ldns_sd
    else:unix: LIBS += -ldns_sd
}

DEFINES += ARNUTEST3  # Also the UT3 parts of the common test files (UtestPeek)

SOURCES += ArnUtest3.cpp \
    UtDiscover.cpp \
    ../common/UtestPeek.cpp

HEADERS += \
    ../common/UtestCommon.hpp

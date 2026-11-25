# ArnLib function test helper, built WITHOUT the ArnLib resource (resource/ArnLib.qrc), so there
# is no built-in SSL certificate. Used by ArnFTest1 (FtSslNoRes). Needs only Qt.

CONFIG += ArnLibCompile

QT       -= gui

TARGET = ArnFTestNoRes
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

ArnLibCompile {
    ARN += server
    ARN += client
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnFTestNoRes needs ArnLibCompile")
}

# Remove the ArnLib resource (built-in certificate), the licenses resource stays
for(res, RESOURCES) {
    contains(res, .*ArnLib\\.qrc$): RESOURCES -= $$res
}

SOURCES += ArnFTestNoRes.cpp

# ArnLib tests, all in one program: the tests of ArnUtest1, ArnUtest2, ArnUtest3 (when
# configured in ../ArnUtestConf.pri) and ArnFTest1, run in this one process.

include(../ArnUtestConf.pri)

CONFIG += ArnLibCompile

# Usage of internal mDNS code (no external dependency), only used with ArnUtest3
# CONFIG += mDnsIntern

QT       -= gui
QT       += testlib
greaterThan(QT_MAJOR_VERSION, 5): QT += core5compat

TARGET = ArnTestAll
CONFIG   += console
CONFIG   -= app_bundle

TEMPLATE = app

for(dir, $$list(ArnUtest1 ArnUtest2 ArnUtest3 ArnFTest1 ArnTestAll)) {
    !equals(PWD, $$OUT_PWD):exists($$PWD/../$$dir/$${dir}.moc) {
        warning("Stale in-source build files in $$PWD/../$$dir break this build, run 'make distclean' there or delete them")
    }
}

QMAKE_CXXFLAGS_WARN_ON = -Wall -Wno-deprecated-declarations -Wno-deprecated-copy

DEFINES += ARNUTEST_ALL

ArnLibCompile {
    ARN += core
    ARN += client
    ARN += server
    ARN += qml
    ARN += scriptjs
    ArnUtest3: ARN += discover
    include(../../src/ArnLib.pri)
    INCLUDEPATH += $$PWD/../../src
} else {
    error("ArnTestAll needs ArnLibCompile (uses ArnLib internals)")
}

UT1 = $$PWD/../ArnUtest1
UT2 = $$PWD/../ArnUtest2
UT3 = $$PWD/../ArnUtest3
FT1 = $$PWD/../ArnFTest1

SOURCES += ArnTestAll.cpp \
    $$UT1/ArnUtest1.cpp \
    $$UT1/UtBase.cpp \
    $$UT1/UtItem.cpp \
    $$UT1/UtMonitor.cpp \
    $$UT1/UtSapi.cpp \
    $$UT1/UtQml.cpp \
    $$UT1/UtScript.cpp \
    $$UT1/UtLocal.cpp \
    $$UT1/UtRpc.cpp \
    $$UT2/ArnUtest2.cpp \
    $$UT2/UtNet.cpp \
    $$UT2/UtNet2.cpp \
    $$UT2/UtMitm.cpp \
    $$UT2/UtPersist.cpp \
    $$FT1/ArnFTest1.cpp \
    $$FT1/FtArnM.cpp \
    $$FT1/FtSslNoRes.cpp \
    $$FT1/FtScriptJobs.cpp \
    ../common/UtestPeek.cpp

HEADERS += \
    $$UT1/TestMQFlags.hpp \
    ../common/UtestCommon.hpp

# Test-only self-signed certificate and key, used for the own server certificate tests
DEFINES += UT_CERTDIR=\\\"$$UT2/certs/\\\"

# The helper programs of ArnFTest1, built by tests.pro next to this one
FT_PROC = $$OUT_PWD/../ArnFTestProc/ArnFTestProc
FT_NORES = $$OUT_PWD/../ArnFTestNoRes/ArnFTestNoRes
win32: FT_PROC = $${FT_PROC}.exe
win32: FT_NORES = $${FT_NORES}.exe
DEFINES += FT_PROCPATH=\\\"$$FT_PROC\\\"
DEFINES += FT_NORESPATH=\\\"$$FT_NORES\\\"

ArnUtest3 {
    DEFINES += ARNUTEST3
    SOURCES += \
        $$UT3/ArnUtest3.cpp \
        $$UT3/UtDiscover.cpp

    !mDnsIntern {
        win32:CONFIG(release, debug|release): LIBS +=  -ldns_sd
        else:win32:CONFIG(debug, debug|release): LIBS +=  -ldns_sd
        else:unix: LIBS += -ldns_sd
    }
}

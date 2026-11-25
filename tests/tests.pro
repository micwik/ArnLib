# ArnLib tests, build in a separate (shadow) build directory:
#   qmake6 <path>/tests/tests.pro && make
#   ArnUtest1/ArnUtest1 && ArnUtest2/ArnUtest2 && ArnUtest3/ArnUtest3
#   ArnFTest1/ArnFTest1
#   ArnTestAll/ArnTestAll   (all the tests in one program)
# ArnUtest1: local functionality. ArnUtest2: network (loopback) and persist. Both need only Qt.
# ArnUtest3: tests needing external libs (mDNS), switched in ArnUtestConf.pri.
# ArnFTest1: function tests using helper processes (ArnFTestProc, ArnFTestNoRes built without
# the ArnLib resource), needs only Qt.
include(ArnUtestConf.pri)

TEMPLATE = subdirs
SUBDIRS  = ArnUtest1 ArnUtest2
ArnUtest3: SUBDIRS += ArnUtest3
SUBDIRS += ArnFTestProc ArnFTestNoRes ArnFTest1 ArnTestAll
ArnFTest1.depends  = ArnFTestProc ArnFTestNoRes
ArnTestAll.depends = ArnFTestProc ArnFTestNoRes

# ArnLib tests, build in a separate (shadow) build directory:
#   qmake6 <path>/tests/tests.pro && make
#   ArnUtest1/ArnUtest1 && ArnUtest2/ArnUtest2 && ArnUtest3/ArnUtest3
#   ArnTestAll/ArnTestAll   (all the tests in one program)
# ArnUtest1: local functionality. ArnUtest2: network (loopback) and persist. Both need only Qt.
# ArnUtest3: tests needing external libs (mDNS), switched in ArnUtestConf.pri.
include(ArnUtestConf.pri)

TEMPLATE = subdirs
SUBDIRS  = ArnUtest1 ArnUtest2
ArnUtest3: SUBDIRS += ArnUtest3
SUBDIRS += ArnTestAll

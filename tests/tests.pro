# ArnLib tests, build in a separate (shadow) build directory:
#   qmake6 <path>/tests/tests.pro && make
#   ArnUtest1/ArnUtest1 && ArnUtest2/ArnUtest2 && ArnUtest3/ArnUtest3
#   ArnFTest1/ArnFTest1
#   ArnTestAll/ArnTestAll   (all the tests in one program)
#
# Where to put a test:
# ArnUtest1: local functionality in one process, no network, only Qt. Items, links, XStringMap,
#            MQFlags, RPC/SAPI over local pipes, monitor, QML, script and cooperative script jobs.
#            Deterministic and quick, a test here must not be able to hang or crash the process.
# ArnUtest2: network over loopback (ArnServer <-> ArnClient, sync, login, free paths, MITM
#            security cases) and persist. Only Qt.
# ArnUtest3: tests needing external libs or services (dns_sd/mDNS, ZeroConf), switched in
#            ArnUtestConf.pri.
# ArnFTest1: function tests needing a fresh process, run in a helper program (ArnFTestProc,
#            ArnFTestNoRes built without the ArnLib resource) with a timeout, so a hang or crash
#            fails only that test. ArnM setup and first use, process exit, no resource build, and
#            threads where a failure is a hang or crash (e.g. deleting preemptive script jobs).
#            Only Qt.
# ArnTestAll: all of the above in one program, add a new test file there too.
include(ArnUtestConf.pri)

TEMPLATE = subdirs
SUBDIRS  = ArnUtest1 ArnUtest2
ArnUtest3: SUBDIRS += ArnUtest3
SUBDIRS += ArnFTestProc ArnFTestNoRes ArnFTest1 ArnTestAll
ArnFTest1.depends  = ArnFTestProc ArnFTestNoRes
ArnTestAll.depends = ArnFTestProc ArnFTestNoRes

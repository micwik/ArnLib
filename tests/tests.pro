# ArnLib unit tests, build in a separate (shadow) build directory:
#   qmake6 <path>/tests/tests.pro && make
#   ArnUtest1/ArnUtest1 && ArnUtest2/ArnUtest2
# ArnUtest1: local functionality. ArnUtest2: network (loopback) and persist.
TEMPLATE = subdirs
SUBDIRS  = ArnUtest1 ArnUtest2

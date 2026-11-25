# Common settings for the ArnLib tests, included by tests.pro and ArnTestAll.pro.

# ArnUtest3 has the tests that need external libs: dns_sd (e.g. avahi compat lib and dev package)
# and a running mDNS daemon. Comment this out on a PC without them.
CONFIG += ArnUtest3

# ArnLib – Test coverage

| | |
|---|---|
| Commit | `088d6c6` (`088d6c68e8ff23742a54df624728cdf4a9172644`), branch `fix2026`, **plus the uncommitted coverage tests and the L43/L44 fixes** in the working tree |
| Commit date | 2026-11-29 11:26:57 +0100 |
| Report date | 2026-11-29 |
| Build | Qt 6.6.3, gcc 13.3.1 (`--coverage -O0`), Linux x86_64, `scriptjs` (QJSEngine), dns_sd (avahi) |
| Tests | `ArnTestAll` (all 17 test classes of ArnUtest1/2/3 and ArnFTest1, with the ArnFTest1 helper processes): **404 passed, 1 failed, 0 skipped** |
| Result | **90.2 % line coverage, 91.5 % function coverage** of `src/` (11626 of 12895 lines, 1933 of 2112 functions) |
| Previous | 79.0 % lines, 77.6 % functions at `e1856cf` (368 tests) |

The one failure in the coverage run was `UtNet2::testRemoteKillDone`, from a library bug the new tests found (L45 in [improve_2026.md](improve_2026.md)): an `ArnServerRemote` deleted while a client is connected (as in `testChatAndKill`) left its session folder, so the next remote test saw two sessions. L45 is now fixed, with the new test `UtNet2::testRemoteDeletedSessionFolder`. After the fix, `ArnTestAll` passes in full with the normal (not instrumented) builds: **406 passed, 0 failed** on both Qt 6.6.3 and Qt 5.15.2. The coverage run was not repeated after the fix (a few more Server lines would be run). All numbers below are from that instrumented Qt 6.6.3 run.

## How it was measured

- **Build and run:** `tests/tests.pro` was built in a separate shadow build with gcc `--coverage -O0` and run once as `ArnTestAll`. The helper programs ArnFTestProc and ArnFTestNoRes are instrumented too.
- **Collection:** `gcov-13 --json-format` was read for every object file of the three programs. A source line counts as run if any of the three programs ran it.
- **Scope:** all of `src/`, including the inline code in `src/ArnInc/*.hpp` and `src/private/*.hpp`. Left out are `src/mDNS/` (third party, not built here: dns_sd is used) and the moc/qrc generated files.
- **Class:** each line is counted for the class of its function, read from the demangled name. `XPrivate` is counted as `X`, a lambda for the function it is in, a free function for its namespace (`Arn`), and a file static as `(file) <file>`.
- **Module:** the source groups of `src/ArnLib.pri`. Base: `Arn`, `XStringMap`, `MQFlags`, compat and math. Core: `ArnM`, link, items, events, pipe, valve. Client: sync, login, client, item net, RPC/SAPI, monitor, depend. Server: server, server remote, persist. Then Script, QML, Discover and ZeroConf.

**Not measured** (not compiled in this build, so not in the numbers at all):
- the QtScript branch of the script code (Qt 4/5 without scriptjs)
- Qt 4/5-only `#if` code, and Windows/Android code
- `src/mDNS/` (only used with `mDnsIntern`)
- inline or template code in headers that no test instantiates (gcov only sees code that was generated)

Coverage shows which code ran, not that its result was checked.

## Per module

Target: at least 85 % lines and 80 % functions for every module. All modules are now above it.

| Module | Lines | Run | Line cov | Functions run | Func cov | Before (lines) |
|---|---:|---:|---:|---:|---:|---:|
| Base | 1295 | 1205 | 93.1 % | 255 / 283 | 90.1 % | 92.3 % |
| Core | 3404 | 3082 | 90.5 % | 585 / 630 | 92.9 % | 80.5 % |
| Client | 4124 | 3641 | 88.3 % | 420 / 472 | 89.0 % | 85.8 % |
| Server | 1291 | 1133 | 87.8 % | 156 / 173 | 90.2 % | 78.2 % |
| Script | 802 | 786 | 98.0 % | 167 / 172 | 97.1 % | 71.8 % |
| QML | 522 | 474 | 90.8 % | 106 / 117 | 90.6 % | 38.3 % |
| Discover | 931 | 831 | 89.3 % | 145 / 162 | 89.5 % | 55.2 % |
| ZeroConf | 526 | 474 | 90.1 % | 99 / 103 | 96.1 % | 77.6 % |
| **Total** | **12895** | **11626** | **90.2 %** | **1933 / 2112** | **91.5 %** | **79.0 %** |

The line counts differ a little from the previous report: the L43/L44 fixes added code (Core, QML), and header inline code is only counted once a test instantiates it (Discover +4 lines).

## Added tests

| Module | Estimated | Added | Tests |
|---|---:|---:|---|
| Base | 0 | 0 | |
| Client | 0 | 0 | (rose from the other tests) |
| Core | 7 | 4 | `UtItem`: `testAdaptItemApi`, `testAdaptItemModesAndEvents`, `testAtomicOpProviderBeforeOpen`; `UtNet2::testAtomicOpOverNet` (`ArnEvAtomicOp` over the net) |
| Server | 5 | 5 | `UtPersist`: `testPersistArchiveLoadTest`, `testPersistMandatoryFolderRestart`, `testPersistSapiRmFolder`; `UtNet2`: `testRemoteKillDone`, `testServerSettings` |
| Script | 7 | 8 | `UtScript`: `testScriptItemProperties`, `testScriptArnInterfaceMore`, `testScriptMonitorAndDepend`, `testScriptJobControl`, `testScriptJobRestart`, `testScriptJobSleep`, `testScriptJobFile`; `FtScriptJobs::testPreemptiveRestart` (ArnFTest1 helper mode `preemRestart`) |
| QML | 9 | 10 | `UtQml`: `testQmlItemProperties`, `testQmlItemModes`, `testQmlItemVariantType`, `testQmlItemDelay`, `testQmlXStringMapMethods`, `testQmlMQtObject`, `testQmlSapi`, `testQmlArnUrlComponent`, `testQmlArnUrlLateValue`, `testQmlMonitorClientId` |
| Discover | 9 | 7 | `UtDiscover`: `testDiscoverInfoNull`, `testDiscoverResolverResolve`, `testDiscoverResolverUnknown`, `testDiscoverBrowserTowardStateAndRemove`, `testDiscoverBrowserTypeFilter`, `testDiscoverConnectorResolver`, `testDiscoverConnectorExternalConnect` |
| ZeroConf | 3 | 3 | `UtDiscover`: `testZeroConfAccessors`, `testZeroConfTimeouts`, `testZeroConfQtDnsLookup` |
| **Total** | **≈ 40** | **37** | |

The Discover and ZeroConf tests need the mDNS daemon (avahi) and skip without it, except `testDiscoverInfoNull`, `testZeroConfAccessors` and `testZeroConfQtDnsLookup`.

**Bugs found by the new tests** (see [improve_2026.md](improve_2026.md), Review 5):
- **L43** (fixed): `setAtomicOpProvider()` before open was lost, e.g. the QML `atomicOpProvider` property set before `path`.
- **L44** (fixed): the QML `XStringMap.toMap()` returned a `QMultiMap`, so QML got no JS object.
- **L45** (fixed after this coverage run, test `UtNet2::testRemoteDeletedSessionFolder`): session folders were left after `ArnServerRemote` was deleted with connected sessions.

## Estimation

| Module | Rating | Comment |
|---|---|---|
| Base | Good | `Arn` helpers 98 %, `XStringMap` 92 %, `EnumTxt` 91 %. The unrun parts are mostly rarely used overloads. |
| Core | Good | `ArnAdaptItem` 96 % (was 32 %), `ArnLink` 95 %, `ArnItem` 95 %, `ArnEvAtomicOp` 89 % (was 0 %), `ArnM` 84 %, `ArnBasicItem` 84 %. Lowest: `ArnItemValve` 76 %, `ArnCoreItem` 78 %, `ArnPipe` 79 %. |
| Client | Good | `ArnSync` 91 %, `ArnSyncLogin` 87 %, `ArnRpc` 84 %, `ArnClient` 83 %, `ArnMonitor` 83 %. Most unrun lines are rare socket errors, host list corner cases and RPC type errors. |
| Server | Good | `ArnPersist` 89 %, `ArnServerRemote` 93 %, `ArnServer` 87 %, `ArnServerRemoteSession` 86 %. `ArnVcs` (the version control stubs in the persist code) is 17 % and was left out of the target by decision. `ArnPersist::destroyRpc()` is never connected (dead code). |
| Script | Good | `ArnScriptJobs` 99 %, `ArnItemJs` 97 %, `ArnInterface` and the JS `ArnMonitor`/`ArnDepend`/`ArnDependOffer` 100 %. |
| QML | Good | `ArnItemQml` 93 %, `ArnSapiQml` 90 %, the `arn:` URL loader 81–85 %, `XStringMapQml` 98 %, `QmlMQtObject` 100 %. Lowest: `QmlMFileIO` 79 % (file error paths). |
| Discover | Good | `ArnDiscoverConnector` 93 %, `ArnDiscoverBrowserB` 89 %, `ArnDiscoverResolver` 87 %, `ArnDiscoverAdvertise` 85 %, `ArnDiscoverRemote` 85 %. Tested against the local avahi daemon only, not with real remote peers. |
| ZeroConf | Good | Resolve 96 %, browse 99 %, register 88 %, lookup 84 %. With avahi (no `MDNS_HAVE_LOOKUP`) every host lookup uses Qt DNS, so the mDNS lookup and its operation timeout can't run in this build (only with `mDnsIntern`). |

**Overall:** about 90 % of the built library code runs in the tests, and every module is at 87.8 % or higher. The remaining unrun lines are mostly error paths (I/O, socket and database errors), the `ArnVcs` stubs and platform branches.

## Per source file

### Base
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/Arn.cpp` | 145 | 140 | 96.6 % | 24 / 25 | 96.0 % |
| `src/ArnCompat.cpp` | 13 | 13 | 100.0 % | 5 / 5 | 100.0 % |
| `src/ArnInc/Arn.hpp` | 13 | 13 | 100.0 % | 69 / 74 | 93.2 % |
| `src/ArnInc/ArnCompat.hpp` | 19 | 19 | 100.0 % | 9 / 9 | 100.0 % |
| `src/ArnInc/ArnError.hpp` | 1 | 1 | 100.0 % | 7 / 7 | 100.0 % |
| `src/ArnInc/MQFlags.hpp` | 3 | 1 | 33.3 % | 3 / 4 | 75.0 % |
| `src/ArnInc/Math.hpp` | 15 | 15 | 100.0 % | 10 / 10 | 100.0 % |
| `src/ArnInc/XStringMap.hpp` | 3 | 3 | 100.0 % | 8 / 9 | 88.9 % |
| `src/ArnMath.cpp` | 15 | 15 | 100.0 % | 6 / 6 | 100.0 % |
| `src/ArnXStringMap.cpp` | 604 | 558 | 92.4 % | 70 / 84 | 83.3 % |
| `src/MQFlags.cpp` | 464 | 427 | 92.0 % | 44 / 50 | 88.0 % |

### Core
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnAdaptItem.cpp` | 389 | 372 | 95.6 % | 84 / 88 | 95.5 % |
| `src/ArnBasicItem.cpp` | 730 | 620 | 84.9 % | 99 / 110 | 90.0 % |
| `src/ArnCoreItem.cpp` | 27 | 21 | 77.8 % | 5 / 7 | 71.4 % |
| `src/ArnEvent.cpp` | 177 | 169 | 95.5 % | 39 / 42 | 92.9 % |
| `src/ArnInc/ArnAdaptItem.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnBasicItem.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnCoreItem.hpp` | 1 | 1 | 100.0 % | 6 / 6 | 100.0 % |
| `src/ArnInc/ArnEvent.hpp` | 47 | 47 | 100.0 % | 31 / 34 | 91.2 % |
| `src/ArnInc/ArnItem.hpp` | 106 | 106 | 100.0 % | 55 / 55 | 100.0 % |
| `src/ArnInc/ArnItemB.hpp` | 1 | 1 | 100.0 % | 1 / 1 | 100.0 % |
| `src/ArnInc/ArnItemValve.hpp` | 2 | 2 | 100.0 % | 5 / 6 | 83.3 % |
| `src/ArnInc/ArnLinkHandle.hpp` | 2 | 2 | 100.0 % | 7 / 7 | 100.0 % |
| `src/ArnInc/ArnM.hpp` | 8 | 8 | 100.0 % | 4 / 4 | 100.0 % |
| `src/ArnInc/ArnPipe.hpp` | 8 | 3 | 37.5 % | 2 / 6 | 33.3 % |
| `src/ArnItem.cpp` | 211 | 191 | 90.5 % | 36 / 41 | 87.8 % |
| `src/ArnItemB.cpp` | 177 | 177 | 100.0 % | 38 / 38 | 100.0 % |
| `src/ArnItemValve.cpp` | 54 | 41 | 75.9 % | 8 / 11 | 72.7 % |
| `src/ArnLink.cpp` | 724 | 686 | 94.8 % | 71 / 72 | 98.6 % |
| `src/ArnLink.hpp` | 1 | 1 | 100.0 % | 4 / 4 | 100.0 % |
| `src/ArnLinkHandle.cpp` | 45 | 45 | 100.0 % | 12 / 12 | 100.0 % |
| `src/ArnM.cpp` | 610 | 518 | 84.9 % | 59 / 64 | 92.2 % |
| `src/ArnPipe.cpp` | 78 | 65 | 83.3 % | 13 / 16 | 81.2 % |
| `src/private/ArnBasicItem_p.hpp` | 4 | 4 | 100.0 % | 2 / 2 | 100.0 % |

### Client
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnClient.cpp` | 673 | 565 | 84.0 % | 77 / 92 | 83.7 % |
| `src/ArnDepend.cpp` | 175 | 155 | 88.6 % | 24 / 27 | 88.9 % |
| `src/ArnInc/ArnClient.hpp` | 11 | 11 | 100.0 % | 11 / 11 | 100.0 % |
| `src/ArnInc/ArnDepend.hpp` | 3 | 2 | 66.7 % | 3 / 4 | 75.0 % |
| `src/ArnInc/ArnMonEvent.hpp` | 2 | 2 | 100.0 % | 2 / 5 | 40.0 % |
| `src/ArnInc/ArnMonitor.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnRpc.hpp` | 29 | 25 | 86.2 % | 25 / 31 | 80.6 % |
| `src/ArnInc/ArnSapi.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnItemNet.cpp` | 236 | 224 | 94.9 % | 45 / 48 | 93.8 % |
| `src/ArnItemNet.hpp` | 1 | 1 | 100.0 % | 1 / 1 | 100.0 % |
| `src/ArnMonitor.cpp` | 218 | 182 | 83.5 % | 26 / 30 | 86.7 % |
| `src/ArnRpc.cpp` | 959 | 815 | 85.0 % | 50 / 58 | 86.2 % |
| `src/ArnSapi.cpp` | 50 | 47 | 94.0 % | 9 / 10 | 90.0 % |
| `src/ArnSync.cpp` | 1591 | 1456 | 91.5 % | 109 / 116 | 94.0 % |
| `src/ArnSync.hpp` | 3 | 3 | 100.0 % | 8 / 8 | 100.0 % |
| `src/ArnSyncLogin.cpp` | 159 | 139 | 87.4 % | 22 / 23 | 95.7 % |
| `src/ArnSyncLogin.hpp` | 2 | 2 | 100.0 % | 2 / 2 | 100.0 % |
| `src/private/ArnDepend_p.hpp` | 6 | 6 | 100.0 % | 1 / 1 | 100.0 % |
| `src/private/ArnRpc_p.hpp` | 4 | 4 | 100.0 % | 1 / 1 | 100.0 % |

### Server
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnPersist.hpp` | 11 | 11 | 100.0 % | 13 / 13 | 100.0 % |
| `src/ArnInc/ArnPersistSapi.hpp` | 1 | 1 | 100.0 % | 1 / 1 | 100.0 % |
| `src/ArnInc/ArnServer.hpp` | 3 | 3 | 100.0 % | 6 / 6 | 100.0 % |
| `src/ArnInc/ArnServerRemote.hpp` | 3 | 3 | 100.0 % | 8 / 8 | 100.0 % |
| `src/ArnPersist.cpp` | 737 | 639 | 86.7 % | 56 / 71 | 78.9 % |
| `src/ArnServer.cpp` | 322 | 288 | 89.4 % | 52 / 53 | 98.1 % |
| `src/ArnServerRemote.cpp` | 214 | 188 | 87.9 % | 20 / 21 | 95.2 % |

### Script
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnInterface.hpp` | 36 | 36 | 100.0 % | 26 / 26 | 100.0 % |
| `src/ArnInc/ArnScript.hpp` | 8 | 6 | 75.0 % | 3 / 4 | 75.0 % |
| `src/ArnInc/ArnScriptJob.hpp` | 4 | 3 | 75.0 % | 3 / 4 | 75.0 % |
| `src/ArnInc/ArnScriptJobs.hpp` | 10 | 10 | 100.0 % | 3 / 3 | 100.0 % |
| `src/ArnScript.cpp` | 202 | 195 | 96.5 % | 41 / 42 | 97.6 % |
| `src/ArnScriptJob.cpp` | 308 | 304 | 98.7 % | 55 / 57 | 96.5 % |
| `src/ArnScriptJobs.cpp` | 234 | 232 | 99.1 % | 36 / 36 | 100.0 % |

### QML
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnQml.hpp` | 57 | 53 | 93.0 % | 31 / 33 | 93.9 % |
| `src/ArnQml.cpp` | 356 | 326 | 91.6 % | 57 / 65 | 87.7 % |
| `src/ArnQmlMQt.cpp` | 37 | 37 | 100.0 % | 11 / 11 | 100.0 % |
| `src/ArnQmlMSystem.cpp` | 72 | 58 | 80.6 % | 7 / 8 | 87.5 % |

### Discover
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnDiscover.cpp` | 523 | 462 | 88.3 % | 80 / 89 | 89.9 % |
| `src/ArnDiscoverConnect.cpp` | 248 | 231 | 93.1 % | 27 / 29 | 93.1 % |
| `src/ArnDiscoverRemote.cpp` | 141 | 119 | 84.4 % | 13 / 18 | 72.2 % |
| `src/ArnInc/ArnDiscover.hpp` | 17 | 17 | 100.0 % | 22 / 22 | 100.0 % |
| `src/ArnInc/ArnDiscoverConnect.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnDiscoverRemote.hpp` | 1 | 1 | 100.0 % | 1 / 2 | 50.0 % |

### ZeroConf
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnZeroConf.hpp` | 37 | 37 | 100.0 % | 25 / 25 | 100.0 % |
| `src/ArnZeroConf.cpp` | 489 | 437 | 89.4 % | 74 / 78 | 94.9 % |

## Per class

Sorted by line coverage within each module (lowest first). This table lists only classes with at least 5 counted lines. The small helper types left out are the `MQ_DECLARE_*` enum and flag structs (e.g. `Arn::ObjectMode`, `ArnRpc::Invoke`), slot structs and file init code. Together they have 72 lines, of which 68 run.


### Base
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `Arn::EnumTxt` | 446 | 407 | 91.3 % | 41 / 48 | 85.4 % |
| `Arn::XStringMap` | 605 | 559 | 92.4 % | 71 / 85 | 83.5 % |
| `Arn` | 199 | 194 | 97.5 % | 51 / 52 | 98.1 % |
| `Arn::EnumTxt::EnumTxtKey` | 14 | 14 | 100.0 % | 2 / 2 | 100.0 % |
| `Arn::EnumTxt::SubEnumEntry` | 6 | 6 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnRegExp` | 13 | 13 | 100.0 % | 5 / 5 | 100.0 % |

### Core
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnItemValve` | 55 | 42 | 76.4 % | 9 / 13 | 69.2 % |
| `ArnCoreItem` | 27 | 21 | 77.8 % | 5 / 7 | 71.4 % |
| `ArnPipe` | 86 | 68 | 79.1 % | 15 / 22 | 68.2 % |
| `ArnBasicItem` | 698 | 588 | 84.2 % | 98 / 109 | 89.9 % |
| `ArnM` | 573 | 483 | 84.3 % | 53 / 58 | 91.4 % |
| `ArnEvModeChange` | 16 | 14 | 87.5 % | 5 / 6 | 83.3 % |
| `ArnEvAtomicOp` | 18 | 16 | 88.9 % | 6 / 7 | 85.7 % |
| `ArnThreadComCaller` | 19 | 17 | 89.5 % | 4 / 4 | 100.0 % |
| `ArnItem` | 307 | 290 | 94.5 % | 87 / 91 | 95.6 % |
| `ArnLink` | 719 | 681 | 94.7 % | 70 / 71 | 98.6 % |
| `ArnEvent` | 76 | 72 | 94.7 % | 13 / 14 | 92.9 % |
| `ArnAdaptItem` | 390 | 373 | 95.6 % | 86 / 90 | 95.6 % |
| `(file) ArnBasicItem` | 9 | 9 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnBasicItemEventHandler` | 28 | 28 | 100.0 % | 4 / 4 | 100.0 % |
| `ArnEvLinkCreate` | 21 | 21 | 100.0 % | 7 / 7 | 100.0 % |
| `ArnEvMonitor` | 19 | 19 | 100.0 % | 7 / 7 | 100.0 % |
| `ArnEvRefChange` | 10 | 10 | 100.0 % | 4 / 4 | 100.0 % |
| `ArnEvRetired` | 25 | 25 | 100.0 % | 8 / 8 | 100.0 % |
| `ArnEvValueChange` | 26 | 26 | 100.0 % | 7 / 7 | 100.0 % |
| `ArnEvZeroRef` | 10 | 10 | 100.0 % | 4 / 4 | 100.0 % |
| `ArnItemB` | 178 | 178 | 100.0 % | 39 / 39 | 100.0 % |
| `ArnLinkHandle` | 45 | 45 | 100.0 % | 12 / 12 | 100.0 % |
| `ArnLinkValue` | 5 | 5 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnThreadCom` | 12 | 12 | 100.0 % | 3 / 3 | 100.0 % |
| `ArnThreadComProxyLock` | 13 | 13 | 100.0 % | 2 / 2 | 100.0 % |
| `MQBasicTimer` | 7 | 7 | 100.0 % | 4 / 4 | 100.0 % |

### Client
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnClient` | 645 | 537 | 83.3 % | 74 / 89 | 83.1 % |
| `ArnMonitor` | 216 | 180 | 83.3 % | 27 / 31 | 87.1 % |
| `ArnRpc` | 929 | 784 | 84.4 % | 51 / 60 | 85.0 % |
| `ArnDepend` | 129 | 112 | 86.8 % | 15 / 18 | 83.3 % |
| `ArnSyncLogin` | 159 | 139 | 87.4 % | 22 / 23 | 95.7 % |
| `ArnItemNetEar` | 44 | 39 | 88.6 % | 4 / 4 | 100.0 % |
| `ArnSync` | 1570 | 1435 | 91.4 % | 107 / 114 | 93.9 % |
| `ArnDependOffer` | 49 | 45 | 91.8 % | 12 / 13 | 92.3 % |
| `ArnSapi` | 51 | 48 | 94.1 % | 11 / 12 | 91.7 % |
| `ArnDynamicSignals` | 38 | 36 | 94.7 % | 3 / 3 | 100.0 % |
| `ArnItemNet` | 193 | 186 | 96.4 % | 42 / 45 | 93.3 % |
| `(file) ArnSync` | 22 | 22 | 100.0 % | 5 / 5 | 100.0 % |
| `ArnClientReg` | 30 | 30 | 100.0 % | 6 / 6 | 100.0 % |
| `ArnDependSlot` | 6 | 6 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnRpc::ArgInfo` | 11 | 11 | 100.0 % | 1 / 1 | 100.0 % |

### Server
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnVcs` | 29 | 5 | 17.2 % | 2 / 14 | 14.3 % |
| `ArnSslServer` | 19 | 15 | 78.9 % | 4 / 4 | 100.0 % |
| `ArnServerRemoteSession` | 159 | 137 | 86.2 % | 11 / 11 | 100.0 % |
| `ArnServer` | 236 | 206 | 87.3 % | 39 / 40 | 97.5 % |
| `ArnPersist` | 679 | 605 | 89.1 % | 51 / 54 | 94.4 % |
| `ArnServerRemote` | 57 | 53 | 93.0 % | 11 / 12 | 91.7 % |
| `(file) ArnPersist` | 9 | 9 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnItemPersist` | 30 | 30 | 100.0 % | 12 / 12 | 100.0 % |
| `ArnServerSession` | 69 | 69 | 100.0 % | 12 / 12 | 100.0 % |

### Script
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnScriptJob` | 8 | 7 | 87.5 % | 4 / 5 | 80.0 % |
| `ArnScript` | 83 | 77 | 92.8 % | 12 / 13 | 92.3 % |
| `ArnItemJs` | 94 | 91 | 96.8 % | 21 / 22 | 95.5 % |
| `ArnScriptJobB` | 162 | 158 | 97.5 % | 28 / 30 | 93.3 % |
| `ArnScriptWatchdogThread` | 55 | 54 | 98.2 % | 11 / 11 | 100.0 % |
| `ArnScriptJobs` | 106 | 105 | 99.1 % | 12 / 12 | 100.0 % |
| `ArnDepJs` | 15 | 15 | 100.0 % | 5 / 5 | 100.0 % |
| `ArnDepOfferJs` | 6 | 6 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnInterface` | 36 | 36 | 100.0 % | 26 / 26 | 100.0 % |
| `ArnJsGlobal` | 6 | 6 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnMonitorJs` | 6 | 6 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnScriptJobControl` | 89 | 89 | 100.0 % | 14 / 14 | 100.0 % |
| `ArnScriptJobFactory` | 16 | 16 | 100.0 % | 4 / 4 | 100.0 % |
| `ArnScriptJobSingle` | 47 | 47 | 100.0 % | 6 / 6 | 100.0 % |
| `ArnScriptJobThread` | 14 | 14 | 100.0 % | 3 / 3 | 100.0 % |
| `ArnScriptJobs::JobSlot` | 9 | 9 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnScriptWatchdog` | 37 | 37 | 100.0 % | 8 / 8 | 100.0 % |
| `ArnScriptWatchdogRun` | 12 | 12 | 100.0 % | 4 / 4 | 100.0 % |

### QML
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `Arn::QmlMFileIO` | 68 | 54 | 79.4 % | 6 / 7 | 85.7 % |
| `ArnNetworkAccessManager` | 26 | 21 | 80.8 % | 2 / 2 | 100.0 % |
| `ArnNetworkReply` | 80 | 68 | 85.0 % | 11 / 15 | 73.3 % |
| `ArnSapiQml` | 41 | 37 | 90.2 % | 6 / 8 | 75.0 % |
| `Arn::QmlMSys` | 26 | 24 | 92.3 % | 2 / 3 | 66.7 % |
| `ArnItemQml` | 110 | 102 | 92.7 % | 24 / 26 | 92.3 % |
| `ArnMonitorQml` | 32 | 30 | 93.8 % | 9 / 10 | 90.0 % |
| `Arn::XStringMapQml` | 55 | 54 | 98.2 % | 21 / 21 | 100.0 % |
| `Arn::QmlMQtObject` | 37 | 37 | 100.0 % | 11 / 11 | 100.0 % |
| `ArnQml` | 40 | 40 | 100.0 % | 7 / 7 | 100.0 % |

### Discover
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnDiscoverRemote` | 142 | 120 | 84.5 % | 14 / 20 | 70.0 % |
| `ArnDiscoverAdvertise` | 123 | 104 | 84.6 % | 21 / 26 | 80.8 % |
| `ArnDiscoverResolver` | 23 | 20 | 87.0 % | 8 / 9 | 88.9 % |
| `ArnDiscoverBrowserB` | 299 | 266 | 89.0 % | 33 / 35 | 94.3 % |
| `ArnDiscoverInfo` | 79 | 73 | 92.4 % | 24 / 25 | 96.0 % |
| `ArnDiscoverConnector` | 249 | 232 | 93.2 % | 29 / 31 | 93.5 % |
| `ArnDiscoverBrowser` | 13 | 13 | 100.0 % | 6 / 6 | 100.0 % |

### ZeroConf
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
CHECK sums equal total: True {'lines': 12895, 'hit': 11626, 'funcs': 2112, 'fhit': 1933}

| `ArnZeroConfIntern` | 45 | 37 | 82.2 % | 3 / 4 | 75.0 % |
| `ArnZeroConfLookup` | 81 | 68 | 84.0 % | 14 / 15 | 93.3 % |
| `ArnZeroConfRegister` | 91 | 80 | 87.9 % | 18 / 19 | 94.7 % |
| `ArnZeroConfB` | 157 | 141 | 89.8 % | 29 / 30 | 96.7 % |
| `ArnZeroConfResolve` | 75 | 72 | 96.0 % | 15 / 15 | 100.0 % |
| `ArnZeroConfBrowser` | 76 | 75 | 98.7 % | 13 / 13 | 100.0 % |

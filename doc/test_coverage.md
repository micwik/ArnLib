# ArnLib – Test coverage

| | |
|---|---|
| Commit | `e1856cf` (`e1856cfc732aeae6e8ce53661103e44d61ce7919`), branch `fix2026` |
| Commit date | 2026-11-29 03:05:28 +0100 |
| Report date | 2026-11-29 |
| Build | Qt 6.6.3, gcc 13.3.1 (`--coverage -O0`), Linux x86_64, `scriptjs` (QJSEngine), dns_sd (avahi) |
| Tests | `ArnTestAll` (all 17 test classes of ArnUtest1/2/3 and ArnFTest1, with the ArnFTest1 helper processes): **368 passed, 0 failed, 0 skipped** |
| Result | **79.0 % line coverage, 77.6 % function coverage** of `src/` (10171 of 12879 lines, 1637 of 2110 functions) |

The same `ArnTestAll` also passes with Qt 5.15.2 (368 passed), but that build is not instrumented, so all numbers below are from the Qt 6.6.3 run.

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

| Module | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| Base | 1295 | 1195 | 92.3 % | 248 / 283 | 87.6 % |
| Core | 3399 | 2736 | 80.5 % | 512 / 630 | 81.3 % |
| Client | 4124 | 3538 | 85.8 % | 408 / 472 | 86.4 % |
| Server | 1291 | 1009 | 78.2 % | 145 / 173 | 83.8 % |
| Script | 802 | 576 | 71.8 % | 107 / 172 | 62.2 % |
| QML | 515 | 197 | 38.3 % | 41 / 117 | 35.0 % |
| Discover | 927 | 512 | 55.2 % | 93 / 160 | 58.1 % |
| ZeroConf | 526 | 408 | 77.6 % | 83 / 103 | 80.6 % |
| **Total** | **12879** | **10171** | **79.0 %** | **1637 / 2110** | **77.6 %** |

## Estimation

Each module is rated by its numbers and by how important the uncovered code is.

| Module | Rating | Comment |
|---|---|---|
| Base | Good | `Arn` helpers 98 %, `EnumTxt` 91 %, `XStringMap` 91 % (including malformed input and fuzz tests). The unrun parts are mostly rarely used overloads. |
| Core | Good, one gap | `ArnItemB` 100 %, `ArnItem` 94 %, `ArnLink` 89 %, `ArnM` 83 %, `ArnBasicItem` 81 %. Gaps: `ArnAdaptItem` 32 % (most of its thread safe wrapper API is never called), `ArnEvAtomicOp` 0 % (atomic op requests sent to the twin when neither side is the op provider), `ArnPipe` 79 %, `ArnItemValve` 76 %. |
| Client | Good | The network core is well covered: `ArnSync` 88 %, `ArnSyncLogin` 87 %, `ArnItemNet` 96 %, `ArnClient` 82 %, `ArnRpc` 82 %, `ArnMonitor` 82 %. Most unrun lines are error and edge paths, such as rare socket errors, host list corner cases and RPC type errors. `ArnDependOffer` is 71 %. |
| Server | Fair | `ArnPersist` 78 %, `ArnServer` 74 %, `ArnServerRemote` 84 %. `ArnVcs` (the version control stubs in the persist code) is 17 %. The unrun persist lines are mostly I/O and database error paths. |
| Script | Fair | The job machinery is well covered (`ArnScriptJobs` 90 %, watchdog 97–98 %, `ArnScript` 92 %). The script API wrappers are mostly unused by the tests: `ArnItemJs` 34 %, `ArnInterface` 25 %, and `ArnMonitorJs`, `ArnDepJs` and `ArnDepOfferJs` 0 %. |
| QML | Weak | `ArnQml` setup and `QmlMFileIO`/`QmlMSys` are covered. Not covered: `ArnSapiQml` 0 %, the `arn:` URL loader (`ArnNetworkAccessManager`, `ArnNetworkReply`) 0 %, and `QmlMQtObject` 0 % (not used anywhere). `ArnItemQml` is 34 % and `XStringMapQml` 31 %. |
| Discover | Weak | `ArnDiscoverAdvertise` 85 % and `ArnDiscoverRemote` 84 % are covered. `ArnDiscoverResolver` is 0 %, and `ArnDiscoverBrowserB` (44 %) and `ArnDiscoverConnector` (43 %) are only partly covered. Most of this needs mDNS with real peers. |
| ZeroConf | Fair | Register, browse and resolve run against the local avahi daemon (80–88 %). `ArnZeroConfLookup` is 56 %: the mDNS host lookup and its error paths. |

**Overall:** about 79 % of the built library code runs in the tests. The parts that matter most for correctness and security are covered well: sync and login, client, server, link and item core, persist, XStringMap and the script jobs, mostly at 80–95 %. The weak spots are API layers that are thin but used by applications: the QML types, the JS wrappers, `ArnAdaptItem`, and the discover resolver/connector.

### Most useful next tests

1. **QML:** `ArnSapi` in QML, a QML component loaded via an `arn:` URL (`ArnNetworkAccessManager`/`ArnNetworkReply`), and more `ArnItem` QML properties (ArnUtest1, `UtQml`).
2. **`ArnAdaptItem`:** the value setters and getters, modes, and the threaded use of the wrapper API (ArnUtest1, `UtItem`).
3. **JS wrappers:** `ArnMonitor`, `ArnDepend` and `ArnDependOffer` from a script, and the `ArnItemJs` properties (ArnUtest1, `UtScript`).
4. **Atomic op events** (`ArnEvAtomicOp`): `addValue()` on a bidirectional pair without an op provider (ArnUtest1).
5. **Discover:** `ArnDiscoverResolver` and the connector's resolve path against an advertised local service (ArnUtest3, skipped without mDNS).
6. **Persist error paths:** an unwritable persist dir, and a database open failure (ArnUtest2, `UtPersist`).

## Per source file

### Base
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/Arn.cpp` | 145 | 140 | 96.6 % | 24 / 25 | 96.0 % |
| `src/ArnCompat.cpp` | 13 | 13 | 100.0 % | 5 / 5 | 100.0 % |
| `src/ArnInc/Arn.hpp` | 13 | 13 | 100.0 % | 67 / 74 | 90.5 % |
| `src/ArnInc/ArnCompat.hpp` | 19 | 19 | 100.0 % | 9 / 9 | 100.0 % |
| `src/ArnInc/ArnError.hpp` | 1 | 1 | 100.0 % | 7 / 7 | 100.0 % |
| `src/ArnInc/MQFlags.hpp` | 3 | 1 | 33.3 % | 3 / 4 | 75.0 % |
| `src/ArnInc/Math.hpp` | 15 | 15 | 100.0 % | 10 / 10 | 100.0 % |
| `src/ArnInc/XStringMap.hpp` | 3 | 3 | 100.0 % | 8 / 9 | 88.9 % |
| `src/ArnMath.cpp` | 15 | 15 | 100.0 % | 6 / 6 | 100.0 % |
| `src/ArnXStringMap.cpp` | 604 | 548 | 90.7 % | 65 / 84 | 77.4 % |
| `src/MQFlags.cpp` | 464 | 427 | 92.0 % | 44 / 50 | 88.0 % |

### Core
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnAdaptItem.cpp` | 389 | 123 | 31.6 % | 23 / 88 | 26.1 % |
| `src/ArnBasicItem.cpp` | 725 | 588 | 81.1 % | 95 / 110 | 86.4 % |
| `src/ArnCoreItem.cpp` | 27 | 21 | 77.8 % | 5 / 7 | 71.4 % |
| `src/ArnEvent.cpp` | 177 | 159 | 89.8 % | 36 / 42 | 85.7 % |
| `src/ArnInc/ArnAdaptItem.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnBasicItem.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnCoreItem.hpp` | 1 | 1 | 100.0 % | 6 / 6 | 100.0 % |
| `src/ArnInc/ArnEvent.hpp` | 47 | 41 | 87.2 % | 26 / 34 | 76.5 % |
| `src/ArnInc/ArnItem.hpp` | 106 | 106 | 100.0 % | 55 / 55 | 100.0 % |
| `src/ArnInc/ArnItemB.hpp` | 1 | 1 | 100.0 % | 1 / 1 | 100.0 % |
| `src/ArnInc/ArnItemValve.hpp` | 2 | 2 | 100.0 % | 5 / 6 | 83.3 % |
| `src/ArnInc/ArnLinkHandle.hpp` | 2 | 2 | 100.0 % | 7 / 7 | 100.0 % |
| `src/ArnInc/ArnM.hpp` | 8 | 8 | 100.0 % | 4 / 4 | 100.0 % |
| `src/ArnInc/ArnPipe.hpp` | 8 | 3 | 37.5 % | 2 / 6 | 33.3 % |
| `src/ArnItem.cpp` | 211 | 190 | 90.0 % | 36 / 41 | 87.8 % |
| `src/ArnItemB.cpp` | 177 | 177 | 100.0 % | 38 / 38 | 100.0 % |
| `src/ArnItemValve.cpp` | 54 | 41 | 75.9 % | 8 / 11 | 72.7 % |
| `src/ArnLink.cpp` | 724 | 643 | 88.8 % | 71 / 72 | 98.6 % |
| `src/ArnLink.hpp` | 1 | 1 | 100.0 % | 4 / 4 | 100.0 % |
| `src/ArnLinkHandle.cpp` | 45 | 45 | 100.0 % | 12 / 12 | 100.0 % |
| `src/ArnM.cpp` | 610 | 513 | 84.1 % | 59 / 64 | 92.2 % |
| `src/ArnPipe.cpp` | 78 | 65 | 83.3 % | 13 / 16 | 81.2 % |
| `src/private/ArnBasicItem_p.hpp` | 4 | 4 | 100.0 % | 2 / 2 | 100.0 % |

### Client
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnClient.cpp` | 673 | 557 | 82.8 % | 76 / 92 | 82.6 % |
| `src/ArnDepend.cpp` | 175 | 138 | 78.9 % | 20 / 27 | 74.1 % |
| `src/ArnInc/ArnClient.hpp` | 11 | 11 | 100.0 % | 11 / 11 | 100.0 % |
| `src/ArnInc/ArnDepend.hpp` | 3 | 2 | 66.7 % | 2 / 4 | 50.0 % |
| `src/ArnInc/ArnMonEvent.hpp` | 2 | 2 | 100.0 % | 2 / 5 | 40.0 % |
| `src/ArnInc/ArnMonitor.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnRpc.hpp` | 29 | 25 | 86.2 % | 24 / 31 | 77.4 % |
| `src/ArnInc/ArnSapi.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnItemNet.cpp` | 236 | 224 | 94.9 % | 45 / 48 | 93.8 % |
| `src/ArnItemNet.hpp` | 1 | 1 | 100.0 % | 1 / 1 | 100.0 % |
| `src/ArnMonitor.cpp` | 218 | 178 | 81.7 % | 25 / 30 | 83.3 % |
| `src/ArnRpc.cpp` | 959 | 789 | 82.3 % | 48 / 58 | 82.8 % |
| `src/ArnSapi.cpp` | 50 | 47 | 94.0 % | 9 / 10 | 90.0 % |
| `src/ArnSync.cpp` | 1591 | 1408 | 88.5 % | 107 / 116 | 92.2 % |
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
| `src/ArnPersist.cpp` | 737 | 563 | 76.4 % | 51 / 71 | 71.8 % |
| `src/ArnServer.cpp` | 322 | 257 | 79.8 % | 48 / 53 | 90.6 % |
| `src/ArnServerRemote.cpp` | 214 | 171 | 79.9 % | 18 / 21 | 85.7 % |

### Script
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnInterface.hpp` | 36 | 9 | 25.0 % | 7 / 26 | 26.9 % |
| `src/ArnInc/ArnScript.hpp` | 8 | 0 | 0.0 % | 0 / 4 | 0.0 % |
| `src/ArnInc/ArnScriptJob.hpp` | 4 | 2 | 50.0 % | 2 / 4 | 50.0 % |
| `src/ArnInc/ArnScriptJobs.hpp` | 10 | 10 | 100.0 % | 3 / 3 | 100.0 % |
| `src/ArnScript.cpp` | 202 | 114 | 56.4 % | 21 / 42 | 50.0 % |
| `src/ArnScriptJob.cpp` | 308 | 232 | 75.3 % | 41 / 57 | 71.9 % |
| `src/ArnScriptJobs.cpp` | 234 | 209 | 89.3 % | 33 / 36 | 91.7 % |

### QML
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnQml.hpp` | 59 | 7 | 11.9 % | 8 / 34 | 23.5 % |
| `src/ArnQml.cpp` | 347 | 132 | 38.0 % | 26 / 64 | 40.6 % |
| `src/ArnQmlMQt.cpp` | 37 | 0 | 0.0 % | 0 / 11 | 0.0 % |
| `src/ArnQmlMSystem.cpp` | 72 | 58 | 80.6 % | 7 / 8 | 87.5 % |

### Discover
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnDiscover.cpp` | 523 | 275 | 52.6 % | 48 / 89 | 53.9 % |
| `src/ArnDiscoverConnect.cpp` | 248 | 106 | 42.7 % | 12 / 29 | 41.4 % |
| `src/ArnDiscoverRemote.cpp` | 141 | 119 | 84.4 % | 13 / 18 | 72.2 % |
| `src/ArnInc/ArnDiscover.hpp` | 13 | 10 | 76.9 % | 17 / 20 | 85.0 % |
| `src/ArnInc/ArnDiscoverConnect.hpp` | 1 | 1 | 100.0 % | 2 / 2 | 100.0 % |
| `src/ArnInc/ArnDiscoverRemote.hpp` | 1 | 1 | 100.0 % | 1 / 2 | 50.0 % |

### ZeroConf
| File | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `src/ArnInc/ArnZeroConf.hpp` | 37 | 35 | 94.6 % | 24 / 25 | 96.0 % |
| `src/ArnZeroConf.cpp` | 489 | 373 | 76.3 % | 59 / 78 | 75.6 % |

## Per class

Sorted by line coverage within each module (lowest first). This table lists only classes with at least 5 counted lines. The small helper types left out are the `MQ_DECLARE_*` enum and flag structs (e.g. `Arn::ObjectMode`, `ArnRpc::Invoke`), slot structs and file init code. Together they have 72 lines, of which 66 run.

### Base
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `Arn::XStringMap` | 605 | 549 | 90.7 % | 66 / 85 | 77.6 % |
| `Arn::EnumTxt` | 446 | 407 | 91.3 % | 41 / 48 | 85.4 % |
| `Arn` (namespace functions) | 199 | 194 | 97.5 % | 51 / 52 | 98.1 % |
| `Arn::EnumTxt::EnumTxtKey` | 14 | 14 | 100.0 % | 2 / 2 | 100.0 % |
| `Arn::EnumTxt::SubEnumEntry` | 6 | 6 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnRegExp` | 13 | 13 | 100.0 % | 5 / 5 | 100.0 % |

### Core
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnEvAtomicOp` | 18 | 0 | 0.0 % | 0 / 7 | 0.0 % |
| `ArnAdaptItem` | 390 | 124 | 31.8 % | 25 / 90 | 27.8 % |
| `ArnItemValve` | 55 | 42 | 76.4 % | 9 / 13 | 69.2 % |
| `(file) ArnBasicItem` | 9 | 7 | 77.8 % | 1 / 1 | 100.0 % |
| `ArnCoreItem` | 27 | 21 | 77.8 % | 5 / 7 | 71.4 % |
| `ArnPipe` | 86 | 68 | 79.1 % | 15 / 22 | 68.2 % |
| `ArnBasicItem` | 693 | 558 | 80.5 % | 94 / 109 | 86.2 % |
| `ArnM` | 573 | 478 | 83.4 % | 53 / 58 | 91.4 % |
| `ArnEvModeChange` | 16 | 14 | 87.5 % | 5 / 6 | 83.3 % |
| `ArnLink` | 719 | 638 | 88.7 % | 70 / 71 | 98.6 % |
| `ArnThreadComCaller` | 19 | 17 | 89.5 % | 4 / 4 | 100.0 % |
| `ArnItem` | 307 | 289 | 94.1 % | 87 / 91 | 95.6 % |
| `ArnEvent` | 76 | 72 | 94.7 % | 13 / 14 | 92.9 % |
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
| `ArnDependOffer` | 49 | 35 | 71.4 % | 8 / 13 | 61.5 % |
| `ArnDepend` | 129 | 105 | 81.4 % | 14 / 18 | 77.8 % |
| `ArnMonitor` | 216 | 176 | 81.5 % | 26 / 31 | 83.9 % |
| `ArnRpc` | 929 | 758 | 81.6 % | 49 / 60 | 81.7 % |
| `ArnClient` | 645 | 529 | 82.0 % | 73 / 89 | 82.0 % |
| `ArnSyncLogin` | 159 | 139 | 87.4 % | 22 / 23 | 95.7 % |
| `ArnSync` | 1570 | 1387 | 88.3 % | 105 / 114 | 92.1 % |
| `ArnItemNetEar` | 44 | 39 | 88.6 % | 4 / 4 | 100.0 % |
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
| `ArnServer` | 236 | 175 | 74.2 % | 35 / 40 | 87.5 % |
| `ArnPersist` | 679 | 529 | 77.9 % | 46 / 54 | 85.2 % |
| `ArnServerRemoteSession` | 159 | 125 | 78.6 % | 10 / 11 | 90.9 % |
| `ArnSslServer` | 19 | 15 | 78.9 % | 4 / 4 | 100.0 % |
| `ArnServerRemote` | 57 | 48 | 84.2 % | 10 / 12 | 83.3 % |
| `(file) ArnPersist` | 9 | 9 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnItemPersist` | 30 | 30 | 100.0 % | 12 / 12 | 100.0 % |
| `ArnServerSession` | 69 | 69 | 100.0 % | 12 / 12 | 100.0 % |

### Script
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnDepJs` | 15 | 0 | 0.0 % | 0 / 5 | 0.0 % |
| `ArnDepOfferJs` | 6 | 0 | 0.0 % | 0 / 2 | 0.0 % |
| `ArnMonitorJs` | 6 | 0 | 0.0 % | 0 / 2 | 0.0 % |
| `ArnInterface` | 36 | 9 | 25.0 % | 7 / 26 | 26.9 % |
| `ArnScriptJobFactory` | 16 | 4 | 25.0 % | 2 / 4 | 50.0 % |
| `ArnItemJs` | 94 | 32 | 34.0 % | 7 / 22 | 31.8 % |
| `ArnScriptJobControl` | 89 | 64 | 71.9 % | 10 / 14 | 71.4 % |
| `ArnScriptJobSingle` | 47 | 34 | 72.3 % | 4 / 6 | 66.7 % |
| `ArnScriptJob` | 8 | 6 | 75.0 % | 3 / 5 | 60.0 % |
| `ArnScriptJobB` | 162 | 124 | 76.5 % | 20 / 30 | 66.7 % |
| `ArnScriptJobs` | 106 | 95 | 89.6 % | 11 / 12 | 91.7 % |
| `ArnScript` | 83 | 76 | 91.6 % | 12 / 13 | 92.3 % |
| `ArnScriptWatchdog` | 37 | 36 | 97.3 % | 8 / 8 | 100.0 % |
| `ArnScriptWatchdogThread` | 55 | 54 | 98.2 % | 11 / 11 | 100.0 % |
| `ArnJsGlobal` | 6 | 6 | 100.0 % | 2 / 2 | 100.0 % |
| `ArnScriptJobThread` | 14 | 14 | 100.0 % | 3 / 3 | 100.0 % |
| `ArnScriptJobs::JobSlot` | 9 | 9 | 100.0 % | 1 / 1 | 100.0 % |
| `ArnScriptWatchdogRun` | 12 | 12 | 100.0 % | 4 / 4 | 100.0 % |

### QML
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `Arn::QmlMQtObject` | 37 | 0 | 0.0 % | 0 / 11 | 0.0 % |
| `ArnNetworkAccessManager` | 26 | 0 | 0.0 % | 0 / 2 | 0.0 % |
| `ArnNetworkReply` | 80 | 0 | 0.0 % | 0 / 15 | 0.0 % |
| `ArnSapiQml` | 41 | 0 | 0.0 % | 0 / 8 | 0.0 % |
| `Arn::XStringMapQml` | 48 | 15 | 31.2 % | 6 / 21 | 28.6 % |
| `ArnItemQml` | 110 | 38 | 34.5 % | 8 / 26 | 30.8 % |
| `ArnMonitorQml` | 32 | 21 | 65.6 % | 6 / 10 | 60.0 % |
| `Arn::QmlMFileIO` | 68 | 54 | 79.4 % | 6 / 7 | 85.7 % |
| `Arn::QmlMSys` | 26 | 24 | 92.3 % | 2 / 3 | 66.7 % |
| `ArnQml` | 40 | 40 | 100.0 % | 7 / 7 | 100.0 % |

### Discover
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnDiscoverResolver` | 23 | 0 | 0.0 % | 0 / 9 | 0.0 % |
| `ArnDiscoverConnector` | 249 | 107 | 43.0 % | 14 / 31 | 45.2 % |
| `ArnDiscoverBrowserB` | 299 | 130 | 43.5 % | 18 / 35 | 51.4 % |
| `ArnDiscoverInfo` | 79 | 41 | 51.9 % | 13 / 25 | 52.0 % |
| `ArnDiscoverBrowser` | 9 | 7 | 77.8 % | 3 / 4 | 75.0 % |
| `ArnDiscoverRemote` | 142 | 120 | 84.5 % | 14 / 20 | 70.0 % |
| `ArnDiscoverAdvertise` | 123 | 104 | 84.6 % | 21 / 26 | 80.8 % |

### ZeroConf
| Class | Lines | Run | Line cov | Functions run | Func cov |
|---|---:|---:|---:|---:|---:|
| `ArnZeroConfLookup` | 81 | 45 | 55.6 % | 8 / 15 | 53.3 % |
| `ArnZeroConfResolve` | 75 | 56 | 74.7 % | 12 / 15 | 80.0 % |
| `ArnZeroConfB` | 157 | 126 | 80.3 % | 25 / 30 | 83.3 % |
| `ArnZeroConfIntern` | 45 | 37 | 82.2 % | 3 / 4 | 75.0 % |
| `ArnZeroConfBrowser` | 76 | 63 | 82.9 % | 10 / 13 | 76.9 % |
| `ArnZeroConfRegister` | 91 | 80 | 87.9 % | 18 / 19 | 94.7 % |

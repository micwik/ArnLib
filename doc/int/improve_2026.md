# ArnLib – Improvement & Bug Review

Reviewed commit: `a2ce925` (branch `fix2026`, includes `a2e7760` "Adopted to Qt6.9") · Review date: 2026-11-07 · Updated: 2026-11-28 (see [Review 2](#review-2--2026-11-27-commit-b9d34b4), [Review 3](#review-3--2026-11-28-commit-eb63e50), [Review 4](#review-4--2026-11-28-commit-98a069d), [Review 5](#review-5--2026-11-28-commit-d379a92))
Scope: everything under `src/` (core, sync/network, client/server, persist, RPC, zeroconf/discover, script/QML), plus build files and tests.

**Constraint:** Qt 4, 5 and 6 must all stay supported. Every suggested fix below is meant to work with all three. Use `#if QT_VERSION` guards or `ArnCompat` where the APIs differ, and avoid C++11-only syntax in code that Qt4 builds compile.

---

## Checklist

Tick the items you want done. IDs refer to the [details](#details) sections.

### Critical
- [x] **C1** ArnLink destructor deletes the static `nullArnLinkList`, so every leaf delete crashes (regression from a2ce925) – [src/ArnLink.cpp:98](../../src/ArnLink.cpp#L98) – fixed
- [x] **C2** XStringMap frame parsing trusts the network length: out-of-bounds read and infinite loop (DoS before login) – [src/ArnXStringMap.cpp:777](../../src/ArnXStringMap.cpp#L777) – fixed
- [x] **C3** ArnRpc off-by-one on argument count: stack out-of-bounds read (remote crash) – [src/ArnRpc.cpp:724](../../src/ArnRpc.cpp#L724) – fixed
- [x] **C4** Persist SAPI path traversal (`..`) lets a remote client delete, create or overwrite files outside the persist dir – [src/ArnPersist.cpp:1053](../../src/ArnPersist.cpp#L1053) – fixed

### High
- [x] **H1** The same SSL private key ships in every lib, with VerifyNone and AnyProtocol: no real TLS security – [src/ArnSync.cpp:107](../../src/ArnSync.cpp#L107) – fixed (negotiated security version, MITM protection with own server certificate)
- [x] **H2** `ArnLinkHandle` uses a null `this` reference (undefined behaviour) – [src/ArnLinkHandle.cpp:89](../../src/ArnLinkHandle.cpp#L89) – fixed
- [x] **H3** `ArnBasicItem`/`ArnCoreItem` implicit copy ctor shallow-copies `d_ptr`, giving a double delete – [src/ArnInc/ArnCoreItem.hpp:101](../../src/ArnInc/ArnCoreItem.hpp#L101) – fixed
- [x] **H4** Login weaknesses: server trusts the client's "stat", no lockout, unsalted SHA-1 – [src/ArnSync.cpp:889](../../src/ArnSync.cpp#L889) (fixed; pass-the-hash accepted)
- [x] **H5** Unbounded receive buffer: memory DoS before login – [src/ArnSync.cpp:600](../../src/ArnSync.cpp#L600) – fixed
- [x] **H6** `get` command creates objects even when the client has no Create privilege – [src/ArnSync.cpp:1188](../../src/ArnSync.cpp#L1188) – fixed
- [x] **H7** Signed-`char` export-code check drops UTF-8 text that starts with a non-ASCII byte – [src/ArnBasicItem.cpp:522](../../src/ArnBasicItem.cpp#L522) – fixed

### Medium
- [x] **M1** `clearArnList()` skips an entry after each removal, leaving stale hosts – [src/ArnClient.cpp:176](../../src/ArnClient.cpp#L176)
- [x] **M2** Mount-point pointer into a `QList` dangles on Qt6 – [src/ArnClient.cpp:431](../../src/ArnClient.cpp#L431)
- [x] **M3** Thread proxy wait has no predicate (spurious wakeup) and no timeout – [src/ArnM.cpp:94](../../src/ArnM.cpp#L94)
- [x] **M4** `sendNext()` recursion can overflow the stack – [src/ArnSync.cpp:1935](../../src/ArnSync.cpp#L1935)
- [x] **M5** Queue-number signed int overflow (UB) – [src/ArnSync.cpp:1876](../../src/ArnSync.cpp#L1876)
- [x] **M6** Persist ignores I/O results: silent data loss or overwrite with empty data – [src/ArnPersist.cpp:440](../../src/ArnPersist.cpp#L440)
- [x] **M7** SSL setup ignores missing files and runs on the client too – [src/ArnSync.cpp:112](../../src/ArnSync.cpp#L112)
- [x] **M8** Remote regex (`nqrx`): ReDoS, Qt5/Qt6 syntax mismatch, O(n) queue reparse, unbounded pipe queue – [src/ArnSync.cpp:1060](../../src/ArnSync.cpp#L1060)
- [x] **M9** Untrusted deserialization of any registered type from the network – [src/ArnBasicItem.cpp:558](../../src/ArnBasicItem.cpp#L558)
- [x] **M10** `setThreaded()` loop bug and unlocked reads in ArnLink – [src/ArnLink.cpp:978](../../src/ArnLink.cpp#L978)
- [x] **M11** `noLoginNets` "localhost" doesn't match IPv4 127.0.0.1 – [src/ArnServer.cpp:352](../../src/ArnServer.cpp#L352)
- [x] **M12** IncludeSender mode passes `invokeMethod` a dangling pointer to a temporary `this` – [src/ArnRpc.cpp:715](../../src/ArnRpc.cpp#L715)
- [x] **M13** `ArnServer::getSession()` is null outside a direct `newSession()` signal; `ArnServerRemote` dereferences it unchecked – [src/ArnServerRemote.cpp:362](../../src/ArnServerRemote.cpp#L362)

### Low
- [x] **L1** Traffic counters add 32-bit sizes – [src/ArnSync.cpp:323](../../src/ArnSync.cpp#L323) – 32 bits ok, same cast
- [x] **L2** ArnRpc heartbeat timers have no parent – [src/ArnRpc.cpp:168](../../src/ArnRpc.cpp#L168)
- [x] **L3** `message` command accepted without privilege – [src/ArnSync.cpp:1794](../../src/ArnSync.cpp#L1794) – no change, receiver checks
- [x] **L4** Server handles one pending connection per signal and has no session limit – [src/ArnServer.cpp:296](../../src/ArnServer.cpp#L296) – no change, not needed
- [x] **L5** `ArnM` static singleton lifetime and main-thread detection – [src/ArnM.cpp:1049](../../src/ArnM.cpp#L1049)
- [x] **L6** `ArnM::setValue(QString)` sets Master, other overloads don't – [src/ArnM.cpp:479](../../src/ArnM.cpp#L479)
- [x] **L7** ZeroConf TXT entries over 255 bytes get corrupted – [src/ArnZeroConf.cpp:230](../../src/ArnZeroConf.cpp#L230)
- [x] **L8** Predictable salts on Qt < 5.10 (`qrand`) – [src/Arn.cpp:259](../../src/Arn.cpp#L259)
- [x] **L9** `ArnClient` reconnects while being closed or destroyed – [src/ArnClient.cpp:999](../../src/ArnClient.cpp#L999)

### Portability (Qt4/5/6) & maintenance
- [x] **P1** `auto` range-for breaks Qt4/C++98 builds – [src/ArnSync.cpp:2013](../../src/ArnSync.cpp#L2013)
- [x] **P2** Qt6-deprecated APIs hidden by `-Wno-deprecated-declarations` – [ArnLib.pro:24](../../ArnLib.pro#L24)
- [x] **P3** `core5compat` forced on Qt6, probably unneeded – [src/ArnLib.pri:10](../../src/ArnLib.pri#L10)
- [x] **P4** Install paths hard-coded, GCC-only flags, duplicated qmake logic – [ArnLib.pro:80](../../ArnLib.pro#L80)
- [x] **P5** Missing tests for network, login, persist, RPC and malformed input – [tests/ArnUtest1/ArnUtest1.cpp](../../tests/ArnUtest1/ArnUtest1.cpp)
- [x] **P6** Stale in-source Qt5 build outputs break Qt6 shadow builds of the tests – [tests/ArnUtest1/](../../tests/ArnUtest1/)

---

## Details

### C1 – ArnLink destructor deletes a static object
**Where:** [src/ArnLink.cpp:61](../../src/ArnLink.cpp#L61), [:73](../../src/ArnLink.cpp#L73), [:98-99](../../src/ArnLink.cpp#L98)
**Problem:** Leaves (non-folders) get `_children = &nullArnLinkList`, a function-static list shared by all leaves. Commit a2ce925 added `if (_children) delete _children;` to the destructor, so it now runs `delete` on that static object for every leaf. The same happens for the twin through `delete _twin`.
**Impact:** Heap corruption or a crash the first time any leaf is destroyed (`destroyLink`, network delete, persist remove, twin cleanup).
**Fix:**
```cpp
if (_isFolder)
    delete _children;  // Children is already empty
```
**Status – fixed:** `if (_isFolder && _children)` at [src/ArnLink.cpp:98](../../src/ArnLink.cpp#L98). With the old line, ArnUtest1 aborts with `free(): invalid pointer`; with the fix, all tests pass (Qt 6.6.3).

### C2 – XStringMap frame parsing (network input)
**Where:** [src/ArnXStringMap.cpp:777-792](../../src/ArnXStringMap.cpp#L777), [:810](../../src/ArnXStringMap.cpp#L810), [:758](../../src/ArnXStringMap.cpp#L758). Called on every received line in [src/ArnSync.cpp:620](../../src/ArnSync.cpp#L620), before any access check.
**Problem:** `frameLen` is parsed with `toInt()` and only checked with `frameLenOk`. A negative value, or a huge one that makes `posFrSt + frameLen + 1` overflow, gives `posFrEn` < `posFrSt`:
- `inXString.at(posFrEn)` reads out of bounds (negative index).
- `val.append(ptr, posSep - startPos - 1)` gets a negative length.
- `startPos = posSep + 1` moves **backwards**, so the parse loops forever and `add()` grows the map until memory runs out.

Line 758 also skips spaces without checking `startPos < size`.
**Impact:** Any TCP peer can crash or hang the server or client without logging in.
**Fix:** require `frameLen >= 0 && frameLen <= size - posFrSt - 2` before computing `posFrEn`, and add `startPos < size` to the space-skip loop. Add a unit test with malformed frames.
**Status – fixed:** the space skip is bounded and breaks at the end of input ([:758](../../src/ArnXStringMap.cpp#L758)). The frame length is validated before use, and a bad length returns `false` ([:783](../../src/ArnXStringMap.cpp#L783)). Checked with an ad-hoc test (negative, huge and `INT_MAX` lengths, cut-off frames, trailing spaces, empty frames, round trip). That test is not in the repo yet (see P5).

### C3 – ArnRpc argument-count off-by-one
**Where:** [src/ArnRpc.cpp:724](../../src/ArnRpc.cpp#L724), [:736](../../src/ArnRpc.cpp#L736), [:749-750](../../src/ArnRpc.cpp#L749), [:931-994](../../src/ArnRpc.cpp#L931)
**Problem:** The loop checks `argc > 10` before loading the next argument, so 11 arguments are accepted. `char argOrder[10]` is then read at index 10 in the `importArgData` loop. In the named-argument path (`argLogic`), a receiver method with more than 10 parameters writes past `argOrder[]`, and `defArgIndex` can go past `argInfo[20]`.
**Impact:** A remote RPC caller (anyone with write access to the pipe) can cause a stack out-of-bounds read or write and a crash.
**Fix:** use `if (argc >= 10)` and reject methods or calls where `parCount > 10` (Qt's `invokeMethod` supports at most 10 arguments anyway).
**Status – fixed:** `if (argc >= 10)` at [:724](../../src/ArnRpc.cpp#L724), and `argLogic` rejects methods with `parCount > 10` ([:932](../../src/ArnRpc.cpp#L932)).

### C4 – Persist SAPI path traversal
**Where:** `sapiRm` [src/ArnPersist.cpp:1053](../../src/ArnPersist.cpp#L1053), `sapiTouch` [:1090](../../src/ArnPersist.cpp#L1090), `loadFile` [:921](../../src/ArnPersist.cpp#L921), `doArnUpdate` [:409-442](../../src/ArnPersist.cpp#L409), `Arn::convertPath` [src/Arn.cpp:148](../../src/Arn.cpp#L148)
**Problem:** Paths received over the persist RPC pipe are turned into file paths with `_persistDir->absoluteFilePath(relPath)`, and `convertPath` keeps `..`. So `rm("/../../x")` deletes outside the persist dir, and `touch("/../../.bashrc")` opens the file and loads it into the Arn tree. That is a read. Later value changes are written back to the file by `doArnUpdate`, which is a write.
**Impact:** Remote file read, write and delete with the server process's rights, when the persist SAPI is reachable (always, if login isn't required).
**Fix:** reject any path segment that is `..` or empty. After `QDir::cleanPath()`, check that the result starts with `_persistDir->absolutePath() + '/'`. Apply the check in one helper used by all `sapi*` file functions and by `loadFile`.
**Status – fixed:** the file-static helper `isSafePersistRelPath()` ([:55](../../src/ArnPersist.cpp#L55)) rejects empty paths, absolute paths and any `..` part. On Windows it also treats `\` as a separator and rejects drive paths like `C:foo`. `sapiRm`, `sapiTouch` and `loadFile` use it, logging the error and answering `false`. There is no header/ABI change. A segment check was used instead of the `cleanPath` prefix check. Remaining risk: symlinks placed *inside* the persist dir are still followed.

### H1 – Shared built-in SSL key, no verification
**Where:** [resource/ArnLib.qrc](../../resource/ArnLib.qrc), `resource/ssl/ArnLib.key.pem`, [src/ArnSync.cpp:107-130](../../src/ArnSync.cpp#L107) (`VerifyNone` :125, `AnyProtocol` :128)
**Problem:** The private key is in the public repo and compiled into every library. The certificates are valid to year 9999. Peers aren't verified, and SSLv3 and TLS 1.0 are allowed where the SSL backend still supports them.
**Impact:** "Encrypted" connections can be read or intercepted by anyone with ArnLib (man-in-the-middle with the same key).
**Fix (backwards compatible):**
- Add API `ArnServer/ArnClient::setSslConfiguration(...)` or `setCertificate/setPrivateKey/setCaCertificates`. Use the built-in key only as a legacy fallback, and warn when it is used.
- `#if QT_VERSION >= QT_VERSION_CHECK(5,5,0)` → `QSsl::TlsV1_2OrLater`, else `QSsl::TlsV1_0` or `SecureProtocols` (Qt4).
- Optional `VerifyPeer` against the configured CA.

**Status – fixed (another way):** peers are still not identified (`VerifyNone`) and the built-in key stays. The goal is encryption, not identification. The public key only lets a *passive* eavesdropper decrypt when a cipher without forward secrecy (RSA key exchange) or an old protocol is used, so that is what got fixed:
- New *security version*, covering both encryption and login: 1 = legacy (`AnyProtocol`, all ciphers, SHA-1 login), 2 = TLS 1.2+ with forward-secret ciphers only (ECDHE/DHE or TLS 1.3) and the bound HMAC-SHA256 login with a PBKDF2-stretched key (below). The version is negotiated also on unencrypted connections and decides the login method.
- `Arn::securityVerMax` ([src/ArnInc/Arn.hpp](../../src/ArnInc/Arn.hpp)) is the highest version the build supports: 2 for Qt ≥ 5.5, 1 otherwise.
- `ArnClient/ArnServer::setSecurityVerMin()`/`securityVerMin()` set the lowest version accepted. The default is 1, and the value is silently clamped to `1..securityVerMax`.
- In `EncryptAsk`, both sides send `securityVerMin`/`securityVerMax`. A legacy 5.x peer sends neither, which counts as 1/1. The used version is `min(localMax, remoteMax)`. If that is below either side's minimum, encryption and login are refused:
  - encrypted: the client gets `loginRequired(5)`, and the server replies `encrypt=0` and keeps blocking commands;
  - login, also unencrypted: the client gets `loginRequired(5)` at seq 1. The server refuses at seq 2 with `stat=0`, a chat message, `ArnError::SecurityVerRefused` and `loginResult(Refused)`. The connection stays up without rights, so free paths are still readable.
  - Sessions from `noLoginNets` (no login) use minimum 1 and work as before.
  - `Arn::EncryptPolicy` and its wire value are unchanged.
- With version 2, the socket is restricted before the handshake (`applySecurityVer()`), and the session is checked after `encrypted()` (`checkEncryptedSession()`). On failure: error log + abort.
- `ArnDiscoverAdvertise` also advertises `securityVerMin`/`securityVerMax`. The `encryptPolicy` text is unchanged.
- The CA certificate was removed from the SSL configuration, because it did nothing with `VerifyNone`.
- Result: two new peers get version 2 automatically, while new ↔ old peers still connect with version 1 unless a minimum of 2 is set.
- Tested with Qt 6 and OpenSSL 3.1 using new/old library pairs: TLS 1.3 by default between new peers, `loginRequired(5)` against an old peer when min = 2, legacy with min = 1, no encryption with PreferNo. A peer that only offers RSA key exchange (TLS 1.2) gets a handshake failure against version 2.

**Man in the middle – fixed in security version 2 (server with own certificate):**
- **Own certificate:** `ArnServer::setSslCertificate()` / `loadSslCertificate()` gives the server a unique certificate and key instead of the built-in one. Clients need no setting and store nothing.
- **Symmetric bound login (HMAC-SHA256)** in [src/ArnSync.cpp](../../src/ArnSync.cpp) (`addProofSet()`, `verifyPeer()`) and [src/ArnSyncLogin.cpp](../../src/ArnSyncLogin.cpp) (`pwHashXchg2()`):
  - Each side sends `pass` (password only), `passCh` (password + certificate fingerprint) and `fp`, the server certificate fingerprint as it sees it. `fp` is empty when not encrypted.
  - Both sides check the peer's set the same way:
    - wrong `pass` → bad password;
    - right `pass`, but `passCh`/`fp` don't match its own connection, or the negotiated version was changed → **Attack**.
  - A relaying MITM can't make both legs look alike: it doesn't have the server key, and stripping encryption on one leg gives an empty fingerprint there.
- **Login sequence:**
  - The server sends its own proof set only to a client that has proved the password, so nothing new can be guessed offline.
  - seq 3 can carry `stat=2` (attack). The client's own verification decides, and gives `loginRequired(6)` on an attack.
  - In all security versions, the server completes a login only if its own check was Ok **and** the client confirms in seq 4. This fixes H4 problem 1.
- **Detection in the server application:**
  - New signal `ArnServer::loginResult(user, addr, result)` with `ArnServer::LoginResult` = Ok / BadPassword / Attack / Refused, for every login (version 1 and 2).
  - `ArnM::errorLog()` with the new `ArnError::MitmDetected`, on both sides.
- **Mandatory parts:** a server with its own certificate demands version 2 for every login, also unencrypted (`ArnServer::securityVerMinUsed()`). The encryption policy, `noLoginNets` and free paths work as before.
- **Client status:** `ArnClient::securityVer()` and `ArnClient::isServerVerified()`.
- **Protection applies when:** the server has its own certificate, the connection uses login, and at least one side uses `MustHave`.
- **Limits:**
  - A MITM can block the server's proof set. The client then sees a generic failure (code 1), but the server still detects and reports the attack.
  - Weak passwords can still be guessed offline from a captured client proof, but slowly (PBKDF2, see H4).
  - Free paths are readable before login.
  - `noLoginNets` connections have no protection.
- **Tested** (Qt 6.6, OpenSSL 3.1, loopback with a MITM proxy):
  - Verified login with own certificate; plain login by policy; `noLoginNets`; legacy version 1 login; wrong password.
  - MITM with the built-in key, with another certificate, with a dropped server proof, with a changed `fp`, with stripped encryption, and with a version downgrade: all detected as Attack on the server (and as code 6 on the client, except when the proof was dropped).
  - A forged seq 4 confirmation is rejected.
  - These are now unit tests in ArnUtest2 `UtMitm` (in-process MITM proxy), together with the version rules, login delay, PBKDF2 and key rounds tests of H4.

### H2 – `ArnLinkHandle` null `this`
**Where:** [src/ArnLinkHandle.cpp:40-160](../../src/ArnLinkHandle.cpp#L40) (`null()` returns `*nullPtr()`)
**Problem:** Member functions are called on a reference to address 0, and the code relies on `isNullPtr(this)`. This is undefined behaviour. It currently works only because `isNullPtr` lives in another file. With LTO or `-fdelete-null-pointer-checks`, the compiler can remove the checks.
**Fix:** `static const ArnLinkHandle nullHandle; return nullHandle;`, and drop the `this` checks. This works the same in Qt4/5/6 and keeps the API unchanged.

**Done:**
- `null()` returns a function-local static object (built at first use, also safe during static init). `nullPtr()`, all `isNullPtr(this)` checks and the `-Wnull-dereference` pragma are removed.
- `ArnEvValueChange` held a null pointer for a null handle, and its inline `handleData()` returned `*nullptr`. It now points to `ArnLinkHandle::null()` (not deleted). Old application binaries with the old inline `handleData()` also get a valid object.
- `isNull()` keeps its meaning, "carries no information" (all users want that, empty local handles behave as `null()`), now documented.
- `Arn::isNullPtr()` is deprecated (`Q_DECL_DEPRECATED`), no longer used in ArnLib.

### H3 – Implicit copy constructor on items
**Where:** [src/ArnInc/ArnCoreItem.hpp:101](../../src/ArnInc/ArnCoreItem.hpp#L101), [src/ArnCoreItem.cpp:63-66](../../src/ArnCoreItem.cpp#L63), [src/ArnInc/ArnBasicItem.hpp](../../src/ArnInc/ArnBasicItem.hpp) (has `operator=` but no copy ctor)
**Problem:** `ArnBasicItem b(a);` or passing an item by value compiles and shallow-copies `d_ptr`, and `_link` is not referenced. The result is a double delete and a broken link ref count.
**Fix:** declare `ArnCoreItem(const ArnCoreItem&);` as private and don't define it (C++98/Qt4-safe), or use `Q_DISABLE_COPY` with care, because `operator=` is intentionally value assignment.

**Done:**
- `Q_DISABLE_COPY( ArnCoreItem)`, so subclasses must copy explicitly. The internal `ArnItemNet` is also not copyable (holds session state). QObject based items were never copyable.
- `ArnBasicItem` and `ArnAdaptItem` got a real copy constructor: a new handle with own private data, own link reference and new `itemId()`, opened on the same object (`ArnM::link()` on the path, never created; closed or retired original gives a closed copy). Later close/delete of the original doesn't affect the copy.
- Copied settings: modes, sync mode, ignoreSameValue, useUncrossed, reference and a custom event handler (not owned; both items deliver to it, separated by `target()`). The standard event handler is the one of the current thread. Pending events are not copied. `ArnAdaptItem` also copies its callbacks, with the original locked.
- `operator=` is still value assignment.

### H4 – Login protocol weaknesses
**Where:** [src/ArnSync.cpp:889-903](../../src/ArnSync.cpp#L889), [:797-803](../../src/ArnSync.cpp#L797), [src/ArnSyncLogin.cpp:63-83](../../src/ArnSyncLogin.cpp#L63)
**Problems:**
1. Seq 4 on the server: `stat` comes from the client. After a failed password check the server still goes to `State::Normal` and emits `loginCompleted()`. Privileges stay `None`, but application code listening to `loginCompleted` is fooled. Fix: remember the server-side result from seq 2, and only complete when it was OK. – fixed (`ArnSync.cpp` seq 4, all versions)
2. No lockout or back-off growth. Retries wait only 2 s, and a new connection resets that. – fixed (per client address delay, see below)
3. Passwords are stored as unsalted SHA-1, and that hash works like the password itself (pass-the-hash). Salts are 32 bits, and offline brute force is easy on unencrypted links.

**Fix:** (1) is a small safe change. For (2), add a failed-attempt counter per session and per IP with growing delay. For (3), a protocol upgrade (e.g. a PBKDF2 or HMAC-based challenge, 64-bit salts) selected by `ARNSYNCVER` ≥ 6, keeping the legacy path.

**Done for (2):** login delay per client address, in `ArnSyncLogin` (shared by all sessions of a server) and used at server seq 0. Only the server changes, so legacy clients just wait longer for seq 1, and their `ver` keep-alive is answered meanwhile.
- The key is the IPv4 address (also IPv4-mapped), or the IPv6 /64 network.
- No earlier failure: login starts at once (no slowdown at a reconnect burst).
- After a failure (BadPassword or Attack): one login start per 2 s from the address, shared by all its sessions, so new or parallel connections don't avoid it. The in-session retry keeps its 2 s minimum.
- After 10 failures the step doubles for each further failure (4, 8, 16, 32 s), capped at 60 s.
- Forgotten after 15 min without a failure, or at a successful login. Refused is not counted. `noLoginNets` connections are never delayed.
- The table holds at most 4096 addresses; when full, forgotten and then the oldest entries are removed.
- Effect from one address: at most about 1 guess per minute (1 440 per day). A 10⁶ dictionary takes about 2 years instead of hours. Many addresses multiply the rate.

**Also done:** login proofs are compared in constant time (`ArnSyncLogin::isEqualProof()`).

**Done for (3):** key stretching in security version 2, in [src/ArnSyncLogin.cpp](../../src/ArnSyncLogin.cpp) (`pwKeyV2()`, `pbkdf2Sha256()`):
- The HMAC key of the version 2 proofs is `PBKDF2-HMAC-SHA256(pwHash, "ArnLib.v2:" + user, 10000 rounds, 32 bytes)` instead of `pwHash`.
- No wire change: same seq 0–4 and keys; attack detection unchanged; version 1 untouched. `pwHash` is still the input, so `loginToArnHashed()`, ArnBrowser hashes and existing `{sha1}` server entries keep working.
- The client computes the key once per credentials (kept at retry and reconnect). The server computes it at the first version 2 login of a known user and caches it; unknown users never trigger it.
- Rounds parameter: set at the server by `ArnServer::setLoginKeyRounds()` (default `Arn::loginKeyRoundsDefault` = 10000) and sent as `rounds` in seq 1 (only in version 2). The client accepts them from `ArnClient::setLoginKeyRoundsMin()` (default 10000) up to `Arn::loginKeyRoundsMax` (1 000 000), otherwise `loginRequired(5)` and `ArnError::SecurityVerRefused` in the log. ArnBrowser has the setting "Key stretch min rounds". The server cache follows a change of the rounds.
- seq 1 can't be protected from a MITM, because the client verifies the server only in seq 3. A MITM can lower the rounds at most to the client minimum (by default the same as the earlier fixed 10000), and a change makes the login fail as BadPassword (not Attack).
- Cost: about 27 ms per key with 10000 rounds on a desktop PC (Qt 6.6). Each offline guess from a captured proof costs about 10⁴× more. Rough GPU estimate: about 10⁵ guesses/s instead of 10⁹; 8 random characters a–z0–9 take about a year instead of about an hour, 10 are out of reach. A 10⁶ word dictionary still falls in seconds, so weak passwords stay weak.
- Version 2 was not released before this change; earlier `fix2026` builds fail version 2 login against it (BadPassword).

**Accepted limits:**
- Pass-the-hash: the stored `{sha1}` hash still works as the password, on the server and in client settings. SCRAM would fix the server side, but is too much effort for its benefit.
- Salts stay 32 bits: both are public, so a larger size doesn't slow offline guessing, and the server salt already makes replay impractical.

### H5 – Unbounded receive buffer
**Where:** [src/ArnSync.cpp:600-617](../../src/ArnSync.cpp#L600)
**Problem:** Data is appended to `_dataRemain` until a `\n` arrives, with no limit.
**Fix:** if `_dataRemain.size()` is over a limit (e.g. 16–64 MB, configurable), log an error and `abort()` the socket.

**Done:**
- Two-stage limit in `ArnSync::socketInput()`: 1 MB (`Arn::receiveLineMaxPreLogin`) until the session is in Normal state, then 64 MB by default (`ArnServer::setReceiveLineMax()`, `ArnClient::setReceiveLineMax()`, bounded 1 MB–1 GB). No-login sessions are Normal from connect and get the large limit at once.
- Both complete and partial lines are checked. Exceeding the limit logs `ArnError::RecTooLong` (new code, appended last) and aborts the socket.
- The `\n` search continues from the already scanned position, so a large value arriving in small chunks is no longer scanned again from the start for each read (was quadratic).
- The client clears a leftover partial line at reconnect; it was prefixed to the first line of the new connection.
- No wire change, legacy peers sending lines below the limits are not affected.

### H6 – `get` creates objects
**Where:** [src/ArnSync.cpp:1188-1210](../../src/ArnSync.cpp#L1188), [src/ArnBasicItem.cpp:147-150](../../src/ArnBasicItem.cpp#L147), also [src/ArnSync.cpp:1175](../../src/ArnSync.cpp#L1175)
**Problem:** `ArnItem::open()` always uses `CreateAllowed`, so clients with only Read rights, or unauthenticated free-path readers (`/Local/Sys/Legal/...`), can create unlimited new objects. At :1175 `return createFlag ? ...` tests the flags object, but it should test `isCreateAllow`.
**Fix:** `item.openWithFlags(path, createFlag)` in `doCommandGet`, and `isCreateAllow ?` at :1175.

**Done:**
- `doCommandGet()` never creates a missing path, also not for clients with Create (e.g. `Allow::All`, as arn-cl).
- A missing path gives `Rget` with empty data and `stat=NotFound` (the `Rget` reply is set before the open, so no `err` record), i.e. the same reply as legacy, only the object is no longer created.
- `doCommandSet()` tests `isCreateAllow` instead of the flags object.
- `get`, `set` and `sync` open with `SilentError`, so a remote client (also not logged in, on free paths) can't fill the server log with *NotFound* errors. The client still gets the error code.

### H7 – Signed `char` export-code detection
**Where:** [src/ArnBasicItem.cpp:522](../../src/ArnBasicItem.cpp#L522) (import), [:673](../../src/ArnBasicItem.cpp#L673) (export)
**Problem:** `data.at(0) < 32` is true for UTF-8 lead bytes (0x80–0xFF) where `char` is signed (x86, Windows). On import, such text hits `default: return;` and is **silently dropped**. On ARM (unsigned `char`) the exporter doesn't prefix it, so mixed peers lose data. Persist file loads hit the same path.
**Fix:** `uchar(data.at(0)) < 32` in both places. This is wire-compatible: old exporters on x86 already prefix those strings.

**Done:**
- Import uses `uchar( data.at(0)) < 32`, so unstuffed UTF-8 (from ARM peers, raw `set` records, tools) is taken as text instead of being dropped.
- Export and persist (`ArnPersist::dbSetupReadValue()`) use `qint8( value.at(0)) < 32`, i.e. also stuff a UTF-8 lead byte with `ExportCode::String`, on all platforms. Not `uchar` as first proposed: then a new x86 exporter would stop stuffing, and old x86 importers would drop the value. Now x86 export is byte-identical to before, and ARM exporters stuff too, so they also work with old x86 importers.

### M1 – `clearArnList()` skips entries
**Where:** [src/ArnClient.cpp:176-182](../../src/ArnClient.cpp#L176); used by [src/ArnDiscoverConnect.cpp:338](../../src/ArnDiscoverConnect.cpp#L338)
**Problem:** After `removeAt(index)`, the next search starts at `index + 1`, so a consecutive entry with the same priority is kept. Discover's direct-host list grows stale entries every time it changes.
**Fix:** search from `index` (not `index + 1`) after a removal, or iterate backwards.
**Done:** the search now starts at 0 and continues from the same `index` after a removal, so every host with the given priority is removed.

### M2 – Dangling mount-point pointer on Qt6
**Where:** [src/ArnClient.cpp:430-431](../../src/ArnClient.cpp#L430), used at [:811](../../src/ArnClient.cpp#L811), [:826](../../src/ArnClient.cpp#L826), removal [:464](../../src/ArnClient.cpp#L464)
**Problem:** `setReference(&d->_mountPoints.last())` stores the address of a `QList` element. In Qt4/5, large types live in separate heap nodes, so the address stays stable. In Qt6, `QList` is `QVector`, so append or remove moves the elements and the stored pointer dangles (use-after-free in `doCreateArnTree`/`doDestroyArnTree`).
**Fix:** store `MountPointSlot*` (heap-allocated) in the list, or let the ear store the local path and look the slot up by it.
**Done:** `_mountPoints` holds heap-allocated `MountPointSlot*`, so the reference given to the ear stays valid while other mount points are added or removed. `removeMountPoint` and `~ArnClient` delete the ear before its slot.

### M3 – Thread proxy wait
**Where:** [src/ArnM.cpp:94-97](../../src/ArnM.cpp#L94), callers `linkThread` [:606](../../src/ArnM.cpp#L606), `items` [:315](../../src/ArnM.cpp#L315), `ArnClient::newNetItem` [src/ArnClient.cpp:765](../../src/ArnClient.cpp#L765)
**Problem:** `QWaitCondition::wait` is called once, with no "done" flag. A spurious wakeup returns before the main thread has run the proxy, so the caller reads null or old `_retObj`. If the main thread doesn't run an event loop (not started yet, or blocked waiting on this thread), the call deadlocks forever.
**Fix:** add `bool _done` to `ArnThreadCom`, set it in the proxy before `wakeOne()`, and `while (!_done) wait(...)`. Optionally add a timeout with an error log.
**Done:** `ArnThreadCom::_done` is reset by the caller and set under the mutex by the proxy before `wakeOne()`; the caller loops `while (!_done)` with a 10 s wait. If the main thread doesn't answer within 10 s, `ArnError::ThreadMainWait` is logged once (with the call and path) and the caller keeps waiting, so return values are unchanged.

### M4 – Recursive `sendNext()`
**Where:** [src/ArnSync.cpp:1935-1980](../../src/ArnSync.cpp#L1935), [:1851](../../src/ArnSync.cpp#L1851)
**Problem:** Each closed or invalid queued item calls `sendNext()` again, so the recursion depth equals the number of dead items.
**Fix:** make the `send*Item` functions return `bool sent`, and loop inside `sendNext()` until one is sent or the queues are empty.
**Done:** the `send*Item` functions return `bool` and `sendNext()` loops past closed items. This also fixes a stall: `_isSending` was set even when the recursion found nothing to send, so no `bytesWritten` came and later syncs/values waited until some other write (or reconnect). `_isSending` is now set only after an actual write.

### M5 – Queue-number overflow
**Where:** [src/ArnSync.hpp:47](../../src/ArnSync.hpp#L47), [:177](../../src/ArnSync.hpp#L177), [:253-254](../../src/ArnSync.hpp#L253), [src/ArnSync.cpp:1736](../../src/ArnSync.cpp#L1736), [:1825](../../src/ArnSync.cpp#L1825), [:1876-1879](../../src/ArnSync.cpp#L1876), [src/ArnItemNet.hpp:115](../../src/ArnItemNet.hpp#L115)
**Problem:** `int` counters are incremented forever. Signed overflow, and `_queueNumDone + MAX_BIG_INT`, are undefined behaviour after about 2^31 messages on a long-lived connection.
**Fix:** use `quint32` for all queue numbers and compare with `qint32(a - b)` (wrap-safe), or `quint64`.
**Done:** queue numbers are `quint32` (`_queueNumCount`, `_queueNumDone`, `FluxRec::queueNum`, `ArnItemNet::_queueNum`, now initialized). `sendNext()` keeps its structure: an empty queue gets `_queueNumDone + relEmpty` (unsigned, wraps safely) and the distance is `qint32(num - _queueNumDone)`. `MAX_BIG_INT` is replaced by `std::numeric_limits<qint32>::max()`.

### M6 – Persist I/O errors ignored
**Where:** [src/ArnPersist.cpp:290](../../src/ArnPersist.cpp#L290), [:440](../../src/ArnPersist.cpp#L440), [:947](../../src/ArnPersist.cpp#L947), [:666](../../src/ArnPersist.cpp#L666)
**Problems:**
- `getPersistItem` ignores the `open()` result and stores an unopened item, keyed by `linkId()` 0.
- `doArnUpdate` doesn't check `file.open`, so a full disk or wrong permissions loses data silently. Use `QSaveFile` (Qt ≥ 5.1, keep `QFile` for Qt4) for atomic writes.
- `loadFile` doesn't check `file.open`, so the live value is overwritten with empty data.
- `Q_ASSERT(sepPos > 0)` on stored data does nothing in release builds.

**Fix:** check every result, log through `ArnM::errorLog`, and skip the update.
**Done:** `getPersistItem` logs and returns null when the item can't be opened (callers skip it). `loadFile` reads the file before touching the item, so an unreadable file keeps the live value. File saves skip write-protected files, use `QSaveFile` (Qt ≥ 5.1, direct-write fallback) or a checked `QFile` (Qt4), and log on failure. A malformed variant export is stored as binary instead of hitting `Q_ASSERT`.

### M7 – SSL setup robustness
**Where:** [src/ArnSync.cpp:107-130](../../src/ArnSync.cpp#L107), [src/ArnClient.cpp:141](../../src/ArnClient.cpp#L141)
**Problem:** A failed `file.open` is only logged, and the setup continues with an empty cert or key. Clients load the server key and certificate they never need.
**Fix:** set up SSL only when the encrypt policy isn't `Refuse`. Only load the local cert/key on the server side. Return early or disable encryption on failure.
**Done:** only the server installs a cert/key; the client socket gets none. The built-in pair is loaded once (also used for the fingerprint), and a missing or invalid pair is logged via `ArnM::errorLog` (`NotFound`). A server without a usable cert refuses encryption: `PreferNo`/`PreferYes` become `Refuse`, `MustHave` is kept and `EncryptReq` answers `encrypt=0`, so the peer gets a clean deny (code 5) or plain connection instead of a failing handshake. The policy can't gate the setup itself, because `ArnClient` calls `start()` before its policy is set.
**Tests:** ArnUtest2 `testClientNoLocalKey` checks the client side. ArnFTest1 `FtSslNoRes` runs the helper ArnFTestNoRes, built without `resource/ArnLib.qrc`, for the server side: with no certificate, PreferYes/PreferNo connect unencrypted, MustHave at either end is denied with code 5, the NotFound error is logged once, and an own certificate still gives encryption.

### M8 – Remote regex and pipe queue
**Where:** [src/ArnSync.cpp:1060-1062](../../src/ArnSync.cpp#L1060), [:1693-1720](../../src/ArnSync.cpp#L1693), [src/ArnCompat.cpp:56-63](../../src/ArnCompat.cpp#L56)
**Problems:**
- The `nqrx` pattern comes from the peer and is compiled for every message, which allows catastrophic backtracking (ReDoS).
- QRegExp (Qt4/5) and QRegularExpression (Qt6) syntax differ, so a Qt5↔Qt6 peer pair can match differently.
- Every add with a regex re-parses every queued pipe record (`_syncMap.fromXString`), which is O(n²).
- `_fluxPipeQueue` has no limit when the peer is slow.
- `ArnRegExp::indexIn` stores its match in a `mutable` member, so a shared instance is not thread-safe.

**Fix:** a length limit for the pattern, caching the compiled regex, a max queue length (drop oldest + log), and a parsed data cache in `FluxRec`. Document the supported regex subset.
**Done:**
- **Remote pattern:** refused (no overwrite, value still delivered, `ArnError::RemoteRegexRefused` logged once per connection) when it is longer than `Arn::remoteRegexMaxLen` (256), has a quantified group containing a quantifier or `|`, a backreference, more than 2 unbounded quantifiers, or is invalid. The last compiled pattern is cached per session.
- **Same pipe only:** found while testing, the scan matched records of any pipe and any type (event, delete) in the shared `_fluxPipeQueue`. `FluxRec::pipeNetId` now limits it to the same pipe.
- **Export code:** also found, since a7552fa (2013) the scan matched the exported value with its leading export code (`\x03` for QByteArray), so anchored patterns like ArnRpc `Invoke::NoQueue` (`"^" + funcName + "\\b"`) never matched. New `ArnBasicItem::arnExportDecode()` (also used by `arnImport()`) gives the value without export code.
- **O(n²):** each record's data is extracted at most once (`FluxRec::data`).
- **Queue limit:** `ArnServer/ArnClient::setPipeQueueMax()`, default `Arn::pipeQueueMaxDefault` (100000). When full, the oldest record is dropped and `ArnError::PipeQueueOverflow` is logged once until the queue has been empty.
- **Docs:** regex subset and limits in `doc/Description.md` (Pipe anti congest) and `ArnPipe::setValueOverwrite()`, `ArnRegExp` thread note.

### M9 – Untrusted deserialization
**Where:** [src/ArnBasicItem.cpp:523-600](../../src/ArnBasicItem.cpp#L523), [src/ArnRpc.cpp:821-839](../../src/ArnRpc.cpp#L821), [:1179-1201](../../src/ArnRpc.cpp#L1179)
**Problem:** Network data can name any registered metatype (`VariantBin`, legacy `QDataStream >> QVariant`, RPC `t<T>`/`tb<T>`), and the type is constructed and `load()`ed. Large types (`QImage`, containers) allow memory DoS and expose bugs in Qt's deserializers.
**Fix:** an optional allow-list (`ArnM::setAllowedImportTypes`) and maximum payload size. Keep the default permissive for compatibility, with a strict mode for servers.
**Done:** any registered type is accepted by design (no allow-list or size pre-check). To catch mistakes, incomplete or corrupt binary data (`VariantBin`, legacy `Variant`, RPC `tb<T>`) is now refused when the stream status is not Ok after loading. Before, `QMetaType::load` returned true for truncated data and the item or argument got a partly loaded value (e.g. a list wiped to empty).

### M10 – ArnLink threading details
**Where:** [src/ArnLink.cpp:978-981](../../src/ArnLink.cpp#L978), [:873-889](../../src/ArnLink.cpp#L873), [:464-596](../../src/ArnLink.cpp#L464)
**Problems:**
- `setThreaded()` sets `link = _parent;` instead of `link = link->_parent;`, so only `this` and the parent get a mutex, while the comment requires all links up to the root. This is mostly masked today because `linkMain` passes `Threaded` to every level.
- `isBiDirMode()` reads `_twin` without the lock.
- `getMode()` reads the Save flag after unlocking.
- `setBits`/`addValue` read `_twin` and `_twin->_isAtomicOpProvider` unlocked.

**Fix:** correct the loop, and take the lock (or use `twinLink()`) in those readers.
**Done:**
- **`setThreaded()`:** the loop now walks `link->_parent`, so all links up to the root get a mutex.
- **`isBiDirMode()`:** uses `twinLink()`, a locked read.
- **`getMode()`:** the order is correct. `isSaveMode()` locks the value link's own mutex, so calling it while holding the lock would self-deadlock (non-recursive `QMutex`).
- **No locking added in `setValue`/`setBits`/`addValue`:** `_twin` is set once in `ArnM::addTwin` with both links locked and is then stable until destruction (documented at the member), and `_isAtomicOpProvider` is set at setup.

### M11 – `noLoginNets` localhost over IPv4
**Where:** [src/ArnServer.cpp:343-372](../../src/ArnServer.cpp#L343)
**Problem:** "localhost" only matches `::1`. A connection from `127.0.0.1` maps to `::ffff:127.0.0.1`, and loopback interfaces are skipped in the loop, so an IPv4 localhost client is asked to log in. Invalid subnet strings (`parseSubnet` failure) are silently ignored.
**Fix:** also accept `QHostAddress::LocalHost` / `isLoopback()` (Qt ≥ 5.11, else compare to 127.0.0.0/8), and warn on unparsable entries in `setNoLoginNets`.
**Done:** "localhost" and "localnet" now also match IPv4 loopback (`::ffff:127.0.0.0/104`, i.e. 127.0.0.0/8, version independent instead of `isLoopback()`). Before, both asked an IPv4 localhost client to log in. `setNoLoginNets()` logs entries that are not valid as `ArnError::Warning`; they are still ignored, so login is demanded.

### M12 – Dangling sender argument in IncludeSender mode
**Where:** [src/ArnRpc.cpp:715](../../src/ArnRpc.cpp#L715), used by `invokeMethod` at [:758](../../src/ArnRpc.cpp#L758)
**Problem:** `QArgument<ArnRpc*>("ArnRpc*", this)` (before a2e7760: `Q_ARG(ArnRpc*, this)`, which expands to the same thing on Qt4/5) binds the prvalue `this` to `const T&` and stores its address. The temporary dies at the end of that statement, but `invokeMethod` reads it much later, which is undefined behaviour (stale stack slot). It only matters when `_isIncludeSender` is set (deprecated mode).
**Fix (Qt4/5/6):**
```cpp
ArnRpc*  selfPtr = this;  // Must outlive invokeMethod
ArgInfo  argInfo[21];
...
argInfo[ argc].arg = QArgument<ArnRpc*>( "ArnRpc*", selfPtr);
```
**Done:** as above. Before, an IncludeSender call crashed (SIGSEGV) in a normal build, and ASAN reported stack-use-after-scope in `pipeInput`/`invokeMethod`.

### M13 – Unchecked `getSession()` in ArnServerRemote
**Where:** [src/ArnServerRemote.cpp:362](../../src/ArnServerRemote.cpp#L362), the getter at [src/ArnServer.cpp:590](../../src/ArnServer.cpp#L590)
**Problem:** `ArnServer::getSession()` (public, `\cond ADV`) returns `_newSession`, which is set only while `emit newSession()` runs ([src/ArnServer.cpp:630](../../src/ArnServer.cpp#L630)) and is null otherwise. `ArnServerRemote::onNewSession()` uses the result without a check. If ArnServerRemote lives in another thread, the connection is queued and the slot runs after the reset. Then `ArnServerRemoteSession`'s constructor dereferences null (`_arnServerSession->socket()`), and the session counters have already been increased.
**Fix (Qt4/5/6):** fetch the session first, and `if (!serverSession) return;` before the counters are updated.
**Done:** as above, and the misuse is logged ("must be in same thread as ArnServer"). Before, the slot run outside the signal crashed with a null dereference.

### L1 – Traffic counter casts
[src/ArnSync.cpp:323](../../src/ArnSync.cpp#L323), [:998](../../src/ArnSync.cpp#L998): `quint32(...)`/`uint(...)` casts of the size added to the `quint64` counters.
**Done:** both casts are now `uint()`. 32 bits are ok here: the totals are 64-bit, only the size of each single read or record is cast.

### L2 – Heartbeat timers without parent
[src/ArnRpc.cpp:168-169](../../src/ArnRpc.cpp#L168): the timers don't follow `moveToThread()`. Create them with the `ArnRpc` as parent in `init()`.
**Done:** as above, like `ArnDynamicSignals`. Before, a moved `ArnRpc` got "Timers cannot be started from another thread" and no heartbeat.

### L3 – Unprivileged `message`
[src/ArnSync.cpp:1264-1272](../../src/ArnSync.cpp#L1264): chat and abort-kill messages are accepted before login. Require `_state == Normal` or a privilege, at least on the server side.
**Done:** no change. `ArnServerRemoteSession::onMessageReceived()` already ignores chat and abort-kill without Read/Write, which a session doesn't have before login. The raw `ArnServerSession::messageReceived` signal is for the application, which checks `getAllow()` itself. A client must accept messages before login (e.g. the server's deny message).

### L4 – Server accept loop and limits
[src/ArnServer.cpp:468-489](../../src/ArnServer.cpp#L468): loop `while (hasPendingConnections())`. Consider a configurable max session count.
**Done:** no change. Qt emits `newConnection()` once per accepted socket (`QTcpServerPrivate::readNotification`), so each signal has exactly one pending connection and no loop is needed. A max session count is not wanted now.

### L5 – ArnM singleton lifetime
[src/ArnM.cpp:1049-1054](../../src/ArnM.cpp#L1049), [:146](../../src/ArnM.cpp#L146), [:389](../../src/ArnM.cpp#L389):
- The function-static `QObject` (with a child `QTimer`) is destroyed after `QCoreApplication`, and the link tree is never freed.
- `_mainThread` is the first thread that touches ArnM, which might not be the GUI thread.
- `_isThreadedApp` is written from several threads without synchronisation.

Suggest asserting or logging when first used outside `QCoreApplication::instance()->thread()`, and using `QAtomicInt` for the flag.
**Done:**
- **Main thread:** if `QCoreApplication` exists when ArnM is first used, its thread is the main thread and ArnM is moved there, with a `qWarning` when the first use came from another thread (e.g. a worker, QML's loader thread for `arn:` URLs, Android's UI thread). Before, that other thread became the main thread, and `postSetup()` never ran if it had no event loop. Before `QCoreApplication` exists, the first thread is still used.
- **Flag:** `_isThreadedApp` is a `QAtomicInt` (`fetchAndStoreRelaxed`/`fetchAndAddRelaxed`, Qt4/5/6).
- **Exit:** a `qAddPostRoutine` stops the metrics timer in `~QCoreApplication`. The link tree is still not freed at exit, on purpose: global or static items may still refer to it, and the OS frees it.
- **Tests:** ArnFTest1 `FtArnM` runs each case in a fresh helper process (ArnFTestProc): first use from a worker, first use before `QCoreApplication`, and a clean exit (no Qt timer/thread warnings). They found that `moveToThread()` ran before the metrics `QTimer` child was created, so with a first use from a worker the timer got no parent, stayed in the worker thread and couldn't be started ("Cannot create children…", "Timers cannot be started…"). Fixed: the warning and `moveToThread()` are now last in the constructor, so the timer moves with ArnM.

### L6 – Inconsistent `setValue` sync mode
[src/ArnM.cpp:462-471](../../src/ArnM.cpp#L462): only the `QString` overload calls `addSyncMode(Master)`. Make all overloads consistent, or document why only strings do this.
**Done:** all overloads (`int`, `ARNREAL`, `QByteArray`, `QVariant`, and through them `const char*` and `loadFromFile`) now set Master, like `QString`. A client value set this way now wins at sync over the server's value.

### L7 – ZeroConf TXT length
[src/ArnZeroConf.cpp:230-238](../../src/ArnZeroConf.cpp#L230): entries over 255 bytes get a wrapped length byte and a corrupt record. Reject or truncate with a warning. [:220-221](../../src/ArnZeroConf.cpp#L220): a TXT entry without `=` becomes key = value = whole entry.
**Done:** `setTxtRecordMap` skips an entry over 255 bytes with a `qWarning` (no truncation, a cut value would be silently wrong). `getTxtRecordMap` gives an entry without `=` an empty value (RFC 6763 boolean attribute) and skips empty entries.

### L8 – Salts on old Qt
[src/Arn.cpp:259-268](../../src/Arn.cpp#L259): `qrand()` is seeded with the time ([src/ArnM.cpp:151](../../src/ArnM.cpp#L151)) for Qt < 5.10. For Qt4/old Qt5, read from `/dev/urandom` (Unix) or `CryptGenRandom` (Windows). Note that `sizeof(uint) >= sizeof(quint64)` is never true, so that branch is dead code.
**Done:**
- **Qt ≥ 5.10:** salts (and mDNS random numbers) now come from `QRandomGenerator::system()`, a cryptographically secure OS source, instead of `global()`. The dead `generate64()` branch is removed.
- **Qt < 5.10:** unchanged, still `qrand()`, time-seeded only in ArnM's thread and unseeded (same sequence every run) in other threads. Salts are predictable, so a recorded login could be replayed. Accepted for old Qt; use Qt ≥ 5.10 for servers that use login.

### L9 – Destructor order
[src/ArnClient.cpp:147-153](../../src/ArnClient.cpp#L147): delete `_arnNetSync` (which uses the socket) before `_socket`, and stop the timers first.
**Done:** the order advice was wrong. Deleting the socket first is needed, its `disconnected` makes `ArnSync::disConnected()` clear `_isConnected` before `~ArnSync` deletes the item nets. The real bug: that `disconnected` (also from `close()`/`disconnectFromArn()`) ran `reConnectArn()`, and with 2 or more hosts in the Arn list it started connecting to the next host, also on the socket being destroyed. Now `_isClosed` is set first (also in `~ArnClient`) and `reConnectArn()` does nothing when closed. The Disconnected status is still emitted.

### P1 – C++11 in core code
[src/ArnSync.cpp:1463](../../src/ArnSync.cpp#L1463): `for (auto err : errors)`. Replace with `foreach (const QSslError& err, errors)` to keep Qt4/C++98 compilers working (the rest of the code uses the `arnNullptr` shim for this reason).
**Done:** as above (now at [src/ArnSync.cpp:2013](../../src/ArnSync.cpp#L2013)). Other lambdas are in `#if 0` or in scriptjs-only code, which needs Qt5.

### P2 – Qt6-deprecated APIs
`-Wno-deprecated-declarations` in [ArnLib.pro:24](../../ArnLib.pro#L24) hides:
- `QVariant::Type(...)` / `QVariant::String`: [src/ArnLink.cpp:660](../../src/ArnLink.cpp#L660), [:705](../../src/ArnLink.cpp#L705), [src/ArnM.cpp:520](../../src/ArnM.cpp#L520), ArnBasicItem.cpp, ArnRpc.cpp
- `QMetaType::type(const char*)`: [src/ArnM.cpp:514](../../src/ArnM.cpp#L514), ArnBasicItem.cpp, ArnRpc.cpp
- static `QMetaType::create/destroy/load/save(int, ...)`: ArnBasicItem.cpp, ArnRpc.cpp
- `SIGNAL(activated(int))` on `QSocketNotifier`: [src/ArnZeroConf.cpp:466](../../src/ArnZeroConf.cpp#L466), 609, 777, 982. This works in Qt6 only through a MOC_COMPAT shim marked "Qt7: consider removing".

**Fix:** add small helpers in `ArnCompat` (e.g. `Arn::metaTypeId(name)`, `Arn::variantConvert(v, id)`, `Arn::canConvertToString(v)`) with `#if QT_VERSION` branches. Then enable deprecation warnings for Qt6 builds only.
**Done:**
- **Helpers** in [src/ArnInc/ArnCompat.hpp](../../src/ArnInc/ArnCompat.hpp) (`Arn::metaTypeId`, `metaTypeName`, `variantConvert`, `canConvertToString`, `variantOfType`, `metaTypeCreate/Destroy/Load/Save`), one Qt6/Qt5/Qt4 branch each. All call sites in ArnBasicItem, ArnRpc, ArnM, ArnLink, ArnQml and ArnScript use them; ArnXStringMap uses `userType()`.
- **QSocketNotifier:** ArnZeroConf connects `activated(QSocketDescriptor,QSocketNotifier::Type)` on Qt6, `activated(int)` before.
- **Warnings:** `ArnLib.pro` passes `-Wno-deprecated-declarations` only for Qt < 6. The Qt 6.6 library and script/zeroconf builds have 0 deprecation warnings from ArnLib sources (104 lines before). Qt 5.15 builds, and ArnUtest1 passes there. Qt4 is only checked by reading the code.
- **Found while fixing:** `$help` showed binary argument types as `t<T>` instead of `tb<T>` (`QVariant varPar( type)` made an Int variant). It now uses `Arn::variantOfType()`.

**Qt 6.5–6.9 adaptations, done in a2e7760 "Adopted to Qt6.9":**
- `Q_ARG` returns `QMetaMethodArgument` since Qt 6.5 and can't be assigned to `QGenericArgument`. Replaced with `QArgument<ArnRpc*>(...)` at [src/ArnRpc.cpp:715](../../src/ArnRpc.cpp#L715). This is the same expansion as before on Qt4/5. It still has the dangling-temporary bug, see **M12**.
- `ArnRpcReceiverStorage` moved to [src/private/ArnRpc_p.hpp](../../src/private/ArnRpc_p.hpp) with `Q_OBJECT`, which `findChild<>`/`qobject_cast` require on newer Qt6 ([src/ArnRpc.cpp:300](../../src/ArnRpc.cpp#L300), [:474](../../src/ArnRpc.cpp#L474)). The header is listed in `HEADERS` ([src/ArnLib.pri:97](../../src/ArnLib.pri#L97)), so moc runs. This is fine on Qt4/5.
- `CONFIG += c++17` for Qt6 in [ArnLib.pro:42](../../ArnLib.pro#L42). It is redundant (Qt6 already requires C++17) and missing from `ArnLib.pri`/`arnlib.prf`, which is harmless.
- Verified here only on Qt 6.6.3 (core + ArnUtest1 build and pass). Not built on 6.9 in this review.

### P3 – `core5compat`
[src/ArnLib.pri:10](../../src/ArnLib.pri#L10), [arnlib.prf:31](../../arnlib.prf#L31), [tests/ArnUtest1/ArnUtest1.pro:14](../../tests/ArnUtest1/ArnUtest1.pro#L14): QRegExp is already replaced by `ArnRegExp` on Qt6. Check whether anything still needs `core5compat`, and remove it so users don't need the module.
**Verified:** core + client + qml and ArnUtest1 build, and all tests pass, on Qt 6.6.3 *without* the module (`qmake6 ArnUtest1.pro -after "QT-=core5compat"`). The `QT += core5compat` lines can be dropped, though the Discover/Script parts were not part of that build.
**Done:** kept on purpose. ArnLib itself doesn't need it, but applications such as ArnBrowser use `QRegExp` on Qt6 and rely on ArnLib adding `core5compat`.

### P4 – Build and install
- [ArnLib.pro:80-85](../../ArnLib.pro#L80): hard-coded `/usr/include/ArnInc` and `/usr/lib64`. Use `PREFIX` / `$$[QT_INSTALL_*]` defaults.
- [ArnLib.pro:92-107](../../ArnLib.pro#L92): `write_file(arnlib_conf.pri)` writes into the source tree at qmake time, which breaks read-only and shadow builds. Write to `$$OUT_PWD`.
- [ArnLib.pro:24](../../ArnLib.pro#L24): GCC-only warning flags. Wrap them in `gcc|clang { ... }`.
- The `scriptauto` logic is duplicated in [src/ArnLib.pri](../../src/ArnLib.pri) and [arnlib.prf](../../arnlib.prf). Keep one copy.

**Done (portability):** the warning flags are only set for gcc/clang (`!win32-msvc*:!msvc`), and the unix install paths use `PREFIX` (default `/usr`) and `LIBDIR` (default `$PREFIX/lib64` or `$PREFIX/lib`), same result as before without them ([doc/Install.md](../Install.md)). Still open (maintenance): `write_file(arnlib_conf.pri)` into the source tree and the duplicated `scriptauto` logic.
**Done (maintenance):** `arnlib_conf.pri` is written to `$$OUT_PWD` and installed from there, so shadow builds no longer write into the source tree. The `scriptauto` logic is kept in both files on purpose (`arnlib.prf` is installed alone, and keeps a choice from `arnlib_conf.pri`), with a keep-in-sync comment in each.

### P5 – Tests
[tests/ArnUtest1/ArnUtest1.cpp](../../tests/ArnUtest1/ArnUtest1.cpp) covers MQFlags, XStringMap, events, items and QML only. Suggested additions:
- XStringMap malformed and fuzz input (catches C2). An ad-hoc `testXStringMapMalformed` was used to check the C2 fix; add it to the repo.
- Leaf/twin destroy with `ArnM::destroyLink` (C1). Already covered: `testArnBasicItemDestroy`/`testArnItemDestroy` abort on the C1 bug.
- RPC with 11+ arguments and named arguments (catches C3).
- Persist SAPI with `..` paths (C4).
- Loopback `ArnServer` ↔ `ArnClient`: sync, login OK/fail, encrypt policy.
- Non-ASCII string round-trip through `arnExport`/`arnImport` (H7).
- Run the tests on Qt5 and Qt6 (Qt 6.6.3 / `qmake6` is available on the dev machine) and, if possible, on a Qt4 toolchain.

**Done:** [tests/tests.pro](../../tests/tests.pro) builds two QtTest programs, each running all its test classes in one process ([tests/common/UtestCommon.hpp](../../tests/common/UtestCommon.hpp) `utRunTests`):
- **ArnUtest1** (local): the old tests plus `UtLocal` (XStringMap malformed/fuzz C2, UTF-8 export H7, export decode, variant import M9, compat helpers P2, setValue Master L6, rand L8, remote regexp check M8, ZeroConf TXT L7, setThreaded/bidir M10, thread proxy stress M3, pipe sequence, valve, depend) and `UtRpc` (positional/named/default args, `$help`, 11+ args C3, IncludeSender M12, binary args M9, heartbeat L2).
- **ArnUtest2** (network over loopback and persist): sync both ways, login, encrypt policy, own certificate H1 (test-only cert in `tests/ArnUtest2/certs/`), noLoginNets M11, client without key M7, receive line limit H5, get without Create H6, clearArnList M1, mount points M2, dead queue items M4, queue number wrap M5, pipe overwrite/regexp/queue limit M8, client close/delete/reconnect L9, ServerRemote M13, persist file load/save M6, persist DB, persist sapi path traversal C4.
- A few tests reach internals through [tests/common/UtestPeek.cpp](../../tests/common/UtestPeek.cpp), the only test file using `#define private public`.
- Verified: Qt 6.6.3 and Qt 5.15.2, 70 + 38 tests pass, repeated runs pass; ASAN clean (ArnUtest1 needs `ASAN_OPTIONS=allocator_may_return_null=1` for the huge-count reserve in the M9 test).
- **Found by the tests:** on Qt5, a named RPC call with a missing `int` argument got an uninitialized value (Qt5 `QMetaType::create()` default-initializes basic types). Fixed in `Arn::metaTypeCreate()`, which now value-initializes on Qt4/5.
- Saved for later: nothing left. The L5 tests (ArnM first use from other threads) and the M7 build without the ArnLib resource are done in ArnFTest1, the MITM proxy tests in ArnUtest2 `UtMitm`.

**More tests:** new test classes for the major aspects of the other classes, still one process per program:
- **ArnUtest1:** `UtBase` (path helpers, Math, XStringMap edit/lookup/enum/convert, ArnLinkHandle, enum texts), `UtItem` (value types, changed signals, ignore same/echo, delay, modes, template, uncrossed, uuid/folder open, folder signals, atomic ops, destroy, pipe pair, ArnAdaptItem also from a thread, ArnM values/tree/files/error log), `UtMonitor` (found, created, deleted, mode changed, reStart, closed), `UtSapi` (ArnSapi call/reply, types, no_queue, batchConnectFrom, default call, default path, text; ArnRpc invoke, named args, sequence), `UtQml` (ArnItem, Arn singleton, XStringMap, ArnMonitor and MFileIO in a QQmlEngine), `UtScript` (JS ArnItem/arn/changed/template/addObject/errors, ArnScriptJobs job and watchdog).
- **ArnUtest2:** `UtNet2` (ls/get/set/version commands, WhoIAm, chat and kill via ArnServerRemote, traffic, read only user, free path, login key rounds, ClientSyncMode rules, Null rule, AutoDestroy, global/local destroy, atomic ops, bidir, ArnMonitor via client, registerClient), more `UtPersist` (DB value after restart, sapi info/ls/flush, dbLs/mandatory/markUnused) and `UtDiscover` (ZeroConf register/browse/resolve/lookup, ArnDiscover advertise/browse, ArnDiscoverConnector direct host).
- Verified: Qt 6.6.3 and Qt 5.15.2, 162 + 68 tests pass, repeated runs pass; ASAN and LeakSanitizer clean; ArnBrowser builds.
- Split by dependency: ArnUtest1 and ArnUtest2 need only Qt. `UtDiscover` and the ZeroConf TXT test (dns_sd lib, mDNS daemon) moved to **ArnUtest3**, switched in [tests/ArnUtestConf.pri](../../tests/ArnUtestConf.pri). **ArnTestAll** runs all tests in one program (161 + 63 + 6 = 230 on Qt5 and Qt6).
- **Found and fixed:**
  - `ArnItem::doItemUpdate()` emitted `changed(QVariant)` only when `changed(QByteArray)` was connected.
  - `~ArnScriptWatchdogThread()` waited without `quit()`, so deleting a started `ArnScriptJobs` hung.
  - QML `MFileIO` read only a `file:` url and wrote only a plain path; now both forms work for all four functions (and `readBytes()` uses `toLocalFile()`).
  - StdAutoMaster: a Master client object with a Null value didn't get the server value at connect (doc: temporary Slave). The client dropped the server's sync value as an echo to a Master; `doCommandFlux()` now lets it through for an init-slave item.
  - `~ArnRpc()` didn't delete the receiver method table (leak per ArnRpc/ArnSapi that got a call).
- **Limitation:** the script job watchdog thread is ready first after the main event loop has run, so an endless loop in `jobInit()` (or the first `jobEnter()`) run from `ArnScriptJobs::start()` is not stopped.

**Destroy and monitor threading (found by `UtMonitor::testDeleteSeenInWorkerThread`):**
- **Deadlock:** a monitoring ArnItemNet in another thread (e.g. a local ArnMonitor in a worker thread, or a monitored object whose pipe/save mode is set from a worker) handled LinkCreate/ModeChange in the sender thread while `ArnLink::sendArnEvent()` held the link mutex, and sent its monitor event on the same link, i.e. locked the same plain QMutex again. Fixed: the link mutex is recursive (`ARN_RecursiveMutex`; on Qt6 `ArnEvent::setTargetMutex()` takes a `QRecursiveMutex*`). `ArnItemNet::arnEvent()` also read the event after handing it to the other thread; it now reads the data first.
- **Use after free:** `ArnEvRetired` and `ArnEvLinkCreate` carried a raw `ArnLink*`. A copy posted to another thread could be handled after the link was deleted (e.g. a "below" Retired event at a worker thread ArnMonitor when a child without items is destroyed). Fixed: the events carry copies of the path and folder flag (`startPath()`, `isStartFolder()`, `isFolder()`); `startLink()` and `ArnEvLinkCreate::arnLink()` are removed.
- **Mount point lost:** when a client mount point folder (or a parent) was destroyed, the mount point ArnItemNetEar was closed and never opened again, so new objects under the mount were not synced (`UtNet2::testMountPointAfterDestroy`). Fixed: the mount point ear opens the same path again (`ArnItemNetEar::setAutoReopen()`), retrying until the old link is deleted.
- **Root destroy:** `ArnM::destroyLink("/")` (also a remote `delete path=/`) retired the whole tree including the root: every later create failed with `ArnError::Retired`, or with no children left the root was deleted and `ArnM::_root` dangled (`FtArnM::testDestroyRoot`). Fixed: the root is never retired, "/" destroys each child except `/Local/`, which is kept as ArnM holds its system links there.
- **Pending event chain:** `ArnEvent::inhibitPendingChain()` left each inhibited event's back link (`_targetPendingChain`) set, so its later `~ArnEvent()` wrote into the item's private data or another event. For a deleted ArnItem this always was a write after free (`~QObject` deletes its posted events after the item data), and for a reopened item it could cut the new chain (`UtItem::testPendingEventsOfDeletedItem`, ASAN). Fixed: the back link is cleared too. Also `ArnBasicItem::close()` no longer clears the head event's mutex first, so the chain is traversed under the link mutex.

### P6 – Stale in-source build outputs
[tests/ArnUtest1/](../../tests/ArnUtest1/) contains old Qt 5.15 build outputs (`*.o`, `moc_*.cpp`, `ArnUtest1.moc`, `qrc_*.cpp`, `Makefile`). They are git-ignored, so `git status` doesn't show them. A Qt6 shadow build picks up the stale `ArnUtest1.moc` (through `#include "ArnUtest1.moc"`, which finds the source dir first) and fails with "This file was generated using the moc from 5.15.1".
**Fix:** `make distclean` (or delete them) in the source dir, and use shadow builds only. Optionally add a note to [doc/Install.md](../Install.md).
**Done:** the 85 stale files were removed (`ArnUtest1.pro.user` kept), a Qt6 shadow build of ArnUtest1 now builds and passes. [ArnUtest1.pro](../../tests/ArnUtest1/ArnUtest1.pro) warns when a stale `ArnUtest1.moc` is found in the source dir, and [doc/Install.md](../Install.md) has a note.

---

## Review 2 – 2026-11-27 (commit b9d34b4)

Reviewed commit: `b9d34b4` (branch `fix2026`) · Review date: 2026-11-27
Scope: all of `src/` again (link, items, events, ArnM, sync/login, client, server, server remote, persist, RPC, depend, monitor, pipe, valve, discover, zeroconf, QML, script jobs). Items already covered by the first review are not repeated.
Found by reading the code, **not yet reproduced** by tests. **Verdict** per item: *Confirmed* = the code path is clear, *Plausible* = depends on timing or usage.
Same constraint as above: fixes must work with Qt 4, 5 and 6.

### Checklist (Review 2)

#### High
- [x] **H8** WhoIAm keys from the client become server tree paths before login: memory DoS and spoofed session info – [src/ArnServerRemote.cpp:131](../../src/ArnServerRemote.cpp#L131) – fixed (paths created after login)
- [x] **H9** Use after free: events delivered to an `ArnAdaptItem` that another thread deleted – [src/ArnLink.cpp:254](../../src/ArnLink.cpp#L254) – no change, documented

#### Medium
- [x] **M14** A closed or reopened `ArnItemB` still handles its inhibited (stale) posted events – [src/ArnItemB.cpp:367](../../src/ArnItemB.cpp#L367) – fixed
- [x] **M15** `ArnLink::_isAtomicOpProvider` is never initialized – [src/ArnLink.cpp:60](../../src/ArnLink.cpp#L60) – fixed
- [x] **M16** `ArnItemQml::_variantType` is never initialized – [src/ArnQml.cpp:130](../../src/ArnQml.cpp#L130) – fixed
- [x] **M17** `ArnDynamicSignals` stack overflow for signals with more than 8 parameters – [src/ArnRpc.cpp:108](../../src/ArnRpc.cpp#L108) – fixed
- [x] **M18** Discover browser indexes -1 when a service name already exists – [src/ArnDiscover.cpp:580](../../src/ArnDiscover.cpp#L580) – Ok, not reachable with public classes
- [x] **M19** `ArnDepend::add(service, 0)` never completes – [src/ArnDepend.cpp:320](../../src/ArnDepend.cpp#L320) – fixed

#### Low
- [x] **L10** `ArnItemPrivate::_emitChangedVariant` is not initialized – [src/ArnItem.cpp:88](../../src/ArnItem.cpp#L88) – fixed
- [x] **L11** Threaded pipe `addValue(ARNREAL)` sends only 6 significant digits – [src/ArnLink.cpp:591](../../src/ArnLink.cpp#L591) – fixed
- [x] **L12** `ArnMonitor::start()` again duplicates a connection and keeps the found list – [src/ArnMonitor.cpp:203](../../src/ArnMonitor.cpp#L203) – fixed
- [x] **L13** `ArnClient::onCommandDelete()` holds its mutex across `destroyLink()`: possible self-deadlock – [src/ArnClient.cpp:1110](../../src/ArnClient.cpp#L1110) – fixed
- [x] **L14** Mount point paths compared without a trailing `/` – [src/ArnClient.cpp:421](../../src/ArnClient.cpp#L421) – fixed
- [x] **L15** `ArnPersist::sapiRm` uses the raw path for the persist map, the file can come back – [src/ArnPersist.cpp:1120](../../src/ArnPersist.cpp#L1120) – fixed
- [x] **L16** `ArnScriptJobs::addJob(cfg, 0)` gives a division by zero – [src/ArnScriptJobs.cpp:398](../../src/ArnScriptJobs.cpp#L398) – fixed
- [x] **L17** ArnItemJs template constructor parents a fallback item to the `this` under construction – [src/ArnScript.cpp:235](../../src/ArnScript.cpp#L235) – fixed

### Details (Review 2)

#### H8 – WhoIAm keys become server tree paths, before login
**Where:** [src/ArnServerRemote.cpp:120-138](../../src/ArnServerRemote.cpp#L120), the info handler [src/ArnSync.cpp:1850](../../src/ArnSync.cpp#L1850)
**Problem:** `onInfoReceived(WhoIAm)` runs `ArnM::setValue( _sessionPath + wimXsm.key(i) + "/value", ...)` for every key in the client's WhoIAm. The keys are not checked. WhoIAm is exchanged in the info phase, before login, and the server answers every `info type=WhoIAm`, so a client can send it any number of times.
**Impact (pre-login, remote):**
- Memory DoS: one 1 MB line (`receiveLineMaxPreLogin`) with short distinct keys creates about 10⁵ links, and nothing limits the number of lines. The links stay until the session ends (`shutdown()` destroys the session path).
- Spoofing: keys like `LoginName`, `HostIp`, `HostName`, `name` overwrite the session's own status values, e.g. a not logged in client can show `LoginName=admin` in ArnBrowser. A key with `/` creates arbitrary sub trees, and `Kill` writes the kill mode (own session only).
- Only when the server application uses `ArnServerRemote`.

**Fix:** accept only a fixed set of keys (`Agent`, `UserName`, … as documented), or put the entries under a `WhoIAm/` subfolder with a key check (no `/`, no `!`, not empty, limited count and length). Write them once per session (ignore later WhoIAm in ArnServerRemoteSession).
**Verdict:** Confirmed.

**Done (another way):** the WhoIAm paths are only created for an authorized session, so the keys are post-login input (trusted, no key filter):
- `ArnServerRemoteSession::publishWhoIAm()` creates `<session>/<Key>/value` from `ArnServerSession::remoteWhoIAm()`. It runs at WhoIAm when the session already has rights (no login demanded or `noLoginNets`: `getAllow()` is not None from the start, same behaviour as before), otherwise at `loginCompleted`, before `LoginName/value` is set, so a WhoIAm key can't hide the real login name. A WhoIAm after login is published again.
- Before login only the fixed `name` value is updated (from `Agent`/`UserName`), so a session that fails login can still be identified.
- Nothing new is stored: `ArnSync` keeps only the latest WhoIAm, and a repeated WhoIAm before login just replaces it (bounded by the H5 pre-login line limit).
- No wire or API change; `ArnServerRemoteSession` is not exported, so its new members don't affect the ABI. `ArnServerRemote` doc says when the entries appear.

**Tests:** ArnUtest2 `UtNet2::testWhoIAmAfterLogin` (no login demanded: published at once; demanded, not logged in: `name` set but no `Agent/value` or `LoginName/value`; logged in: `Agent/value` and `LoginName/value`). It fails on the old code. Qt 6.6.3 and Qt 5.15.2: ArnUtest1, ArnUtest2, ArnFTest1 and ArnTestAll pass.

#### H9 – Use after free of an ArnAdaptItem in another thread
**Where:** [src/ArnLink.cpp:243-273](../../src/ArnLink.cpp#L243) (`sendArnEvent`), [src/ArnCoreItem.cpp:69](../../src/ArnCoreItem.cpp#L69), [src/ArnAdaptItem.cpp:684](../../src/ArnAdaptItem.cpp#L684) (`thread()`), [:764](../../src/ArnAdaptItem.cpp#L764)
**Problem:** `ArnAdaptItem::thread()` returns the current thread ("no real affinity"), so `ArnLink::sendArnEvent()` always puts an ArnAdaptItem in `subscrInThread`. The list is collected under the link mutex, but delivered by `sendEventsInThread()` after the unlock. If thread A deletes the item in that window (`~ArnBasicItem` → `close()` → `unsubscribe()` gets the lock just after B released it), thread B then calls `sendArnEventItem()` on freed memory. If A only closes it, B still calls the changed callback of a closed item (`setTarget(this)` is set again by B).
**Impact:** heap use after free / crash, for ArnAdaptItem used from several threads, which is its purpose. Local, not remote.
**Fix (to be chosen):**
- Deliver to ArnAdaptItem recipients while still holding the link mutex (it is recursive now, so a callback setting the same link works; a callback locking other links gets a lock order risk).
- Or a per item guard: `sendArnEventItem()` and `~ArnAdaptItem` share a guard (e.g. ref count in the link's subscribe entry) so the destructor waits until a delivery in progress is done.

**Verdict:** Plausible (race window, not reproduced).

**Done:** no code change, by decision. No users of ArnAdaptItem were found outside ArnLib's own tests, and a fix needs either a delivery guard (unsubscribe waits for deliveries in other threads) or delivery under the link lock (lock order deadlock risk for callbacks that set other links, e.g. a twin). The rule is documented in [src/ArnInc/ArnAdaptItem.hpp](../../src/ArnInc/ArnAdaptItem.hpp): callbacks run in the thread that changes the object, after its lock is released, so don't delete an ArnAdaptItem while another thread can change the same object, and after `close()` a callback already in progress can still be called (class description, and notes on `~ArnAdaptItem()` and `close()`). The fix options above stay for later.

#### M14 – ArnItemB handles inhibited events
**Where:** [src/ArnItemB.cpp:357-426](../../src/ArnItemB.cpp#L357), inhibit in [src/ArnEvent.cpp:167](../../src/ArnEvent.cpp#L167), called from `ArnBasicItem::close()` [src/ArnBasicItem.cpp:200](../../src/ArnBasicItem.cpp#L200); same gap in `ArnItemNetEar::customEvent()` [src/ArnItemNet.cpp:462](../../src/ArnItemNet.cpp#L462)
**Problem:** events from another thread are posted to the ArnItemB (QObject). At `close()` they are inhibited by clearing `target`. `ArnBasicItemEventHandler::defaultEvent()` checks `target`, but `ArnItemB::doEvent()` does not, so the stale event is still handled.
**Impact:**
- A closed item emits `changed()` (value 0/empty) or `arnLinkDestroyed()`.
- An item that was reopened on another path (`open()` closes first) emits the old link's pipe data (ArnPipe gets a message from the old pipe), and an old Retired event emits `arnLinkDestroyed()` for the new link: `ArnRpc::destroyPipe()` then deletes the new pipe, `ArnPersist::doArnDestroy()` removes the new item from its maps.
- Only when the value is set from another thread than the item's (threaded link).

**Fix:** at the start of `ArnItemB::customEvent()` skip `doEvent()` for an Arn event with `target() == arnNullptr`, but still call `ArnBasicItem::arnEvent()`. Same check in `ArnItemNetEar::customEvent()` before its own handling.
**Verdict:** Co

**Done:** `ArnItemB::customEvent()` skips `doEvent()` for an Arn event with `target() == arnNullptr` (inhibited at close), but still calls `ArnBasicItem::arnEvent()`, whose handler checks `target` itself. `ArnItemNetEar::customEvent()` does the same check before its own handling. `ArnMonitor::customEvent()` already checked `target` and ends in `ArnItemB::customEvent()`, so it is covered too. In-thread (direct) delivery always sets `target`, so it is not affected. No header, ABI or wire change.
**Tests:** ArnUtest1 `UtItem::testStaleEventsOfClosedItem` (worker thread item: no `changed()` after `close()` with pending events, none from the old link after `open()` on another path, and the new link's events still arrive). It fails on the old code (two stale `changed(0)`).nfirmed.

#### M15 – Uninitialized `_isAtomicOpProvider`
**Where:** [src/ArnLink.cpp:60-87](../../src/ArnLink.cpp#L60), member [src/ArnLink.hpp:185](../../src/ArnLink.hpp#L185), used at [src/ArnLink.cpp:470](../../src/ArnLink.cpp#L470), [:515](../../src/ArnLink.cpp#L515), [:560](../../src/ArnLink.cpp#L560), [src/ArnSync.cpp:1640](../../src/ArnSync.cpp#L1640)
**Problem:** the constructor sets all other bitfields, but not `_isAtomicOpProvider`. The neighbouring bitfield writes only touch their own bits, so the bit keeps whatever the heap had, e.g. from a deleted link.
**Impact:** on a bidir link `setBits`/`addValue` may be applied locally instead of sent to the provider (or the reverse), and the server applies a remote `atomop` on a link that is not a provider. Random, depends on heap reuse.
**Fix:** `_isAtomicOpProvider = false;` in the constructor.
**Verdict:** Confirmed.

**Done:** `_isAtomicOpProvider = false;` in the `ArnLink` constructor.
**Tests:** ArnUtest1 `UtItem::testAtomicOps` now creates and destroys a provider leaf 20 times, and checks that each new leaf (often in the freed memory) is not a provider. On the old code it fails already at the first new leaf in a normal Qt 6 build (glibc reuses the chunk).

#### M16 – Uninitialized `ArnItemQml::_variantType`
**Where:** [src/ArnQml.cpp:130-136](../../src/ArnQml.cpp#L130), member [src/ArnInc/ArnQml.hpp:420](../../src/ArnInc/ArnQml.hpp#L420), used at [src/ArnQml.cpp:194](../../src/ArnQml.cpp#L194)
**Problem:** the constructor sets `_isCompleted` and `_useUuid`, not `_variantType`. (`ArnItemJs` has `= 0` in the header; that C++11 form can't be used here, since QML Qt4 must build.)
**Impact:** a QML `variant` write without `variantType` converts to a random type id: the value is dropped with "Can't convert" or stored as a wrong type. Reading `variantType` gives a random type name.
**Fix:** `_variantType = 0;` in the constructor.
**Verdict:** Confirmed.

**Done:** `_variantType = 0;` in the `ArnItemQml` constructor (no variantType, no conversion).
**Tests:** ArnUtest1 `UtQml::testQmlItemVariant`: an ArnItemQml constructed in memory filled with 0xbe (deterministic, like ASAN malloc fill) stores a `setVariant()` value as is and has an empty `variantType`; the same from QML (`it.variant = 'xyz'`). On the old code it fails with "Can't convert: type= -1094795586" and the value is dropped.

#### M17 – ArnDynamicSignals with more than 8 parameters
**Where:** [src/ArnRpc.cpp:98-133](../../src/ArnRpc.cpp#L98), [`addSignal()` :136](../../src/ArnRpc.cpp#L136)
**Problem:** `qt_metacall()` fills `MQGenericArgument args[8]` for every parameter of the signal, and `addSignal()` accepts any number. `invoke()` takes at most 8 arguments anyway.
**Impact:** a sender signal (ArnSapi `rq_`/`pv_` signal, `addSenderSignals`) with 9 or 10 parameters writes past the stack array on each emit. Local API mistake, not remote input.
**Fix:** in `addSignal()`, refuse a signal with more than 8 parameters, log `ArnError::RpcInvokeError` and return false.
**Verdict:** Confirmed.

**Done:** `ArnRpc::addSenderSignals()` skips a signal with more than 8 parameters and logs `ArnError::RpcInvokeError` ("Rpc signal has more than 8 parameters, skipped: <signature>"). `ArnDynamicSignals::addSignal()` also refuses it (returns false, not connected), as a guard for other callers. `addSenderSignals()` is now documented in `ArnRpc.hpp`. No ABI or wire change.
**Tests:** ArnUtest1 `UtRpc::testRpcSenderMaxArgs`: a sender with `sig_two(int,int)` and `sig_nine(9 × int)`, the 2-parameter signal makes an rpc call, the 9-parameter one is logged and sends nothing. On the old code it fails (no error logged, and the emit would write past `args[8]`).

#### M18 – Discover browser index -1
**Where:** [src/ArnDiscover.cpp:573-585](../../src/ArnDiscover.cpp#L573), [`newServiceInfo()` :738](../../src/ArnDiscover.cpp#L738)
**Problem:** `newServiceInfo()` returns -1 when the name already exists. `onServiceAdded()` only has `Q_ASSERT(index >= 0)`, then emits `serviceAdded(-1, name)` and runs `doNextState( d->_activeServInfos[-1])`. The name already exists e.g. when the application called `resolve(name)` (public in `ArnDiscoverBrowserB`) before browse reported the service, or after a browse remove and a manual resolve.
**Impact:** out of bounds access in release builds (crash or memory corruption). Input is the local mDNS network.
**Fix:** for an existing name, update its browse id and domain (or just return); never use an index < 0.
**Verdict:** Ok, no change. The premise above is wrong: `resolve()` and `browse()` are protected in `ArnDiscoverBrowserB`, and the class rule ([src/ArnInc/ArnDiscover.hpp:224](../../src/ArnInc/ArnDiscover.hpp#L224)) says they may never be used on the same instance. `ArnDiscoverBrowser` exposes only browse and `ArnDiscoverResolver` only resolve. `ArnZeroConfBrowser` drops a second add of the same name ([src/ArnZeroConf.cpp:1031](../../src/ArnZeroConf.cpp#L1031)). Only a custom subclass breaking the rule could get index -1.

#### M19 – Dependency on state id 0 never completes
**Where:** [src/ArnDepend.cpp:225](../../src/ArnDepend.cpp#L225), [:320](../../src/ArnDepend.cpp#L320)
**Problem:** `add(service, stateId)` turns on the state check for `stateId >= 0` (doc: -1 = don't care), but `stateCheck()` accepts only `stateId > 0`.
**Impact:** `add("X", 0)` never emits `completed()`, the refresh timer runs forever. 0 is the offer's start state.
**Fix:** `slot->stateId >= 0` in `stateCheck()`.
**Verdict:** Confirmed.
**Done:** `stateCheck()` accepts `slot->stateId >= 0`. A slot added by state name keeps the default `stateId = -1`, so it can't complete on the id.
**Tests:** ArnUtest1 `UtLocal::testArnDependStateId`: `add(service, 0)` completes at the offer's start state; `add(service, 2)` does not complete at state id 1 and completes at 2. On the old code the state 0 dependency never completes.

#### L10 – Uninitialized `_emitChangedVariant`
[src/ArnItem.cpp:83-94](../../src/ArnItem.cpp#L83): all `_emitChanged*` counters are set except `_emitChangedVariant`. Since 0e1266c `doItemUpdate()` really uses it, so with a non zero start value every update does a needless `toVariant()` and emits `changed(QVariant)` with no receiver.
**Fix:** `_emitChangedVariant = 0;`. **Verdict:** Confirmed.
**Done:** `_emitChangedVariant = 0;` in the `ArnItemPrivate` constructor. Besides the needless emit, a start value of 0xffff (`quint16`) wrapped to 0 at the first connect, so that receiver never got `changed(QVariant)`.
**Tests:** ArnUtest1 `UtItem::testItemVariantSignalInit`: a freed block of `sizeof(ArnItemPrivate)` filled with 0xff is reused by the new item's private data; a `changed(QVariant)` spy must get the update. On the old code the spy gets nothing.

#### L11 – Real precision in threaded pipe `addValue`
[src/ArnLink.cpp:589-592](../../src/ArnLink.cpp#L589): `QByteArray::number( newValue)` gives 6 significant digits, `setValue(ARNREAL)` uses `digits10` ([:350](../../src/ArnLink.cpp#L350)). Receivers of the pipe value data get a rounded value.
**Fix:** same format as `setValue(ARNREAL)` (`'g'`, `digits10`, float/double). **Verdict:** Confirmed.
**Done:** `addValue(ARNREAL)` builds the pipe value data like `setValue(ARNREAL)`: `'g'` with `digits10` for float or double (`ARNREAL_FLOAT`). The int variants (`setValue(int)`, `setBits`, `addValue(int)`) were already exact.
**Tests:** ArnUtest1 `UtItem::testPipeAddRealPrecision`: threaded pipe link, atomic op provider on the `!` side, `addValue(1.0/3)` on the plain side; a second item's `changed(QString)` must give 1/3 within 1e-12. On the old code it gets "0.333333".

#### L12 – ArnMonitor restart
[src/ArnMonitor.cpp:142-205](../../src/ArnMonitor.cpp#L142): every `start()` (also `setMonitorPath()`, QML path change) adds `connect( arnLinkDestroyed → monitorClosed)` again, so `monitorClosed()` is emitted once per earlier start. `start()` also keeps `_foundChilds`, so a new start on the same path hides `arnChildFound` for the already known children (`reStart()` clears it).
**Fix:** `Qt::UniqueConnection` (Qt ≥ 4.6) or connect once in `init()`, and clear `_foundChilds` in `start()`. **Verdict:** Confirmed.
**Done:** `start()` clears `_foundChilds` and connects `arnLinkDestroyed → monitorClosed` with `Qt::UniqueConnection`.
**Tests:** ArnUtest1 `UtMonitor::testStartAgain`: a second `start()` on the same path gives `arnChildFound` again for both present children, and destroying the folder gives exactly one `monitorClosed`. On the old code the second start reports nothing.

#### L13 – Mutex held across destroyLink in ArnClient
[src/ArnClient.cpp:1106-1122](../../src/ArnClient.cpp#L1106): `onCommandDelete()` (remote delete) keeps `QMutexLocker` on `d->_mutex` while `ArnM::destroyLink()` runs synchronously. The Retired event reaches `ArnSync::customEvent()`; for a monitor item it calls `doArnMonEvent()`, which calls `_toRemotePathCB` → `getLocalRemotePath()` when the client has no remote Read right (free paths only, [src/ArnSync.cpp:2112](../../src/ArnSync.cpp#L2112)). That locks the same non-recursive QMutex: self-deadlock of the main thread.
**Fix:** find `localPath` under the lock, release it, then call `destroyLink()`. **Verdict:** Plausible (needs monitor + free path client + server delete).
**Done:** `onCommandDelete()` finds `localPath` under the lock and calls `destroyLink()` after releasing it. Also covers a second, more likely trigger: an application slot on `ArnMonitor::monitorClosed()` / `arnLinkDestroyed()` that uses the client (e.g. restarts the monitor, `getLocalRemotePath()`, mount point functions) during the synchronous destroy.
**Tests:** ArnUtest2 `UtNet2::testServerDeleteNoDeadlock`: a client monitor on a mounted folder, its `monitorClosed` slot calls `client->getLocalRemotePath()`, the server destroys the folder; the slot runs once and gets the mount paths. On the old code the main thread deadlocks in `getLocalRemotePath()` (killed by timeout).

#### L14 – Mount point prefix compare
[src/ArnClient.cpp:416-427](../../src/ArnClient.cpp#L416), lookups at [:834](../../src/ArnClient.cpp#L834) and [:1115](../../src/ArnClient.cpp#L1115): `localPath`/`remotePath` are stored as given (no trailing `/`) and compared with `startsWith`.
- `addMountPoint("/Mnt/ab")` is refused as "not exclusive" when `/Mnt/a` exists.
- A remote delete of `/Srv/ab/x` matches remote mount `/Srv/a`; `changeBasePath()` (which adds `/`) then returns the path unchanged and `ArnM::destroyLink("/Srv/ab/x")` destroys a local path outside the mount (post-login, server side).

**Fix:** store both paths with a trailing `/` (as `Arn::changeBasePath()` does). **Verdict:** Confirmed.
**Done:** `addMountPointNL()` stores the local and remote mount paths with a trailing `/` and uses them in the exclusive check; `removeMountPointNL()` normalizes the same way, so `removeMountPoint("/Mnt/a")` and `("/Mnt/a/")` both work. `getLocalRemotePath()` now returns the paths with `/`; its users pass them to `changeBasePath()`, which already adds it.
**Tests:** ArnUtest2 `UtNet2::testMountPointPrefix`: mounts `cli/a` and `cli/ab` are both accepted, `cli/a/sub` refused; `getLocalRemotePath()` of `cli/ab/v` gives the `ab` mount; a remote delete of `srv/ab/v` (outside the mounts) destroys nothing, one of `srv/a/w` destroys `cli/a/w`; remove works with and without trailing `/`. On the old code the `cli/ab` mount is refused.

#### L15 – Persist rm with raw path
[src/ArnPersist.cpp:1118-1124](../../src/ArnPersist.cpp#L1118): the file branch of `sapiRm()` calls `removeFilePersistItem( path)` with the path as received, while `_pathPersistMap` keys are `Arn::convertPath( relPath, EmptyOk)` (the folder branch converts). With a relative path (no leading `/`) the file is removed, but the item stays File type, and its next value change writes the file again.
**Fix:** `removeFilePersistItem( Arn::convertPath( relPath, Arn::NameF::EmptyOk))`. **Verdict:** Confirmed.
**Done:** the file branch of `sapiRm()` uses `Arn::convertPath( relPath, Arn::NameF::EmptyOk)`, the same key as `loadFile()` and the folder branch.
**Tests:** ArnUtest2 `UtPersist::testPersistSapiRmRelPath`: a file persist value (with a second file keeping its folder) is removed by `pv_rm("ut/pstrm/v")` (relative path); a new value after `flush()` must not write the file again. On the old code the file comes back.

#### L16 – Job priority 0
[src/ArnScriptJobs.cpp:396-400](../../src/ArnScriptJobs.cpp#L396): `curPrio -= 100 / startPrio` divides by zero for `addJob( cfg, 0)` (SIGFPE in cooperative mode after the first job switch). Negative priorities also give odd scheduling.
**Fix:** clamp `prio` to at least 1 in `addJob()` and document it. **Verdict:** Confirmed.
**Done:** `addJob()` stores `qMax( 1, prio)`; `addJob()` is documented in `ArnScriptJobs.hpp` (1 is highest, larger values run less often, below 1 is taken as 1).
**Tests:** ArnUtest1 `UtScript::testScriptJobPrioZero`: a cooperative job added with prio 0 runs `jobEnter()` at least 3 times (several job switches). On the old code the test crashes with SIGFPE.

#### L17 – ArnItemJs template constructor
[src/ArnScript.cpp:234-239](../../src/ArnScript.cpp#L234), helper [:417](../../src/ArnScript.cpp#L417): `ArnItem( arnItemFromJsValue( itemTemplate, *this), path, parent)` runs before the QObject base of `this` is constructed. When the JS value is not an ArnItem, `new ArnItem( &defParent)` gives it this unconstructed object as parent (undefined behaviour), and the item is kept as a useless child.
**Fix:** use a function-static non-template `ArnItem` as fallback (the constructor only reads it and logs "Should be template"), no parent needed. **Verdict:** Confirmed.
**Done:** `arnItemFromJsValue()` is now a static helper without the parent argument (also no member call on the unconstructed `this`); for a non `ArnItem` JS value it returns one shared, never deleted, unopened `ArnItem`, which is only read.
**Tests:** ArnUtest1 `UtScript::testScriptTemplateNotItem`: JS `new ArnItem( 5, path)` (twice) logs `CreateError` ("Should be template") and the new item has no children. On the old code it crashes with SIGSEGV.

### Suggested order (Review 2)
1. **M15, M16, L10, M19, L11, L15, L16**: one-line fixes.
2. **H8**: pre-login input, small local fix in ArnServerRemote.
3. **M14, M17, M18, L12, L13, L14, L17**: small, local changes; add tests (closed/reopened item in another thread, discover add after resolve).
4. **H9**: documented only (no code change).

---

## Review 3 – 2026-11-28 (commit eb63e50)

Reviewed commit: `eb63e50` (branch `fix2026`) · Review date: 2026-11-28
Scope: all of `src/` again, except third-party `src/mDNS/`. Items already covered by Review 1 or 2 are not repeated.
Found by reading the code, **not yet reproduced** by tests. **Verdict** per item: *Confirmed* = the code path is clear, *Plausible* = depends on timing, usage or intent.
Same constraint as above: fixes must work with Qt 4, 5 and 6.

### Checklist (Review 3)

#### Medium
- [x] **M20** A client with Write but no Read privilege can read any value and list children through `sync` (and monitor) – [src/ArnSync.cpp:1439](../../src/ArnSync.cpp#L1439)
- [x] **M21** ArnRpc named-arg call: a missing parameter of an unregistered type is passed as a null pointer, giving a remote crash – [src/ArnRpc.cpp:986](../../src/ArnRpc.cpp#L986)
- [x] **M22** With ignoreSameValue, `setValue(int)` on a Real value is dropped when it equals the truncated value (3 on 3.7) – [src/ArnBasicItem.cpp:937](../../src/ArnBasicItem.cpp#L937)
- [x] **M23** Preemptive ArnScriptJobs: job threads are never stopped or deleted and keep using the deleted watchdog thread – [src/ArnScriptJobs.cpp:378](../../src/ArnScriptJobs.cpp#L378)

#### Low
- [x] **L18** `ArnMonitor::start()` reads an uninitialized `isNew` when the net item can't be created – [src/ArnMonitor.cpp:161](../../src/ArnMonitor.cpp#L161)
- [x] **L19** Client runs PBKDF2 with unbounded server-given rounds on a security version 1 login (client hang) – [src/ArnSync.cpp:1356](../../src/ArnSync.cpp#L1356)
- [x] **L20** `ArnClient::makeItemList()` loops up to the largest `item<N>` number in the server's `Rls` reply – [src/ArnClient.cpp:1241](../../src/ArnClient.cpp#L1241)
- [x] **L21** Threaded pipe: `changed(int)` / `changed(bool)` give 0 / false for a real value – [src/ArnItem.cpp:475](../../src/ArnItem.cpp#L475)
- [x] **L22** `ArnRpc::setPipe()` leaves the old pipe connected until `deleteLater`: its calls still run, and its destroy closes the new pipe – [src/ArnRpc.cpp:266](../../src/ArnRpc.cpp#L266)
- [x] **L23** `ArnSapi::open()` called again connects the sender signals again, so every call is sent twice – [src/ArnSapi.cpp:81](../../src/ArnSapi.cpp#L81)
- [x] **L24** `ArnMonitorQml` with a QML root path: deleted children stay in the found list, delete and mode signals give unconverted paths – [src/ArnMonitor.cpp:382](../../src/ArnMonitor.cpp#L382)
- [x] **L25** `ArnDepend::startMonitor()` with no dependencies never emits `completed()` – [src/ArnDepend.cpp:237](../../src/ArnDepend.cpp#L237)
- [x] **L26** ZeroConf browser drops a service that goes away on one interface but is still on another – [src/ArnZeroConf.cpp:1031](../../src/ArnZeroConf.cpp#L1031)
- [x] **L27** Persist `pv_touch` on an item without a file replaces its live value with the empty file content – [src/ArnPersist.cpp:1153](../../src/ArnPersist.cpp#L1153)
- [x] **L28** `~ArnClient` emits `connectionStatusChanged()` / `tcpDisConnected()` while its private data is being deleted – [src/ArnClient.cpp:149](../../src/ArnClient.cpp#L149)
- [x] **L29** `ArnZeroConfRegister`: a registration error reported by the callback leaves the service ref and notifier allocated – [src/ArnZeroConf.cpp:521](../../src/ArnZeroConf.cpp#L521)

#### Nits
- [x] **N1** `XStringMap` copy constructor and `operator=` don't copy the options – [src/ArnXStringMap.cpp:60](../../src/ArnXStringMap.cpp#L60)
- [x] **N2** `$heartbeat off` is also handled as a received heartbeat (missing `else`) – [src/ArnRpc.cpp:1241](../../src/ArnRpc.cpp#L1241)
- [x] **N3** `ArnServer::start()` called again connects `newConnection()` once more – [src/ArnServer.cpp:296](../../src/ArnServer.cpp#L296)
- [x] **N4** `ArnPipe( ArnPipePrivate&, ...)` constructor doesn't call `init()`, so no pipe mode – [src/ArnPipe.cpp:73](../../src/ArnPipe.cpp#L73)
- [x] **N5** With `Arn::debugRPC`, `pipeInput()` and `destroyPipe()` dereference a possibly null `_pipe` – [src/ArnRpc.cpp:677](../../src/ArnRpc.cpp#L677)

### Details (Review 3)

#### M20 – Write-only privilege reads values through sync
**Where:** [src/ArnSync.cpp:1439](../../src/ArnSync.cpp#L1439) (`doCommandSync`), value sent at [:1472-1477](../../src/ArnSync.cpp#L1472), monitor at [:1462](../../src/ArnSync.cpp#L1462) and [:2129](../../src/ArnSync.cpp#L2129), later updates in `addToFluxQue()` [:2295](../../src/ArnSync.cpp#L2295)
**Problem:** `get` and `ls` require `Allow::Read` (or a free path), but `sync` only requires `isAny( ReadWrite)`. After a sync the server sends the current value, every later change, and for a monitor (`smode=mon` or a `MonitorStart` event) the names of all children. The server side flux path only checks `_remoteAllow` (what the client allows), never the session's own `Read` right.
**Impact:** an account added with `Arn::Allow::Write` (without `Read`) can read any object and walk the whole tree. Post-login, so only an authorized peer, but it defeats a write-only account.
**Fix:** keep `sync` allowed for Write (needed to write), but on the server don't queue value flux, mode or monitor events to a session without `Read` unless the path is free. Or refuse `sync` with `smode=mon` without Read. Add a test with a Write-only user.
**Verdict:** Confirmed (code path). Check first that write-only accounts are meant to be blind; if Write is defined as including read, document it instead.
**Done:** decided that Write implies Read. `ArnSyncLogin::addAccess()` adds Read to an entry with Write, so `get`, `ls`, monitor and `getAllow()` are consistent with sync. Documented at `Arn::Allow::Write` and `ArnServer::addAccess()`.

#### M21 – Null default argument for an unregistered parameter type
**Where:** [src/ArnRpc.cpp:986-997](../../src/ArnRpc.cpp#L986) (`argLogic`), [:1178-1180](../../src/ArnRpc.cpp#L1178) (`importArgData`), [:767](../../src/ArnRpc.cpp#L767), `Arn::metaTypeCreate()` [src/ArnInc/ArnCompat.hpp:139](../../src/ArnInc/ArnCompat.hpp#L139)
**Problem:** in a named-argument call, a method parameter the caller didn't give gets a default value from `Arn::metaTypeCreate( Arn::metaTypeId( parType))`. For a type that is not a registered metatype (a plain enum, a custom struct), the id is 0 and `create()` returns null. The null pointer is passed with `dataAsArg` as the `QGenericArgument` data. `invokeMethod()` is a direct call (same thread), and the moc code dereferences `_a[n]`.
**Impact:** remote crash (null dereference) of the provider. Example: provider slot `pv_set(int value, Mode mode)` with `Mode` an unregistered enum. The peer sends `set value=5`. Needs Write on the RPC pipe (post-login) and such a slot, which works locally, so it can go unnoticed.
**Fix:** in `argLogic()`, if `aiSlot.typeId == 0` or `aiSlot.data == arnNullptr`, log `RpcReceiveError` ("Type unknown for default arg") and return false.
**Verdict:** Confirmed (code path).
**Done:** `argLogic()` refuses the call with `RpcReceiveError` ("Can't make default arg") when the default value can't be created (unknown type id or no default constructor); `isDataAlloc` is only set for created data.

#### M22 – ignoreSameValue compares through a lossy conversion
**Where:** [src/ArnBasicItem.cpp:932-941](../../src/ArnBasicItem.cpp#L932), conversion in [src/ArnLink.cpp:128-129](../../src/ArnLink.cpp#L128); same pattern for `setValue(bool)` [:987](../../src/ArnBasicItem.cpp#L987) and `setBits()` [:1129](../../src/ArnBasicItem.cpp#L1129)
**Problem:** the "same value" check converts the current value to the new value's type: `value == holderLink->toInt( &isOk) && isOk`. For a Real link, `needInt()` truncates (`int(3.7)` = 3) and reports `isOk = true`.
**Impact:** with ignoreSameValue on (`ArnM::setDefaultIgnoreSameValue(true)`, `setIgnoreSameValue(true)`), `setValue(3)` on a link holding 3.7 is ignored. The value stays 3.7 and no update is sent. A String value with leading space (" 3") is also seen as equal to 3.
**Fix:** treat it as same only when the stored type matches (`holderLink->type() == Arn::DataType::Int` for `setValue(int)`), or compare in the stored type (e.g. `toReal() == value` for a Real link). Apply the same to bool and setBits.
**Verdict:** Confirmed.
**Done:** new helper `isSameIntValue()` compares in the stored type (Int exact, Real as real, others as text), used by `setValue(int)`, `setValue(bool)` (an Int link keeps the non zero is true compare) and `setBits()`.

#### M23 – Preemptive job threads are never stopped
**Where:** [src/ArnScriptJobs.cpp:374-381](../../src/ArnScriptJobs.cpp#L374), [:47-52](../../src/ArnScriptJobs.cpp#L47), `ArnScriptJobSingle::newScriptJob()` [:88-107](../../src/ArnScriptJobs.cpp#L88)
**Problem:** `doPreemtiveStartNow()` creates one `ArnScriptJobThread` per job with no parent. Nothing stops or deletes them, and `ArnScriptJobs` has no destructor. `~ArnScriptJobThread()` only calls `wait()` on a thread running `exec()`, so deleting one would hang (the same bug dfb2427 fixed for the watchdog thread).
**Impact:** deleting a started preemptive `ArnScriptJobs` deletes its child `_watchdogThread`, but the job threads keep running. A later script change in one of them calls `_watchdogThread->removeWatchdog()`/`addWatchdog()` on freed memory. At application exit the threads are still running. Leak in any case.
**Fix:** add `~ArnScriptJobs()`: for each slot with a thread, `quit()`, `wait()`, `delete`. Also call `quit()` in `~ArnScriptJobThread()` before `wait()`, as in the watchdog thread.
**Verdict:** Plausible (needs deleting a preemptive `ArnScriptJobs` before exit).
**Done:** new `~ArnScriptJobs()` stops and deletes the job threads before the children. While it waits, it serves the queued calls to `ArnM` (a script `arn.setIntNum()` by path waits for the main thread, so a plain `wait()` deadlocked). `~ArnScriptJobThread()` calls `quit()` before `wait()`, and `~ArnScriptJobSingle()` removes its job's watchdog from the watchdog thread (it was left with a pointer to the deleted JS engine). Not covered: a preemptive script stuck in an endless loop with watchdog 0 blocks the `wait()`.

#### L18 – Uninitialized `isNew` in ArnMonitor
[src/ArnMonitor.cpp:161-165](../../src/ArnMonitor.cpp#L161): `bool isNew;` is only written by `ArnSync::newNetItem()` on success ([src/ArnSync.cpp:450-465](../../src/ArnSync.cpp#L450)). When the client has no Read/Write right and the path isn't free, or the open fails, it returns null without touching `isNew`. Then `if (isNew)` reads an uninitialized value (UB) and sends `MonitorStart` or `MonitorReStart` at random, for a monitor with no net item.
**Fix:** `bool isNew = false;` and check the returned pointer (log, and return false or stay a local-only monitor). **Verdict:** Confirmed.
**Done:** `isNew` initialized, and when `newNetItem()` returns null `start()` closes and returns false (the error is already logged).

#### L19 – Unbounded login key rounds on security version 1
[src/ArnSync.cpp:1258-1262](../../src/ArnSync.cpp#L1258), [:1356-1357](../../src/ArnSync.cpp#L1356): the client takes `rounds` from login seq 1 when present, and only range checks it (`isRoundsOk`) when `_useSecurityVer >= 2`. In seq 3 it calls `ensureLoginKeyV2()` whenever the reply has `passCh`, also on version 1. A fake server, or a MITM on a version 1 connection, sends `rounds=2000000000` plus `passCh`, and the client's main thread runs 2·10⁹ HMACs (minutes to hours, frozen).
**Fix:** only take/use `rounds` when `_useSecurityVer >= 2`, or always bound it to `[_loginKeyRoundsMin, Arn::loginKeyRoundsMax]` before `ensureLoginKeyV2()`. With version 1 and `passCh`, return Attack before computing. **Verdict:** Confirmed (malicious server or MITM).
**Done:** login seq 1 takes `rounds` only for security version 2, otherwise the default is used (a version 1 server never sends it), so a forged `passCh` costs only a default key.

#### L20 – Item list size from the server
[src/ArnClient.cpp:1238-1247](../../src/ArnClient.cpp#L1238): `n = xsMap.maxEnumOf("item")` comes from the server's `Rls` reply. One entry `item2000000000=x` makes the client loop 2·10⁹ times, each with an O(size) `valueString()` lookup, building a huge list.
**Fix:** collect only the entries present (iterate over the map, or cap `n` by `xsMap.size()`). **Verdict:** Confirmed (malicious server).
**Done:** `n` is capped by `xsMap.size()` (a valid reply has item1..itemN, N below the size), so the loop is bounded by the received data.

#### L21 – Threaded pipe numeric signals for a real value
[src/ArnItem.cpp:470-486](../../src/ArnItem.cpp#L470): for a threaded pipe the value arrives as text and `changed(int)` uses `value->toInt()`, `changed(bool)` `value->toInt() != 0`. For "3.7" `QByteArray::toInt()` fails, so they give 0 / false. The non-threaded path (`doItemUpdate()`) gives 3 / true through `ArnLink::toInt()`. The same pipe behaves differently depending on threading.
**Fix:** fall back to `int( value->toDouble())` when `toInt()` fails (same in `changed(bool)`). **Verdict:** Confirmed.
**Done:** wider than the threaded pipe: a value from the net is stored as text, so a real 3.7 gave `toInt()` 0 and `toBool()` false on the peer (local text too). New general `Arn::textToInt()` (QByteArray and QString, in `Arn.hpp`) tries `toInt()` first and then real text, truncated as for a Real link and clamped to the int range; integer text never goes via double. Used by `ArnLink::needInt()` (String, ByteArray, Variant) and the threaded pipe signals. Also new `Arn::realToInt()` (truncated, clamped, NaN gives 0 and not ok), used by `textToInt()` and for a Real link in `needInt()`, which was a plain `int()` cast (UB out of range or NaN).

#### L22 – Old RPC pipe stays connected after `setPipe()`
[src/ArnRpc.cpp:262-278](../../src/ArnRpc.cpp#L262), [`destroyPipe()` :1425](../../src/ArnRpc.cpp#L1425): `setPipe()` (also from `open()`) only calls `deleteLater()` on the old pipe. Until the event loop deletes it, the old pipe is still open and connected:
- Data arriving on the old pipe is queued to `pipeInput()` and executed as RPC calls. Replies go to the new pipe.
- If the old link is destroyed in that window, its `arnLinkDestroyed()` runs `destroyPipe()`, which emits `pipeClosed()` and closes the **new** pipe.

**Fix:** `disconnect( d->_pipe, 0, this, 0)` and `close()` the old pipe before `deleteLater()`. In `destroyPipe()`, ignore a sender that is not `d->_pipe`. **Verdict:** Plausible (reopen while traffic or destroy is in progress).
**Done:** `setPipe()` disconnects and closes the old pipe before `deleteLater()`; `pipeInput()` and `destroyPipe()` ignore a sender that is not the current pipe (an already queued `changed()` is still delivered by Qt). The `destroyPipe()` debug line of N5 is guarded too.

#### L23 – ArnSapi reopen duplicates sender signals
[src/ArnSapi.cpp:66-86](../../src/ArnSapi.cpp#L66), [src/ArnRpc.cpp:429-465](../../src/ArnRpc.cpp#L429): every `ArnSapi::open()` calls `addSenderSignals( this, _sendPrefix)`, which adds a new `ArnDynamicSignals` slot and connection per signal. Nothing is removed. After a second `open()` (e.g. to reconnect to another pipe after `pipeClosed()`), each `rq_`/`pv_` signal sends the RPC call twice, three times after a third open, and so on.
**Fix:** add the sender signals only once (flag in `ArnSapiPrivate`), or clear the `ArnDynamicSignals` table and connections before adding. **Verdict:** Confirmed.
**Done:** new `ArnRpc::clearSenderSignals()` (a new `ArnDynamicSignals`, the old one with its connections deleted), called before `addSenderSignals()` in `ArnSapi::open()` and in the QML RPC path change (`ArnQml.cpp`), so a changed send prefix is also handled.

#### L24 – ArnMonitorQml path conversion
[src/ArnMonitor.cpp:346-349](../../src/ArnMonitor.cpp#L346), [:378-387](../../src/ArnMonitor.cpp#L378), [:351](../../src/ArnMonitor.cpp#L351), [:370-374](../../src/ArnMonitor.cpp#L370), override [src/ArnQml.cpp:371-380](../../src/ArnQml.cpp#L371): `_foundChilds` holds real tree paths, but `foundChildDeleted()` searches `inPathConvert( path)` of an already real path. With `ArnQml::setArnRootPath("/Sys/Qml/x/")`, that becomes `/Sys/Qml/x/Sys/Qml/x/...` and is never found, so a deleted and re-created child doesn't get `arnChildFound` again. Also `arnChildDeleted`, `arnItemDeleted`, `arnChildModeChanged` and `arnItemModeChanged` emit real paths, while `arnChildFound` / `arnItemCreated` emit `outPathConvert()` paths.
**Fix:** `indexOf( path)` in `foundChildDeleted()`, and `outPathConvert()` on the delete and mode signals. With the default root `/` nothing changes. **Verdict:** Confirmed (QML with a root path other than `/`).
**Done:** the internal delete removes the real child path from `_foundChilds` directly; the public `foundChildDeleted()` keeps `inPathConvert()`, as a manual call gives the path from `arnChildFound` (converted). The delete and mode signals now emit `outPathConvert()` paths.

#### L25 – ArnDepend without dependencies
[src/ArnDepend.cpp:237-249](../../src/ArnDepend.cpp#L237): `startMonitor()` only reaches `completed()` through `deleteSlot()` of the last slot. With an empty `_depTab` (e.g. dependencies added conditionally) it never emits `completed()`.
**Fix:** if `_depTab` is empty, emit `completed()` (queued) and return. **Verdict:** Confirmed.
**Done:** with no dependencies `startMonitor()` emits `completed()` queued (as for ok dependencies) and stays not started.

#### L26 – Browse remove on one interface
[src/ArnZeroConf.cpp:1017-1049](../../src/ArnZeroConf.cpp#L1017): the browse callback ignores `iface`. dns_sd reports a service once per interface (and protocol). The second add is ignored, but the first remove (e.g. one interface goes down, or IPv6 goes away) emits `serviceRemoved()`, while the service is still reachable on the other interface. `ArnDiscoverBrowser` then drops it.
**Fix:** count adds per service name (or keep a set of interfaces) and remove only when the count reaches 0. **Verdict:** Plausible (multi-homed hosts).
**Done:** the browse logic moved to `ArnZeroConfBrowser::serviceUpdate()`, which counts adds per service name (an interface can also be reported per protocol, so `iface` alone isn't enough) and removes the service when the count reaches 0. Test via `UtPeek::zeroConfBrowseUpdate()` (ArnUtest3).

#### L27 – Persist touch overwrites the live value
[src/ArnPersist.cpp:1130-1156](../../src/ArnPersist.cpp#L1130), [`loadFile()` :989-990](../../src/ArnPersist.cpp#L989): `sapiTouch()` creates an empty file if missing, then `loadFile()` sets the item to the file content with `SameValue::Accept`. For an object that already has a value but no file (e.g. a DB-persisted or plain value), the value becomes empty, and the empty value is what gets saved.
**Fix (if touch means "make file persistent"):** when the file was just created, write the current value (`item->toByteArray()`) to it instead of loading the empty content. Document `pv_touch`. **Verdict:** Plausible (intent not documented).
**Done:** intent from the only caller, ArnBrowser "Persist select = File" (it even re-imports the value 300 ms later as a workaround): make the object file persistent and keep its value. A new file now gets the current value before it's loaded; an existing file is loaded as before. `pv_touch` documented.

#### L28 – Signals from a destroyed ArnClient
[src/ArnClient.cpp:269-284](../../src/ArnClient.cpp#L269), [:147-153](../../src/ArnClient.cpp#L147), [:975-992](../../src/ArnClient.cpp#L975): `~ArnClient` runs `delete d_ptr`, and `~ArnClientPrivate` deletes a connected socket first. The socket emits `disconnected()`, so `doTcpDisconnected()` runs and emits `connectionStatusChanged( Disconnected)` and `tcpDisConnected()` to the application from inside the destructor. A slot that uses the client (e.g. `isEncrypted()`, `connectStatus()`) touches the socket and private data while they are being deleted. `reConnectArn()` is already blocked by `_isClosed` (L9).
**Fix:** in `~ArnClient`, `disconnect( d->_socket, 0, this, 0)` (or `blockSignals(true)`) before `delete d_ptr`, or `abort()` the socket while the object is still intact. **Verdict:** Plausible (app slot on the status signals while deleting a connected client).
**Done:** `~ArnClient` disconnects the socket and the ArnSync from itself before `delete d_ptr` (not `blockSignals()`, that would also block `destroyed()`).

#### L29 – ZeroConf register error after start
[src/ArnZeroConf.cpp:504-525](../../src/ArnZeroConf.cpp#L504), [:418-421](../../src/ArnZeroConf.cpp#L418), [:487-501](../../src/ArnZeroConf.cpp#L487): after a successful `DNSServiceRegister()` the state is Registering with `_sdRef` and `_notifier`. If the callback then reports an error (e.g. name conflict with `noAutoRename`), it only sets the state to None. `releaseService()` and the destructor skip the release for state None, so the service ref and the socket notifier leak. A new `registerService()` overwrites `_sdRef` and creates a second notifier.
**Fix:** in the error branch of the callback, release (`delete _notifier`, `DNSServiceRefDeallocate`), or let `releaseService()` check `_sdRef` instead of the state. **Verdict:** Confirmed.
**Done:** the callback error branch is now `ArnZeroConfRegister::registerFailed()`, which releases the notifier and service ref before emitting `registrationError()`; `releaseService()` also clears `_sdRef`. Avahi refuses no-auto-rename already at start (error -65544), so the test drives the error via `UtPeek::zeroConfRegisterFailed()` (ArnUtest3).

#### Nits
- **N1** [src/ArnXStringMap.cpp:60-94](../../src/ArnXStringMap.cpp#L60): the copy constructor and `operator=` copy keys, values and size, but not `_options` (Frame, NullTilde, RepeatLen, AnyKey). A copy then encodes with default options. Copy `_options` too. (Also `_hasBinCode` is uninitialized in a copy, but it is set before use.) **Done:** both copy `_options` and `_hasBinCode`.
- **N2** [src/ArnRpc.cpp:1237-1255](../../src/ArnRpc.cpp#L1237): `if (time == "off") {...}` is followed by `if (time == "off1")` instead of `else if`, so `off` ends in the final `else` and emits `heartBeatReceived()` (and may set heartbeat ok). **Done:** `else if`.
- **N3** [src/ArnServer.cpp:293-297](../../src/ArnServer.cpp#L293): each successful `start()` connects `newConnection()` again. After a stop/start, each connection runs `tcpConnection()` twice and the second logs "Server socket is null". Use `Qt::UniqueConnection` or connect in the constructor. **Done:** there is no stop, and a second `start()` failed in `listen()` with a misleading "Failed start" log. Now `start()` when already started logs `AlreadyOpen` and returns, so `newConnection()` is connected once; documented (one start per server, a failed start can be retried).
- **N4** [src/ArnPipe.cpp:73-76](../../src/ArnPipe.cpp#L73): the protected `ArnPipe( ArnPipePrivate&, QObject*)` constructor doesn't call `init()`, so a derived pipe is not in pipe mode. No user today. **Done:** it calls `init()` like the other constructors.
- **N5** [src/ArnRpc.cpp:677](../../src/ArnRpc.cpp#L677), [:1429](../../src/ArnRpc.cpp#L1429): the `Arn::debugRPC` lines use `d->_pipe->path()`. `pipeInput()` is a queued slot and can run after the pipe is gone (null `_pipe`). Debug builds only. **Done:** both debug lines guard a null `_pipe` (`destroyPipe()` in L22).

### Suggested order (Review 3)
1. **M21, L18, L19, L20**: small guards, remote or UB; add tests (named-arg call with unregistered type, fake server rounds and `Rls`).
2. **M20**: done, Write implies Read.
3. **M22, L21**: value conversion fixes, with item tests.
4. **M23, L22, L23, L28, L29**: lifetime and connection cleanup.
5. **L24, L25, L26, L27** and the nits.

All Review 3 items are done.

---

## Review 4 – 2026-11-28 (commit 98a069d)

Reviewed commit: `98a069d` (branch `fix2026`) · Review date: 2026-11-28
Scope: all of `src/` again, except third-party `src/mDNS/`. Items already covered by Review 1, 2 or 3 are not repeated. Code added by the Review 1–3 fixes was read with extra care.
Found by reading the code, **not yet reproduced** by tests. **Verdict** per item: *Confirmed* = the code path is clear, *Plausible* = depends on timing, usage or intent.
Each item says whether the input comes before login or after login (authorized peer, see the trust model).
Same constraint as above: fixes must work with Qt 4, 5 and 6.

### Checklist (Review 4)

#### High
- [x] **H10** A folder named with a trailing `!` (e.g. `/x!/`) becomes a provider without a twin: `ref()` / `deref()` dereference a null value link (crash) – [src/ArnLink.cpp:69](../../src/ArnLink.cpp#L69) – fixed

#### Medium
- [x] **M24** `ArnClient` reconnect re-enters itself when a connected socket is aborted: with auto connect the connection is torn down and remade every retry time, with a host list the wrong host is used – [src/ArnClient.cpp:1193](../../src/ArnClient.cpp#L1193) – fixed

#### Low
- [x] **L30** Host list: the queued `doTcpError(int)` acts on the next connection attempt, emits a stale error and skips a host – [src/ArnClient.cpp:945](../../src/ArnClient.cpp#L945) – fixed
- [x] **L31** Two local `ArnMonitor`s on the same path each emit `arnItemCreated` and the mode signals twice – [src/ArnMonitor.cpp:191](../../src/ArnMonitor.cpp#L191) – fixed
- [x] **L32** Persist `rm` of a file-persisted object with Save mode (or mandatory) leaves a DataBase item with `storeId` 0, its value is never saved – [src/ArnPersist.cpp:354](../../src/ArnPersist.cpp#L354) – fixed
- [x] **L33** Pipe or BiDir mode on a folder (e.g. the remote `mode` command) gives the folder a twin leaf `<name>!`: writes to it are dropped, the leaf count is wrong – [src/ArnM.cpp:760](../../src/ArnM.cpp#L760) – fixed

#### Nits
- [x] **N6** XStringMap key ending in `|` is parsed as a frame, the whole record is dropped – [src/ArnXStringMap.cpp:779](../../src/ArnXStringMap.cpp#L779) – fixed
- [x] **N7** `Q_ASSERT` after `metaTypeCreate()` for a type that can't be created: remote data trips it in debug builds – [src/ArnBasicItem.cpp:631](../../src/ArnBasicItem.cpp#L631) – fixed
- [x] **N8** Threaded `ArnItemValve` uses `toInt()` on real text ("2.5" is false), missed by L21 – [src/ArnItemValve.cpp:119](../../src/ArnItemValve.cpp#L119) – fixed
- [x] **N9** `QmlMFileIO::write()` / `writeBytes()` report success when the write fails – [src/ArnQmlMSystem.cpp:96](../../src/ArnQmlMSystem.cpp#L96) – fixed

### Details (Review 4)

#### H10 – Folder with a trailing `!` crashes on reference
**Where:** [src/ArnLink.cpp:69](../../src/ArnLink.cpp#L69) (`_isProvider = name_.endsWith('!')`, also for folders), `valueLink()` [:1074-1079](../../src/ArnLink.cpp#L1074), `ref()` [:1154](../../src/ArnLink.cpp#L1154) (same in `deref()`, `refCount()`, `setRefCount()`, `decZeroRefs()`, `isLastZeroRef()`); `ArnM::linkMain()` [src/ArnM.cpp:697](../../src/ArnM.cpp#L697), `destroyLinkMain()` [:956](../../src/ArnM.cpp#L956), `getRawLink()` [:839](../../src/ArnM.cpp#L839) (only refuses `!!`)
**Problem:** a twin is only made for a leaf provider (`linkMain()` skips folders), but the `ArnLink` constructor marks a folder named `x!` as provider too. `valueLink()` returns `_twin` for a provider, which is null here, and every reference count function then reads `vLink->_mutex`.
**Impact:** null dereference (crash) on any reference to the folder itself:
- Local: `ArnItem item; item.open("/x!/")`, `ArnM::items("/x!/")`, `ArnM::isFolder("/x!/")`. An intermediate folder (`/x!/y`) is created without error, so the crash comes later.
- Destroying the folder, or any of its parents (also `/`), crashes in `destroyLinkMain()` (`link->ref()`).
- Remote, after login: `set path=/x!/y` (Write + Create) creates the folder, then `ls path=/x!/` ([src/ArnSync.cpp:1754](../../src/ArnSync.cpp#L1754), Read only) or `sync path=/x!/` crashes the server. Once the folder exists, any Read user can trigger it.
**Fix:** `_isProvider = !_isFolder && name_.endsWith('!')`, so a folder is never a provider (a folder can't have a twin, see `Arn::twinPath()`). Optionally also refuse folder names ending with `!` in `getRawLink()`. Add a test (open, ls and destroy of `/x!/`).
**Verdict:** Confirmed (code path).
**Done:** the `ArnLink` constructor sets `_isProvider` only for a leaf, so a folder `x!` is a plain folder (its `valueLink()` is itself). Such folder names are not refused, so existing trees (persist files, peers) still load. Test `FtArnM::testProviderFolder` (ArnFTest1, helper mode `providerFolder`): open, `isProvider()`, `isFolder()`, `items()` and destroy of `/ft/pf/x!/`; before the fix the helper crashed.

#### M24 – Re-entrant reconnect in ArnClient
**Where:** `doConnectArnLogic()` [src/ArnClient.cpp:1193](../../src/ArnClient.cpp#L1193), `doTcpDisconnected()` [:978-995](../../src/ArnClient.cpp#L978), `reConnectArn()` [:1007-1023](../../src/ArnClient.cpp#L1007), `doTcpConnected()` [:1035](../../src/ArnClient.cpp#L1035); trigger in [src/ArnDiscoverConnect.cpp:355](../../src/ArnDiscoverConnect.cpp#L355)
**Problem:** `doConnectArnLogic()` calls `_socket->abort()`. On a connected (or negotiating) socket this emits `disconnected()` synchronously, so `doTcpDisconnected()` runs inside the connect: the state is still Connected, so it emits Disconnected and calls `reConnectArn()`:
- Single host: with auto connect it starts `_connectTimer`. Nothing stops this timer, not even `doTcpConnected()`. When it fires, `onConnectWaitDone()` → `doConnectArnLogic()` aborts the new good connection, which starts the timer again. The client reconnects every `retryTime` seconds, forever.
- Host list: it runs a nested `doConnectArnLogic()`, which connects to the next host (`_nextHost` + 1). The outer call then does `connectToHost()` for its own host, which Qt ignores (already connecting), but sets `_curConnectAP` and `_curPrio` to that host. With one host the nested call reports TriedAll and starts the timer, as in the single host case.

The same timer loop happens when the application connects while a retry timer is still pending.
**Impact:** endless reconnect cycle (all synced items are re-synced each time), or a connection to a lower priority host reported as another. Triggers: `connectToArn()` / `connectToArnList()` on a connected client, and the ArnDiscoverConnector "Request = Start_connect" value (`doClientConnectRequest()`), which is meant to be used while connected. Local API use, no remote input.
**Fix:** in `doConnectArnLogic()`, stop `_connectTimer` and suppress the reconnect for the own abort (a flag checked in `doTcpDisconnected()` / `reConnectArn()`, or set `_connectStat` to Connecting before `abort()` and emit Disconnected explicitly). Also stop `_connectTimer` in `doTcpConnected()`. Add a test: auto connect, connect, call `connectToArn()` again, check that the connection stays up for more than `retryTime`.
**Verdict:** Confirmed (code path).
**Done:** `doConnectArnLogic()` stops `_connectTimer` and marks its own `abort()` (`_isOwnAbort`), so `reConnectArn()` ignores the disconnect of the replaced connection (Disconnected and `tcpDisConnected()` are still emitted for it). `doTcpConnected()` also stops `_connectTimer`. Test `UtNet2::testReconnectWhileConnected` (ArnUtest2): single host with auto connect (before the fix 4 sessions instead of 2 within 2.5 s) and a host list with 2 servers (before the fix the client never got back to Connected).

#### L30 – Stale socket error in host list mode
[src/ArnClient.cpp:939-975](../../src/ArnClient.cpp#L939): when the server closes, Qt emits `errorOccurred(RemoteHostClosedError)` before `disconnected()`. `doTcpError()` only queues `doTcpError(int)`. Then `doTcpDisconnected()` runs, and in list mode its `reConnectArn()` starts the next host (state Connecting). The queued call then sees Connecting (not Disconnected), sets Error, emits `tcpError()` with the old error text and `connectionStatusChanged(Error)`, and its `reConnectArn()` aborts the attempt just started and moves on, so one host in the list is skipped. Single host mode is not affected (the queued call sees Disconnected).
**Fix:** let the queued error belong to a connect attempt (e.g. a connect sequence number given with the queued call) and drop it when a new attempt has started. Consider together with M24. **Verdict:** Confirmed (code path, list mode with 2 or more hosts).
**Done:** each connect attempt gets a number (`_connectSeq`, counted in `doConnectArnLogic()`), passed with the queued `doTcpError( socketError, connectSeq)` (private slot). The error is still logged, but an error from an older attempt is dropped, so it doesn't touch the new one. Test `UtNet2::testHostListServerClose` (ArnUtest2): with 2 hosts, when server A closes, the client connects to B with prio 2 and no `tcpError()`. Before the fix the stale error emitted `tcpError()` and TriedAll and set the prio to -1 (with 2 hosts the attempt to B went on, with more hosts one was skipped).

#### L31 – Duplicate signals from local monitors
[src/ArnMonitor.cpp:188-205](../../src/ArnMonitor.cpp#L188), [:418](../../src/ArnMonitor.cpp#L418), [:312-315](../../src/ArnMonitor.cpp#L312): a local `ArnMonitor` (no client) creates its own sensor `ArnItemNet( arnNullptr)` on the monitor path, so the session handler is null. Each sensor sends its monitor events to the whole link, and every local monitor accepts events with session handler null. With two local monitors on the same path, each gets ItemCreated and ItemModeChg from both sensors: `arnItemCreated`, `arnItemModeChanged` and `arnChildModeChanged` are emitted twice (found children are deduplicated by `_foundChilds`). Typical with QML (`ArnMonitorQml`) used in more than one view.
**Fix:** give the sensor a unique session handler (e.g. `new ArnItemNet( this)`) and accept only events with `d->_arnClient ? client : this`. **Verdict:** Confirmed (code path).
**Done:** a local monitor uses itself as session id (`monSessionId()` in ArnMonitor.cpp: the client, or the monitor without a client) for its sensor, its own events (`sendArnMonEvent()`, e.g. `reStart()`) and the filter in `customEvent()`. So it only reacts to its own sensor, and `reStart()` doesn't restart the other monitors. Client mode is unchanged. Test `UtMonitor::testTwoMonitorsSamePath` (ArnUtest1): two monitors on the same path, each gets `arnItemCreated` and the mode signals once (before the fix twice).

#### L32 – Persist rm leaves an item without store id
[src/ArnPersist.cpp:354-368](../../src/ArnPersist.cpp#L354), [`setupMandatory()` :336-348](../../src/ArnPersist.cpp#L336), [`doArnUpdate()` :434-441](../../src/ArnPersist.cpp#L434), [`doArnModeChanged()` :392](../../src/ArnPersist.cpp#L392): an object that is file persisted never gets a DB row; `doArnModeChanged()` returns early when Save mode is set on it (already in `_itemPersistMap`). When `pv_rm` removes the file, `removeFilePersistItem()` turns the item into a DataBase item and calls `setupMandatory()`. With Save mode the item is kept, with mandatory it is returned as is (the path is still in `_pathPersistMap`, so no Save mode is added); in both cases `storeId` is 0. Each later change logs "Can't get persist storeId for doArnUpdate" and the value is not saved, although the object is in Save mode. Remote input after login (persist SAPI), or local use.
**Fix:** in `removeFilePersistItem()`, for an item kept in the map, do the DB setup as in `doArnModeChanged()` (get the row with `getDbValue()` or `insertDbValue()` the current value, then `setStoreId()`), and remove the path from `_pathPersistMap` before `setupMandatory()`. **Verdict:** Plausible (needs Save mode or mandatory on a file persisted object).
**Done:** it is normal use: ArnBrowser "Persist select = DB" on a file persisted object does `addMode(Save)` and then `pv_rm` (so Confirmed). `removeFilePersistItem()` removes the path from `_pathPersistMap`. An item that is neither mandatory nor in Save mode is deleted as before. Otherwise the new `storeDbValue()` writes the current value to the database (it updates an existing row with the live value, or inserts a new one) and sets the store id. A mandatory item then gets its path map and Save mode back through `setupMandatory()`. Test `UtPersist::testPersistSapiFileToDb` (ArnUtest2): before the fix it got "Can't get persist storeId" and no DB row.

#### L33 – Twin link for a folder
**Where:** `ArnSync::doCommandMode()` [src/ArnSync.cpp:1506](../../src/ArnSync.cpp#L1506) → `ArnItemNet::setModeString()` [src/ArnItemNet.cpp:171](../../src/ArnItemNet.cpp#L171) → `ArnBasicItem::addMode()` / `setPipeMode()` [src/ArnBasicItem.cpp:353](../../src/ArnBasicItem.cpp#L353) / `setBiDirMode()` [:326](../../src/ArnBasicItem.cpp#L326) → `ArnM::addTwin()` / `addTwinMain()` [src/ArnM.cpp:737](../../src/ArnM.cpp#L737), [:760](../../src/ArnM.cpp#L760); `Arn::twinPath()` [src/Arn.cpp:197](../../src/Arn.cpp#L197)
**Problem:** nothing refuses a folder. `addTwinMain()` creates a leaf named by `twinName()` (`a!` for the folder `a/`) and cross links it as the folder's twin. `setupEnd()` gets `twinPath()` of a folder path, which is the folder path itself, so the create event names the folder. `setPipeMode()` also sets pipe mode on the folder link.
**Impact:** the folder reports BiDir/Pipe mode. The leaf `a!` is a provider whose value link is the folder: a write to `a!` goes to its twin, the folder, and `ArnLink::setValue()` returns there as a folder has no value, so the write is silently dropped. Its references count on the folder. `doZeroRefLink()` [src/ArnM.cpp:976](../../src/ArnM.cpp#L976) counts the deleted folder as a folder only, so `ObjectLeaves` stays one too high. Triggers: the remote `mode` command for a synced folder item (ModeChange privilege, after login), or local `setPipeMode()` / `setBiDirMode()` / `addMode()` on an item opened on a folder.
**Fix:** refuse folders in `ArnM::addTwinMain()` and in the threaded path of `addTwin()` (return null), and skip `_link->setPipeMode(true)` for a folder in `ArnBasicItem::setPipeMode()`. Optionally ignore `mode` for a folder item in `doCommandMode()`. Add a test (pipe mode on a folder item: no `a!` leaf, mode unchanged).
**Verdict:** Confirmed (code path). Found while fixing H10.
**Done:** `ArnM::addTwin()` and `addTwinMain()` return null for a folder, and `ArnBasicItem::setPipeMode()` / `setBiDirMode()` do nothing to a folder link, so all callers (also the remote `mode` command) are covered. The `doCommandMode()` check was not needed. Test `UtItem::testFolderNoTwinMode` (ArnUtest1): pipe, bidir and `addMode(Pipe)` on a folder give no `a!` leaf and no mode, a leaf still gets its twin; before the fix `a!` was created.

#### Nits
- **N6** [src/ArnXStringMap.cpp:779](../../src/ArnXStringMap.cpp#L779), [:704-714](../../src/ArnXStringMap.cpp#L704): `fromXString()` treats `|=` as the start of a framed value. A key that ends with `|` is written unchanged (`k|=v`, also with AnyKey, as `stringCode()` doesn't code `|`), so reading it back fails and `fromXString()` returns false, losing the whole record. Code `|` at the end of a key (e.g. as `^:` coded key), or document that keys must not end with `|`. **Done:** without AnyKey the restriction was already documented (no `|` in a key, see XStringMap.hpp). With AnyKey `toXString()` now escapes a `|` at the end of a coded key as `\|`, and `fromXString()` only starts a frame at a `|` that is not escaped (an even number of `\` before it). Test `UtLocal::testXStringMapAnyKeyPipe` (ArnUtest1); the C2 malformed and fuzz tests still pass.
- **N7** [src/ArnBasicItem.cpp:630-631](../../src/ArnBasicItem.cpp#L630), [src/ArnRpc.cpp:1210-1211](../../src/ArnRpc.cpp#L1210): after `Arn::metaTypeCreate()` there is only a `Q_ASSERT`. For a registered type id that can't be created (e.g. `void`, or a type without default constructor on Qt 6) it returns null. Remote data (VariantBin export code, or `tb<void>` in an RPC call) then trips the assert in a debug build. Release builds fail cleanly in `metaTypeLoad()`. Replace the assert with an error log and return, as M21 did for default args. **Done:** the import and both RPC arg paths (binary and textual) log "Can't create ..." and refuse the data. Test `FtArnM::testNoCreateType` (ArnFTest1, helper mode `noCreateType`, item import and `tb<void>` RPC arg). The helper ArnFTestProc is now built with asserts on (debug), so before the fix it aborted with `ASSERT: "valData"`.
- **N8** [src/ArnItemValve.cpp:119](../../src/ArnItemValve.cpp#L119): when the value comes with the event (a threaded link, e.g. a value from the net in a threaded app), `itemUpdated()` uses `value->toInt() != 0`. For real text "2.5" this gives false, the non-threaded path (`ArnItemB::toBool()`) gives true. Use `Arn::textToInt( *value) != 0` as the L21 fix did in `ArnItem`. **Done:** as suggested. Test `UtLocal::testArnItemValveThreaded` (ArnUtest1, threaded pipe, valve `changed(int)` for "2.5", "0.4" and "3"); before the fix "2.5" gave false.
- **N9** [src/ArnQmlMSystem.cpp:86-100](../../src/ArnQmlMSystem.cpp#L86), [:125-139](../../src/ArnQmlMSystem.cpp#L125): `QmlMFileIO::write()` and `writeBytes()` return true after a failed or short write (disk full, I/O error). Check `QTextStream::status()` / the `write()` size (and `flush()`), as M6 did for persist. **Done:** `write()` flushes and checks the stream status, `writeBytes()` checks the written size and `flush()`, and both check the file error after `close()`. Test `UtQml::testQmlFileIOWriteFail` (ArnUtest1, writes to `/dev/full`, skipped where it doesn't exist).

### Suggested order (Review 4)
1. **H10**: one-line fix; add a test (open, ls and destroy of a folder `/x!/`).
2. **M24, L30**: same reconnect code, fix together; add client reconnect tests (ArnUtest2, a hang shows as a timeout).
3. **L31, L32, L33**: small local fixes, with monitor, persist and folder mode tests.
4. The nits.

Also read without new findings: ArnSync login, info, flux and remote regex code, ArnSyncLogin, ArnServer and ArnServerRemote, ArnItemNet, ArnEvent, ArnBasicItem value set and import, ArnM link and destroy, the ArnRpc receive path, ArnDepend, ArnPipe, the ArnDiscover browser and connector, the ArnZeroConf browse count, `Arn.cpp` helpers.

---

## Review 5 – 2026-11-28 (commit d379a92)

Reviewed commit: `d379a92` (branch `fix2026`) · Review date: 2026-11-28
Scope: the Review 4 fixes, then the areas the earlier reviews covered least: ArnAdaptItem, MQFlags (EnumTxt), ArnScript, ArnScriptJob(s), ArnQml and the QML helpers, ArnDiscover / ArnDiscoverRemote, ArnZeroConf resolve and lookup, the ArnRpc send path, ArnSapi, ArnPipe, ArnItem / ArnItemB, ArnM helpers, Math, ArnCompat, ArnLinkHandle. Third-party `src/mDNS/` was not read. Items already covered by Review 1–4 are not repeated.
Found by reading the code, **not yet reproduced** by tests. **Verdict** per item: *Confirmed* = the code path is clear, *Plausible* = depends on timing, usage or intent.
None of the items needs network input before login. Same constraint as above: fixes must work with Qt 4, 5 and 6.

### Checklist (Review 5)

#### Medium
- [x] **M25** `ArnAdaptItem` on a threaded pipe: the changed callback gets the value with the internal export code byte in front (`\x04` + value) – [src/ArnAdaptItem.cpp:800](../../src/ArnAdaptItem.cpp#L800) – fixed
- [x] **M26** Script jobs: the script top level code and `jobInit()` run with no watchdog, an endless loop there hangs the thread for good – [src/ArnScriptJobs.cpp:477](../../src/ArnScriptJobs.cpp#L477) – fixed

#### Low
- [x] **L34** `EnumTxt::loadBitSet()` always returns false, also for valid input – [src/MQFlags.cpp:680](../../src/MQFlags.cpp#L680) – fixed
- [x] **L35** `EnumTxt::_subEnumMask` is not initialized by the constructors – [src/MQFlags.cpp:63](../../src/MQFlags.cpp#L63) – fixed
- [x] **L36** `EnumTxt` is implicitly copyable: a copy shares `_txtStore` / `_subEnumTab`, double delete – [src/ArnInc/MQFlags.hpp:212](../../src/ArnInc/MQFlags.hpp#L212) – fixed
- [x] **L37** `ArnDiscoverRemote::startUseNewServer()` inverted null check: a second call keeps the old server listening, the new one fails to start – [src/ArnDiscoverRemote.cpp:134](../../src/ArnDiscoverRemote.cpp#L134) – fixed (restart supported)
- [x] **L38** Script job config: the QJSEngine workaround is under `#ifdef ARN_JSENGINE` (always defined), and values are not escaped (`"`, `\`, newline break the job) – [src/ArnScriptJob.cpp:155](../../src/ArnScriptJob.cpp#L155) – fixed
- [ ] **L39** Cooperative script jobs with prio above 100 get step 0: the job starves or runs as often as prio 1, depending on slot order – [src/ArnScriptJobs.cpp:425](../../src/ArnScriptJobs.cpp#L425) – not now
- [x] **L40** QtScript `ArnItem.num` getter/setter dereferences a null item when `this` is not an `ArnItemScr` (e.g. `ArnItem.prototype.num`) – [src/ArnScript.cpp:852](../../src/ArnScript.cpp#L852) – accepted, no change
- [x] **L41** `ArnSapiQml` without a parent (QML root object) gives `addSenderSignals()` a null receiver, crash – [src/ArnQml.cpp:400](../../src/ArnQml.cpp#L400) – accepted, no change
- [x] **L42** `1 << bitPos` with a bit position from text: `B31` and above is undefined behaviour (`B300` is also truncated to 44) – [src/MQFlags.cpp:661](../../src/MQFlags.cpp#L661) – fixed
- [x] **L43** `ArnBasicItem::setAtomicOpProvider()` before open is lost (no link yet), e.g. the QML `atomicOpProvider` property set before `path` – [src/ArnBasicItem.cpp:409](../../src/ArnBasicItem.cpp#L409) – fixed (found by the coverage tests)
- [x] **L44** `XStringMapQml::toMap()` returns a `QMultiMap` as `QVariant`, QML gets no JS object – [src/ArnQml.cpp:453](../../src/ArnQml.cpp#L453) – fixed (found by the coverage tests)
- [x] **L45** `ArnServerRemote` deleted while sessions are connected leaves their `//.sys/Server/Sessions/<addr>/` folders in the Arn tree – [src/ArnServerRemote.cpp:46](../../src/ArnServerRemote.cpp#L46) – fixed (found by the coverage tests)

#### Nits
- [x] **N10** `ArnSapi::open()` calls `addSenderSignals()` before `setMode()`, so `NoDefaultArgs` of this open is not used for the sender signals – [src/ArnSapi.cpp:81](../../src/ArnSapi.cpp#L81) – accepted, no change
- [x] **N11** `ArnNetworkAccessManager`: a non GET request on `arn:` never finishes (no error, no `finished()`) – [src/ArnQml.cpp:701](../../src/ArnQml.cpp#L701) – accepted, no change
- [x] **N12** `doHostIpLogic()`: comment says the lookup IP has first priority, but the last address in a local subnet wins – [src/ArnDiscover.cpp:728](../../src/ArnDiscover.cpp#L728) – accepted, no change
- [x] **N13** `ArnScript::evaluateFile()` and `ArnScriptJobControl::loadScriptFile()` ignore a failed open (empty script, "success") – [src/ArnScript.cpp:102](../../src/ArnScript.cpp#L102) – fixed
- [x] **N14** `ArnM::saveToFile()` reports success on a short write, no flush/close check (as M6/N9) – [src/ArnM.cpp:604](../../src/ArnM.cpp#L604) – fixed
- [x] **N15** `QmlMQtObject::parentItem()` `static_cast`s any parent, use `qobject_cast` – [src/ArnQmlMQt.cpp:58](../../src/ArnQmlMQt.cpp#L58) – accepted, no change

### Details (Review 5)

#### M25 – ArnAdaptItem pipe value with export code byte
**Where:** `ArnAdaptItem::arnEvent()` [src/ArnAdaptItem.cpp:800](../../src/ArnAdaptItem.cpp#L800); value data made in `ArnLink::setValue()` [src/ArnLink.cpp:325-328](../../src/ArnLink.cpp#L325) (and the other setters up to [:597](../../src/ArnLink.cpp#L597)); compare `ArnItemB::doEvent()` [src/ArnItemB.cpp:388-391](../../src/ArnItemB.cpp#L388), which strips the byte.
**Problem:** for a threaded pipe, `ArnLink` sends the value with the event as `QByteArray(1, ExportCode::String or ByteArray) + value`. `ArnItemB` skips the first byte, `ArnAdaptItem` passes `*e->valueData()` unchanged to the changed callback. An `ArnAdaptItem` is always threaded (`Flags::Threaded`), so the link has a mutex and this path is taken for every pipe write.
**Impact:** an adapt item in pipe mode gets `"\x04" "12"` instead of `"12"` in its callback, only for pipe writes (the non-pipe path gives `target->toByteArray()`). `UtItem::testAdaptItem` doesn't use pipe mode.
**Fix:** use the value data without its first byte when it's not empty (`fromRawData( constData() + 1, size() - 1)`), as `ArnItemB` does. Add an ArnUtest1 test: pipe mode adapt item, write from an `ArnPipe`, compare the callback value.
**Verdict:** Confirmed (code path).
**Done:** `ArnAdaptItem::arnEvent()` gives the callback the value data without its export code byte (the current value when there is no value data). The doc examples in `ArnAdaptItem.hpp` (`arnEvCallback`) and `ArnBasicItem.hpp` (`customEvent`), which showed the same pattern, skip the byte too. ArnSync still uses the export coded data, as intended. Test `UtItem::testAdaptItemPipe` (ArnUtest1): an `ArnPipe` writes "12" and "ab" to a pipe mode adapt item; before the fix the callback got `"\x03""12"`.

#### M26 – Script load and jobInit without watchdog
**Where:** `ArnScriptJobs::newScriptJob()` [src/ArnScriptJobs.cpp:477-481](../../src/ArnScriptJobs.cpp#L477), `ArnScriptJobSingle::newScriptJob()` [:105-111](../../src/ArnScriptJobs.cpp#L105); `ArnScriptJobB::evaluateScript()` / `setupScript()` [src/ArnScriptJob.cpp:151-176](../../src/ArnScriptJob.cpp#L151), [:237-252](../../src/ArnScriptJob.cpp#L237); `ArnScriptWatchdog::setup()` / `setTime()` [:446-485](../../src/ArnScriptJob.cpp#L446)
**Problem:** `doSetupJob()` evaluates the script and calls `jobInit()` inside `setWatchDog()`, but the watchdog is added (`addWatchdog()` → `setup()`) only after `doSetupJob()` returns. Before `setup()`, `setTime()` just stores `_lastTimeMs`, no timer runs. In JS mode the first cooperative jobs are also set up before the watchdog thread is ready. Both engines, also for a restart after `scriptChanged`.
**Impact:** an endless loop (or very long work) in a job script's top level code or `jobInit()` is never aborted. A cooperative job blocks the main thread, i.e. the whole application, for good. `jobEnter` / `jobLeave` are covered as intended.
**Fix:** add the watchdog before `doSetupJob()`. In JS mode `setup()` must have run: wait for the watchdog thread `ready()` before setting up cooperative jobs (as the preemptive start already does), or run the timer for the setup phase in the job thread. Add an ArnFTest1 helper test (job script `while(true){}` at top level, expect "Job run timeout" and no hang).
**Verdict:** Confirmed (code path). Script authors are trusted, but this is the case the watchdog is for.
**Done:** three causes fixed. Both `newScriptJob()` add the watchdog before `doSetupJob()`. A cooperative `start()` now waits for the watchdog thread `ready()` (as preemptive start does), so cooperative jobs start when the event loop runs after `start()`; the first schedule is queued, so a setup timeout (its `doTimeoutAbort()` is posted earlier) stops that job before its first `jobEnter()`. In JS mode `ArnScriptWatchdog::setTime()` posts to the watchdog thread once the watchdog is handed over (its thread is not the calling one), instead of checking `_isSetup`, which is set later in the watchdog thread (a time set in between was lost). This also covers the first `jobEnter()`, which ran inside `start()`. Test `FtScriptJobs::testCooperativeWatchdogSetup` (ArnFTest1, helper mode `coopWatchdog top|init|enter`): an endless loop at the top level, in `jobInit()` or in the first `jobEnter()` is aborted after the 300 ms watchdog, and after a setup timeout the job is not entered. Before the fix all three cases hung (helper timeout). The QtScript build (Qt 4/5 without scriptjs) only gets the call order and the async start; it was not built.

#### L34 – loadBitSet always returns false
[src/MQFlags.cpp:638-683](../../src/MQFlags.cpp#L638): the loop runs `xsm.size() + 1` times. In the extra round the key is empty (`c = ' '`) and ends in the final `else { retVal = false; }`. Every `E…` sub enum entry also reaches that `else` after being handled in the `if (subEnumTxt)` block. So the documented "returns true if successful" ([src/ArnInc/MQFlags.hpp:631](../../src/ArnInc/MQFlags.hpp#L631)) never happens. The test ([tests/ArnUtest1/ArnUtest1.cpp:201](../../tests/ArnUtest1/ArnUtest1.cpp#L201)) doesn't check the return value.
**Fix:** don't reach the final `else` for the extra round and for a handled `E` key (e.g. `continue` after the E case, stop at `i == xsm.size()` after closing the sub enum). Add `QVERIFY( subEtxt1.loadBitSet(...))` to the test. **Verdict:** Confirmed.
**Done:** a handled `E` key goes on with the next key (`continue`), and the extra round stops after closing a pending sub enum, so neither reaches the final `else`. An unknown key, an `E` key without a sub enum and a bad number or bit position still give false. Tests: `testMQFlagsText` (ArnUtest1) now checks the result of its round trip load, and the new `UtLocal::testEnumTxtLoadBitSet` (ArnUtest1) has valid sets (flags only, with a sub enum, a flag after a sub enum, empty) and invalid ones. Before the fix all valid rows and `testMQFlagsText` gave false.

#### L35 – Uninitialized `_subEnumMask`
[src/MQFlags.cpp:63-84](../../src/MQFlags.cpp#L63): neither constructor sets `_subEnumMask`, only `clear()` does ([:595](../../src/MQFlags.cpp#L595)). The `MQ_DECLARE_*` statics are zero initialized, and `loadEnumSet()` / `loadBitSet()` call `clear()` first, so these are ok. A user `EnumTxt  flags( true)` filled with `setTxt()` / `addSubEnum()` reads garbage in `addFlagsTo()`, `flagsToStringList()` and `flagsFromStringList()` (flags skipped or taken as sub enum bits); `addSubEnumAny()` ORs into the garbage.
**Fix:** `_subEnumMask = 0;` in both constructors. **Verdict:** Confirmed (UB for a non static EnumTxt that is not loaded).
**Done:** both constructors set `_subEnumMask = 0`. Test `UtLocal::testEnumTxtInitSubEnumMask` (ArnUtest1): an `EnumTxt( true)` constructed in memory filled with 0xFF, with flags added by `setTxt()`; before the fix `flagsToString()` gave "" (every flag taken as a sub enum bit) instead of "Read | Write".

#### L36 – EnumTxt implicit copy
[src/ArnInc/MQFlags.hpp:212](../../src/ArnInc/MQFlags.hpp#L212), members [:722-728](../../src/ArnInc/MQFlags.hpp#L722): `EnumTxt` has no copy constructor or `operator=`. A copy shares `_txtStore` and `_subEnumTab` (owned raw pointers, also sub enums with `_isLocalOwn`), and both destructors delete them: double delete. The copied `_enumTxtTab` also points into the other's text store. Same kind as H3.
**Fix:** declare copy constructor and `operator=` private (works with Qt4), or make a deep copy. **Verdict:** Plausible (needs a copy, e.g. `EnumTxt b = a;` or a container).
**Done:** `Q_DISABLE_COPY( EnumTxt)`, as H3 did for `ArnCoreItem`. Nothing copies an EnumTxt (the lib, ArnBrowser and ArnIo use it by reference or pointer); the tests ArnUtest1, 2 and 3 build without errors. Test `UtLocal::testEnumTxtNoCopy` (ArnUtest1): EnumTxt is neither copy constructible nor copy assignable; before the fix both were true.

#### L37 – Inverted null check in startUseNewServer
[src/ArnDiscoverRemote.cpp:134-137](../../src/ArnDiscoverRemote.cpp#L134): `if (!d->_arnInternalServer) delete d->_arnInternalServer;` only deletes a null pointer. A second `startUseNewServer()` (e.g. restart with another port) keeps the old server (a child, still listening); the new server's `start(port)` fails on the same port, and the old one is kept until the parent is deleted.
**Fix:** `if (d->_arnInternalServer) delete d->_arnInternalServer;` (or delete unconditionally). **Verdict:** Confirmed.
**Done:** decided to support a real restart, as the null check alone was not enough: a second start also connected the advertise signals again (each registration emitted `serviceChanged()` once per start), reran the first service setup in `postSetupThis()`, and never registered the new port (`setService()` with the same name is ignored while advertising). Now `startUseNewServer()` deletes the old internal server before the new one, and `startUseServer()` with another server deletes the internal one. `ArnDiscoverRemote::postSetupThis()` does the first service setup only once, and on a restart re-registers the service with the new port and info (a pending first setup uses them anyway). `ArnDiscoverAdvertise::advertiseService()` connects with `Qt::UniqueConnection`. Restart documented on `startUseServer()` / `startUseNewServer()`. Not handled: when a restart sees fewer network interfaces, old `Interfaces/Interf-N/` entries stay. Test `UtDiscover::testDiscoverRemoteRestart` (ArnUtest3, skipped without an mDNS daemon): after a second `startUseNewServer()` there is one internal server, `serviceChanged()` comes exactly once more, and browsing resolves the service with the new port. Before the fix the service was never registered again.

#### L38 – Script job config workaround
[src/ArnScriptJob.cpp:155-170](../../src/ArnScriptJob.cpp#L155), [:503-505](../../src/ArnScriptJob.cpp#L503); macros [src/ArnInc/ArnScript.hpp:42-55](../../src/ArnInc/ArnScript.hpp#L42)
- `ARN_JSENGINE` is defined for both engines (`QJSEngine` or `QScriptEngine`), so `#ifdef ARN_JSENGINE` is always true. A QtScript build never installs the `config` QObject (`#ifndef` at :503) and uses the string workaround, so its values become strings too.
- The workaround builds `config = {name: "value", …};` without escaping. A value with `"`, `\` or a newline, or a property name that isn't an identifier after `.`→`_` (e.g. `a-b`), gives a syntax error: the config script fails and the job script is not run at all (`stat` false). A `\t` in a path like `C:\temp` turns into a tab.

**Fix:** `#ifdef ARNUSE_SCRIPTJS` in both places. Build the object with the engine instead of source text (`QJSValue obj = engine.newObject(); obj.setProperty( name, engine.toScriptValue( value))`), or JSON encode the values. **Verdict:** Confirmed.
**Done:** both guards are `ARNUSE_SCRIPTJS`, so a QtScript build installs the `config` QObject (typed dynamic properties) again. For QJSEngine `config` is built with the engine (`newObject()` + `setProperty()`), nothing is evaluated, so any value text works; values stay strings as before (decided), a `.` in a name is still `_` (`config.a_b`). Also found: the old loop replaced the `.` before reading the property, so a dotted name gave an empty value; the original name is used now. Test `UtScript::testScriptJobConfigText` (ArnUtest1): values with `"`, `\`, a newline, a dotted name and an int (as "5", typeof string) reach `jobInit()` unchanged; before the fix the config script failed and the job script never ran. The QtScript build was not built.

#### L39 – Job priority above 100
[src/ArnScriptJobs.cpp:423-428](../../src/ArnScriptJobs.cpp#L423), [:449-455](../../src/ArnScriptJobs.cpp#L449); doc [src/ArnInc/ArnScriptJobs.hpp:177](../../src/ArnInc/ArnScriptJobs.hpp#L177) ("larger values run less often"): each schedule lowers every slot's `curPrio` by `100 / startPrio`, which is 0 for prio > 100. After its first run such a job stays at 10000, and a tie goes to the lowest slot index. Before a prio 1 job it wins every tie and runs as often as that job; after it, it never runs again.
**Fix:** step at least 1 (`qMax( 1, 100 / startPrio)`), or document the range 1..100 and clamp in `addJob()`. **Verdict:** Confirmed (arithmetic).
**Not now:** deferred by decision. Found while planning, the problem is wider: the job that just ran gets `curPrio = 10000` (the "// Test" lines, [src/ArnScriptJobs.cpp:430-436](../../src/ArnScriptJobs.cpp#L430)) and the others only go down, so the job that ran longest ago almost always wins. With 2 jobs they alternate whatever the prio (prio 1 and 2 run equally often), with more jobs prio has little effect. Options when taken up: weighted (stride) scheduling (the runnable slot with the lowest pass runs, then pass += prio, so prio N runs about 1/N as often as prio 1), a minimal step of at least 1, or round robin with prio documented as unused.

#### L40 – QtScript `num` property without item
[src/ArnScript.cpp:850-864](../../src/ArnScript.cpp#L850) (getter/setter on the item prototype, [:643-644](../../src/ArnScript.cpp#L643)): the result of `qscriptvalue_cast<ArnItemScr*>( context->thisObject())` is not checked, unlike all other `ArnItemProto` accessors. `ArnItem.prototype.num`, `Object.create( ArnItem.prototype).num = 1` or a borrowed getter dereferences null and crashes the application. QtScript builds only (Qt4/5 without scriptjs).
**Fix:** `if (!item)  return context->throwError( QScriptContext::TypeError, "is not ArnItem");`. **Verdict:** Confirmed.
**Accepted:** no change by decision. Only the legacy QtScript build (Qt 4/5 without scriptjs) is affected, and only for script code using the prototype directly (e.g. `ArnItem.prototype.num`); the QJSEngine build is not affected. If taken up: `return context->throwError( QScriptContext::TypeError, ...)` when `item` is null, as the constructors in the same file do.

#### L41 – ArnSapi in QML without parent
[src/ArnQml.cpp:398-414](../../src/ArnQml.cpp#L398), [src/ArnRpc.cpp:435](../../src/ArnRpc.cpp#L435): when `pipePath` is set after `componentComplete`, `setReceiver( this->parent())` is used if there is no receiver, then `addSenderSignals( receiver(), …)` calls `sender->metaObject()` without a null check. An `ArnSapi` as the root object of a component (`createObject(null)`, or the root of its own QML file) has no parent and crashes.
**Fix:** in `ArnSapiQml::setPipePath()` log an error and return when there is no receiver; also guard `ArnRpc::addSenderSignals()` against a null sender. **Verdict:** Plausible (QML use outside the documented example).
**Accepted:** no change by decision. Only an `ArnSapi` without a parent (e.g. a QML root object) is affected; the documented use is a child of the object holding the rpc signals, which is its receiver. If taken up: the fix above.

#### L42 – Shift by a bit position from text
[src/MQFlags.cpp:661](../../src/MQFlags.cpp#L661) (`1 << strToBitpos( key)`), [:655](../../src/MQFlags.cpp#L655) (`1 << subePos`), [src/ArnQml.cpp:494-496](../../src/ArnQml.cpp#L494) (`QmlMSys::xstringToEnum()`); `strToBitpos()` [src/MQFlags.cpp:765-772](../../src/MQFlags.cpp#L765) returns `uchar( toInt())`. `B31` shifts into the sign bit of an `int`, `B32`…`B255` shift past the width: undefined behaviour. `B300` gives 44 with `isOk` true. The text is a bit set string, e.g. an Arn value used from QML.
**Fix:** `strToBitpos()` sets `isOk = false` outside 0..31, and shift `1u`. **Verdict:** Confirmed (UB on bad input).
**Done:** `strToBitpos()` accepts only `B0`..`B31`; other positions, a negative one or a missing `B` give `isOk` false and 0. The three shifts use `1u`. Decided to keep 32 bit: EnumTxt and the MQ flags use `int`/`uint` throughout, and `int` is 32 bit on all 64-bit targets (LP64 and LLP64); documented on `strToBitpos()` and `loadBitSet()`. Tests (ArnUtest1): new `UtLocal::testEnumTxtStrToBitpos` (also `B31` as flag 0x80000000), and `testEnumTxtLoadBitSet` rows for `B31`, `B32`, `B300` and a sub enum at `B40`. Before the fix `B32`, `B300` and `B-1` were ok and the loads returned true. Also moved the N6 test comment in UtLocal.cpp back above its test (it ended up above the L34 test).

#### L43 – Atomic op provider set before open
*Found by the coverage tests (2026-11-29), not by the review reading.*
**Where:** `ArnBasicItem::setAtomicOpProvider()` / `isAtomicOpProvider()` [src/ArnBasicItem.cpp:409-425](../../src/ArnBasicItem.cpp#L409), `setupOpenItem()` [:153](../../src/ArnBasicItem.cpp#L153); used by `ArnItemQml::setAtomicOpProvider()` [src/ArnQml.cpp:249](../../src/ArnQml.cpp#L249) and `ArnItemJs` [src/ArnScript.cpp:344](../../src/ArnScript.cpp#L344).
**Problem:** the flag is kept on the link only. Before open there is no link, so the call does nothing and the getter gives false. QML sets properties in declaration order, so `ArnItem { atomicOpProvider: true; path: ... }` never became a provider. The other modes are kept on the item and moved to the link at open, this one was not.
**Impact:** `addValue()` / `setBits()` on the requester side of such a bidir item are not done by the intended provider (sent on, or done on the wrong side).
**Done:** decided to keep the call before open and apply it at open: a new item bit `_isAtomicOpProvider` (ArnBasicItemPrivate) is set by `setAtomicOpProvider()`, given to the link in `setupOpenItem()`, and returned by `isAtomicOpProvider()` while not open. Behaviour for an open item is unchanged. Tests: `UtItem::testAtomicOpProviderBeforeOpen` (ArnUtest1) and `UtQml::testQmlItemModes`; before the fix the getter was false and the link was not a provider.

#### L44 – XStringMapQml::toMap gives no JS object
*Found by the coverage tests (2026-11-29), not by the review reading.*
**Where:** `XStringMapQml::toMap()` [src/ArnQml.cpp:453](../../src/ArnQml.cpp#L453), [src/ArnInc/ArnQml.hpp:714](../../src/ArnInc/ArnQml.hpp#L714).
**Problem:** it returned `toVariantMap()`, a `QMultiMap` in a `QVariant` (Qt 6), which QML can't convert, so the script got an opaque value without properties.
**Done:** decided that the QML function returns a `QVariantMap` (a JS object). A repeated key gives its first value, as `value( key)`. The C++ `XStringMap::toVariantMap()` is unchanged. Test `UtQml::testQmlXStringMapMethods` (ArnUtest1).

#### L45 – Session folders left after ArnServerRemote is deleted
*Found by the coverage tests (2026-11-29), not by the review reading.*
**Where:** `ArnServerRemoteSession` is a child of `ArnServerRemote` [src/ArnServerRemote.cpp:44-46](../../src/ArnServerRemote.cpp#L44); the folder is only removed in `ArnServerRemoteSession::shutdown()` [:297-302](../../src/ArnServerRemote.cpp#L297), called when the `ArnServerSession` is destroyed; `~ArnServerRemote()` [:341](../../src/ArnServerRemote.cpp#L341) only deletes `d_ptr`.
**Problem:** when the `ArnServerRemote` is deleted before its sessions end, the remote sessions are deleted as children without `shutdown()`. Their session folder (Chat, Kill, Traffic, UpTime, ...) stays in the Arn tree, and no one updates or removes it later.
**Impact:** stale session entries for an app that stops or replaces its `ArnServerRemote` while clients are connected (also seen by remote clients browsing `//.sys/Server/Sessions/`). Code that expects one entry per live session miscounts. Reproduced: `UtNet2::testChatAndKill` then `UtNet2::testRemoteKillDone` (ArnUtest2): the second test sees two session folders and fails; it passes when run alone.
**Fix:** an `~ArnServerRemoteSession()` that destroys `_sessionPath` when not retired (`shutdown()` already clears it).
**Done:** as suggested. The new `~ArnServerRemoteSession()` ([src/ArnServerRemote.cpp](../../src/ArnServerRemote.cpp), declared in `ArnServerRemote.hpp`) destroys the session folder when `shutdown()` has not run. At a normal session end it does nothing, so behaviour is unchanged. The server level values (`ServerUpTime`, `SessionCount`, `SessionNum`) and the `ArnServerSession` itself are not touched. Test `UtNet2::testRemoteDeletedSessionFolder` (ArnUtest2): the remote is deleted while a client is connected, then the session folder must be gone and the client still connected; before the fix the folder stayed. `testChatAndKill` followed by `testRemoteKillDone` now passes too.

#### Nits
- **N10** [src/ArnSapi.cpp:79-84](../../src/ArnSapi.cpp#L79): `addSenderSignals()` uses `d->_mode` (`NoDefaultArgs`, [src/ArnRpc.cpp:452](../../src/ArnRpc.cpp#L452)) before `ArnRpc::setMode( mode)`, so the first open uses the default mode and a reopen the previous one. Call `setMode()` first. **Accepted:** no change by decision. The order has no visible effect: the flag only decides whether clone signals (default args) get a dynamic slot, an index based connect to a clone is not mapped to the original signal (Qt maps it only for string connects), and an emit always activates the original, so clone connections never fire. QML signals have no clones.
- **N11** [src/ArnQml.cpp:701-704](../../src/ArnQml.cpp#L701): for an operation other than GET the reply is returned without error or `finished()`, a caller waits forever. Set `OperationNotImplementedError` and emit `error` and `finished` (queued). **Accepted:** no change by decision. Only GET is supported for `arn:` URLs (component and qmldir loading); an app XMLHttpRequest with another method (HEAD, POST, PUT, DELETE, custom) to an `arn:` URL hangs. If taken up: the fix above (`errorOccurred()` or `error()` depending on the Qt version).
- **N12** [src/ArnDiscover.cpp:715-734](../../src/ArnDiscover.cpp#L715): `doHostIpLogic()` overwrites `_hostIp` for every match, so the last remote address in a local subnet wins, not the lookup IP as the comment says. Stop at the first match, or fix the comment. **Accepted:** no change by decision. The chosen address is the last one in a local subnet, which is reachable; only the choice between paths differs (e.g. a multi-homed server). If taken up: stop at the first match, so the lookup IP wins when it is reachable.
- **N13** [src/ArnScript.cpp:102-108](../../src/ArnScript.cpp#L102) (also [:528-534](../../src/ArnScript.cpp#L528)), [src/ArnScriptJob.cpp:587-596](../../src/ArnScriptJob.cpp#L587): `file.open()` is not checked; a missing script file is evaluated as empty and returns true (or sets an empty job script). Log and return false. **Done:** `evaluateFile()` (both engines) logs a `NotFound` error with the file name (also `errorText()`) and returns false; `loadScriptFile()` logs, emits `errorText()` and keeps the current name and script (no `scriptChanged`, no empty restart). Test `UtScript::testScriptFileMissing` (ArnUtest1); before the fix `evaluateFile()` returned true without an error. The QtScript branch has the same code, not built.
- **N14** [src/ArnM.cpp:604-614](../../src/ArnM.cpp#L604): `saveToFile()` returns `write() >= 0`, so a short write or a failed flush/close (disk full) is reported as success. Compare the size and check `flush()` / `error()` as N9 did. **Done:** as suggested (written size, `flush()`, and the file error after `close()`). Tested once (no permanent test, by decision) with a scratch build: a save to `/dev/full` (binary and text) gave true before the fix and false after; a good save and `testArnMFile` still pass.
- **N15** [src/ArnQmlMQt.cpp:58-61](../../src/ArnQmlMQt.cpp#L58): `parentItem()` `static_cast`s `parent()` to `QmlMQtObject*`, but the parent can be any QObject (QML engine or `setParent()`). Use `qobject_cast` (null if not a `QmlMQtObject`). **Accepted:** no change by decision. MQtObject is only registered (`MQtQml 1.0`) and not used in ArnLib, its tests or the other Arn projects; `parentItem()` is only the QML `parent` READ. The cast works in practice (QObject is the first base and QML uses the real metaObject). If taken up: `qobject_cast` (null for other parents) or a `QObject*` parent property.

### Suggested order (Review 5)
1. **M25**: small fix, add a pipe mode adapt item test (ArnUtest1).
2. **M26, L38, L39**: script job setup; the hang case as an ArnFTest1 helper test.
3. **L34, L35, L36, L42**: EnumTxt fixes, with ArnUtest1 checks.
4. **L37, L40, L41** and the nits.

Also read without new findings: the Review 4 fix code (ArnClient reconnect and connect sequence, ArnMonitor session id, persist `storeDbValue()`, XStringMap `\|` escape, folder twin refusal), ArnZeroConf resolve, lookup and TXT parsing, ArnRpc invoke, `xsmAddArg()`, heartbeat, help and `batchConnect()`, ArnPipe sequence, ArnItem / ArnItemB event handling, ArnM value and item helpers, `Math.hpp`, ArnCompat, ArnLinkHandle, persist SQL (all queries use bound values).

---

## Suggested order of work
1. **C1, C2, C3, C4** – fixed.
2. **H5, H6, M12**: remotely triggerable or undefined behaviour; small, local fixes.
3. **H7, M1, M2, M4, M6**: data-loss and correctness bugs; small fixes.
4. **H2, H3, M3, M5, M10**: undefined behaviour and threading; moderate, internal changes.
5. **H1, H4, M8, M9**: security design; needs new API and a protocol version bump (keep legacy paths for old peers).
6. **L\***, **P\***: cleanup and portability (P6 first, it blocks Qt6 test builds), together with the tests in P5.

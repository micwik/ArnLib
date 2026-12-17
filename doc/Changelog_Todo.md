ArnLib Changelog / Todo
=======================

Major
-----
* Script support for Sapi.
* ArnObject Link to other ArnObject (like in a filesystem).
* General access system with privileges at ArnObject level.
* Add more examples.
* Add Function tests.
* Add more Unit tests.
* API to Sync ArnObjects with other protocols (e.g. JSON-based).
* API to Sync ArnObjects over other media (e.g. CAN).
* Javascript based ArnLib for Web-applications over WebSocket.

Minor
-----
* Optimize data transfer with minimal copying.
* Converter classes for ArnPipes to other streams (e.g UART, TCP etc).
* Addition to login a system to "pair" ArnServer and ArnClient.

Done in 4.2.1
-------------
* Fixed free paths not synced without login (broken since 2019). An empty user name to
  ArnClient::loginToArn() now syncs the free paths only. Both client and server need this version.

Done in 4.2
-----------
* Adopted to Qt6.9, deprecated Qt APIs replaced by ArnCompat helpers.
  Qt4, Qt5 and Qt6 are still supported.
* SyncVersion is changed to 5.1.
* Added security version 2, negotiated with the peer (legacy version 1 still works).
  TLS 1.2 or later with forward secrecy, stretched login key and man in the middle detection.
* Added own server certificate, ArnServer::loadSslCertificate().
  The client can check it with ArnClient::isServerVerified().
* Failed logins now slow down further logins from the same client address.
* Added limits for received lines, pipe queues and remote overwrite regexp.
  See ArnServer/ArnClient setReceiveLineMax() and setPipeQueueMax().
* Write access now implies Read access.
* Added Arn::textToInt() and Arn::realToInt().
  Real values as text now give an int truncated as for a Real.
* Destroy of root now destroys all children except /Local/.
* EnumTxt can no longer be copied (a copy gave a double delete) (L36).
* EnumTxt bit positions from text are limited to B0..B31 (L42).
* Cooperative ArnScriptJobs now start when the event loop runs after start().
* ArnDiscoverRemote::startUseNewServer() can now be called again to restart (L37).
* Added unit and function tests: ArnUtest1-3, ArnFTest1 and ArnTestAll for all.
  About 90 % line coverage of the library, see doc/int/test_coverage.md.
* Fixed malformed network data reading out of bounds or looping, also before login (C2).
* Fixed unbounded receive buffer before login (H5).
* Fixed ArnRpc argument count off by one, reading outside the stack (C3).
* Fixed persist service path traversal ("..") outside the persist directory (C4).
* Fixed get command creating objects without Create privilege (H6).
* Fixed WhoIAm keys creating server paths before login (H8).
* Fixed double delete when copying ArnBasicItem / ArnAdaptItem (H3).
* Fixed UTF-8 text starting with a non-ASCII byte being lost at export (H7).
* Fixed crash for a folder named with a trailing "!" (H10).
* Fixed use after free of events and links between threads (M14).
* Fixed hang or deadlock deleting started ArnScriptJobs and at server delete (M23, L13).
* Fixed persist data loss on I/O errors and at the file to database switch (M6, L32).
* Fixed ArnClient reconnect loop when connecting again while connected (M24).
* Fixed script job load, jobInit() and first jobEnter() running without watchdog (M26).
* Fixed ArnAdaptItem pipe callback value having an export code byte first (M25).
* Fixed script job config values breaking the job script (L38).
* Fixed EnumTxt::loadBitSet() always returning false (L34).
* Fixed atomicOpProvider set before open being lost, e.g. as a QML property (L43).
* Fixed QML XStringMap toMap() not giving a JS object (L44).
* Fixed session folders left after ArnServerRemote delete with connected clients (L45).
* Fixed a missing script file and a failed ArnM::saveToFile() reported as success (N13, N14).
* Added ArnClient signals reply2Get(), reply2Set() and reply2Ls() with decoded value and stat,
* get from a client never creates a missing path on the server, reply stat is NotFound.
* Added ArnBasicItem::setDefaultIgnoreSameValue(). The default (also via ArnM) affects existing items
  that have not called setIgnoreSameValue(), it no longer has to be set before any ArnItem is created.
* Many more bug fixes from code reviews, see doc/int/improve_2026.md.

Done in 4.1
-----------
* Added optional SSL-enryption
* SyncVersion is changed to 5.0.

Done in 4.0
-----------
* Adopted to Qt6
  Now with core5compat and some other deprecated parts.
* Added ArnCompat
  This helps using same code for any Qt-version, relating to Arn based code.
* Added support for QJSEngine.
  Previous support for QScript still works when using Qt version before Qt6.
  Also some compatibility is handled by ArnScript.
* Added ArnScriptJobs general watchdog.
  This is for QJSEngine but also backported to QScript.
* Added demo for ArnScriptJobs in examples.
* Added scriptauto to use in pro-file
  This select QJSEngine or QScript depending on Qt-version. Prefered is QJSEngine.
* Added hostIp-list to ArnDiscover advertise.
  This can be seen as new properties in ArnBrowser during "Arn Discover".
* Added ArnDiscover logic to also use "HostIp" property to select addr.
  As MDns only can have 1 IP for a hostname, this helps chosing an connectable IP. 
* Added SubEnum in MQFlags.
  One or more Enums can be included in Flags as SubEnum.
  This is also fully supported in text output, parse and XString-representation.
* EnumTxt is now a general usable class.
  It can be used in the application for dynamic handling of Enums, Flags and SubEnums.
* Added XStringMap to QML.
* Added support for Enum (from Arn set) in QML.
* XStringMap has now options for minimizing length of XString.
  This is backwards compatible and new formats are detected automaticly.
  Options include: null-substitution (\0), repeted characters and a framing format.
* ArnSync is using new XStringMap optimization.
  This is backward compatible. SyncVersion is changed to 4.0.
* XStringMap has new option AnyKey
  When used, any key or value can be used, also binary blobs.
* Added atomic operations in ArnItem for: "bitSet" and "+=".
  Single items are local and bidir works remotely by enabling a included provider.
* Added ArnMath
  General math with templates and also some cpu-optimized
  Includes: modulo, circleVal, isPower2, log2, minLim, maxLim, rangeLim
* Added ArnBasicItem isAssigning().
  This can be used to cancel echo.
* Changed ArnDepend to be more robust and independent of ArnClient connection state.

Done in 3.1
-----------
* Added ArnAdaptItem. Can be used in threads without eventloop or even non Qt threads.
* Added ArnClient syncMode for different client sync methods.
* Now all Bidir Objects has no echo, this was true only for pipes before.
  The official value comes always from one provider. The requested value can be from many.
* Single objects has echo with better logic to avoid bad echoes that restores old values.
* Persistent values to client has more robust logic, especially for Master objects.
* Added ArnItem::setUncrossed(), will make it easier to build Arn Bridges etc.

Done in 3.0
-----------
* Delete ArnObject, but only local (remove any sync of it).
* ArnClient disconnect and close.
* Optimized memory consumption with pointers to different data in ArnLink.
* Minimized signal/slot:s in ArnLink by change to ArnEvent.
* Distributed deletion of folders.
* Distributed create of folder.
* ArnMonitor detects destructions of _Arn Objects_.
* Added setDelay in ArnItemQml, rework changed() and using timer events.
* Access system for Server/Client login with session level privilege.
* Allow read access to "freePaths" without login. Used to view for example licenses.
* Option for free nets, e.g. "localnet", that don't need login for full access.
* A flush mechanism for ArnPersist to force saving.
* Pimpl: Converted to d-pointer for making binary compatible library in the future.
* Started unit tests
* Optimized HandleData class with Null-state that can be this == 0.
* Made ArnObject (ArnLink) none QObject to save memory and independent on main-thread-create.
  New methods and data for parent() etc.
* Changed to ArnLink::toInt(bool* isOk = 0).
  To make ignoreSameValue work as expected for "" -> int=0 and similar. Same for all toXXX().
* Changed to ArnItem::toInt(bool* isOk = 0).
  To give application the possibility to detect data type conversion errors.
* ArnBasicItem with no QObject, only inherited to give ArnEvent (QEvent). Small footprint!
* ArnItemNet (Arn syncing item) inherited from ArnBasicItem for small footprint.
* ArnMonitor no dependendency to ArnItemNet, that can be in other thread.
* ArnItem none native data-types: uint, int64 & uint64.
* Put ArnServer client sessions in "/Local/..." to be viewed and controlled (e.g kill).
  Added ArnServerRemote class. Also chat between server (pipe in Arn) and client is supported.
* Browsing and controlling connected clients.
* Arn Registry metrics available in "/local/..."
* Added auto "humanize" logic to MQFlags text.
  This will convert e.g. enum value WriteDelay200Ms to "Write delay 200 ms".
* XStringMap improved, e.g. addNumber().

Done in 2.3
-----------
* Added ArnReal to be either float or double.
* Fixed zero reference to be more robust when deleting Arn objects in threads.
* Changed ArnM::valueXXX to create none existent ArnObjects.
* In Signal Slot (and more) use "const Type&".
* QML with "files" as ArnObject and other integration with Arn.
* QML support for Sapi.
* ArnClient stored centraly with an id. Also accessible by the id.
* External engine can be assigned to ArnScript.
* ArnSapi default path, not needing path for the pipe.
* Persistent values can be flushed to storage on demand.
* Enums (and flags) using MQFlags can use toString and more.
* Unit test sub project with tests for enum text.
* ArnQmlMQt with MQtObject for non gui qml (like Item/QtObject).

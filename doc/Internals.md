ArnLib Internals    {#int_page}
================

[TOC]

This document describes internal processes that are relatively complex and by this needs some explanation.


ScriptJobs    {#int_scriptjobs}
==========
* Each jobstack ScriptJobs is setup with a ScriptJobFactory wich makes custom interfaces etc.

* ScriptJobControl is setup with: Sriptfile, Config (QObject) and InterfaceList.
  Scriptfile is also copied to a ArnItem.

* ScriptJobControl can be connected to update of script in Arn, to make reload possible.

* Error text from ScriptJobControl can be connected to a pipe in Arn for logging.

* ScriptJobControl together with jobpriority define the ScriptJob and is added to ScriptJobs.
  Error text from Script job is connected to ScriptJobControl.

* Starting ScriptJobs in cooperative mode:
    1. Every ScriptJob is created and setup by corresponding ScriptJobControl
    2. Every ScriptJob is connected to Scheduler (yield etc).
    3. Every ScriptJobControl is connected to ScriptJobs for signaling update of script.
    4. Scheduler is started.

* Setup ScriptJob by ScriptJobControl:
    1. set ScriptJobFactory and Config
    2. Make and add the jobs Interfaces
    3. Evaluate the script (in js engine)
    4. run script function jobInit()

* Updating Script in cooperative mode:
    1. ScriptJobControl gets updated by Arn (or other).
    2. ScriptJobControl sends signal to ScriptJobs, which sets an updated flag for the corresponding Script Job.
    3. When scheduling, every updated script will get its sigQuit signal invoked and then reloaded.
    4. Reloading includes creating a new ScriptJob and setting up with ScriptJobControl etc.

* Starting ScriptJobs in preemtive mode:
    1. Every ScriptJob gets its own thread which also is setup with ScriptJobControl and ScriptJobFactory.
    2. Thread is started and it create a ScriptJobSingle where followning steps are done.
    3. ScriptJob is created and setup by ScriptJobControl
    4. ScriptJob is connected to Scheduler (yield etc).
    5. ScriptJobControl is connected to ScriptJobSingle for signaling update of script.
    6. Scheduler is started in ScriptJobSingle (just one job).

* Updating Script in preemtive mode:
    1. ScriptJobControl gets updated by Arn (or other).
    2. ScriptJobControl sends signal to ScriptJobSingle, which sets an updated flag
       and both invokes sigQuit signal to script and calls quit in scriptJob. 
    3. ScriptJob aborts its js script engine and posts a custom Quit event with high prio.
    4. When ScriptJob get the Quit event, it will send a QuitRequest signal to ScriptJobSingle.
    5. ScriptJobSingle will get the signal amd detect update flag, which means reloading.
    6. Reloading includes creating a new ScriptJob and setting up with ScriptJobControl etc.


ArnMonitor    {#int_arnmonitor}
==========
* Monitor starts its actual connection job when its start method is called.

* Monitor (at client-side) results in creates an ItemNet with path to monitorPath.

* The ItemNet is also put in syncQueue (always main-thread).

* Monitor puts the arn-event "monitorStart" in event loop,
  which makes sure event is sent after Monitor (and its caller) has finished initiializing.

* When "monitorStart" is received on local (client) side, the ItemNet will change SyncMode to Monitor.
  This will resync ItemNet to a Monitor at any server restart.

* Now 2 possibilities depending on threading:
    1. The ItemNet was sent before syncMode Monitor was set. Then server will receive an ordinary
       ItemNet and do standard setup.
    2. The ItemNet was sent with syncMode Monitor set. The server will detect this and do
       MonitorSetup on the ItemNet.

* When arn-event "monitorStart" is received on server-side, if SyncMode is not already set to "Monitor",
  server will do MonitorSetup on the ItemNet.

* When doing MonitorSetup (at server-side), logic are made to send arn-events when new
  childs are created, and present childs are directly sent as arn-event.


Destroy    {#int_destroy}
=======
Destroying an _Arn Data Object_ (a link) is done in several steps. The link is first marked as
retired, then all items using it are closed, and the link is deleted first when no item refers to
it any more. A destroy can be local (only this tree) or global (also spread over the network).

### Start of a destroy ###
* A destroy is started by `ArnM::destroyLink(path or link, isGlobal)`, `ArnM::destroyLinkLocal()`,
  or by an item with `ArnBasicItem::destroyLink()` / `destroyLinkLocal()`.
  It can also come from the network (see below) or from AutoDestroy.

* The destroy itself always runs in the main thread, in `ArnM::destroyLinkMain()`.
  When called from another thread, the call is queued to the main thread
  (`QMetaObject::invokeMethod()`, queued connection), so it is done later.

* The start link decides the retire type for the whole destroy: a folder gives Tree,
  a leaf gives LeafGlobal or LeafLocal depending on isGlobal.

* The root "/" is never retired. A destroy of "/" destroys each child of the root as its own
  start link, except the local tree "/Local/", which is kept (it is never synced, and ArnM keeps
  references to its own system links there). This is also done for a remote delete of "/".

### Retire phase ###
* The start link's tree is recursively traversed and every link is first marked as retired,
  with the retire type set (LeafLocal, LeafGlobal or Tree). A link that is already retired is
  skipped, which also stops a destroy that comes back (echo).

* A link and its twin (the provider link "name!" of a bidirectional object) are always retired
  together.

* During the recursion each link holds an extra reference (`ref()`), so it can't be deleted
  before the recursion has left it.

* As the last thing in this recursion each link (and its twin) is sending a Retired ArnEvent,
  ie the leaves are the first to send and the start link is the last. The event is sent to the
  subscriptions (ArnBasicItems or derived) of each link.

* The start link also sends a Retired ArnEvent to its parent and all the way up to the root.
  The event is sent to the subscriptions of each of these links, and it has a marking telling
  the destroy is below (`isBelow()`). For a tree (folder) this is how ArnMonitor and the network
  ears get to know about it.

* Finally the extra reference is removed (`deref()`), which can trigger the deletion below.

### Retired events to the items ###
* Subscribers in the same thread get the Retired ArnEvent directly. Subscribers in other threads
  get a posted copy of the event (`makeHeapClone()`), so they are closed later, when their own
  thread handles the event.

* The Retired (and LinkCreate) ArnEvent carries a copy of the start link path and its folder
  flag, not a pointer to the link. A posted copy can be handled after the start link is deleted,
  e.g. a "below" event at an ArnMonitor in another thread, as the receivers of "below" events
  have no reference to the start link.

* While a link is delivering an event, its mutex is locked. A monitoring ArnItemNet in another
  thread handles LinkCreate and ModeChange at once and sends its monitor event on the same link,
  so the link mutex is recursive. The ArnItemNet reads the event data before handing the event
  to its own thread.

* The Retired ArnEvent is handled by each subscribing item:
    1. ArnBasicItem: its eventhandler, which by default is an internal handler, closes the item.
    2. ArnItem (ArnItemB): sends the `arnLinkDestroyed()` signal to be handled by application
       code, and the item is then closed.
    3. ArnAdaptItem: calls the link-destroyed callback (under the items mutex) and closes the item.
    4. ArnMonitor: sends an ItemDeleted monitor event with the path of the destroyed link
       (the start link for a "below" event), which gives `arnItemDeleted()` and
       `arnChildDeleted()`. A monitor ItemNet in ArnSync does the same towards the remote side.
    5. ArnItemNetEar: sends `arnTreeDestroyed()` when a folder (tree) was destroyed below it.
    6. ArnItemNet: handled by its ArnSync, see network below.

* When an item is closed it unsubscribes from the link, sends a RefChange ArnEvent and the
  link ref counter is decremented. An assignment to a closed item is thrown away (like a null
  device).

### Pending events of a closed item ###
* An event posted to an item in another thread holds a pointer to its target item. The item can
  be closed or deleted before its thread handles the event.

* Therefore each posted event is linked into the pending event chain of its target item
  (`ArnBasicItem::sendArnEventItem()` calls `ArnEvent::setTargetPendingChain()`), while the link
  mutex is locked.

* An event removes itself from the chain when it is deleted (`~ArnEvent()`, under the same
  mutex). This is normally after its delivery, but it can also be without delivery, e.g. when
  Qt deletes the posted events of a deleted receiver.

* When an item is closed (`ArnBasicItem::close()`, also run by its destructor), it first
  unsubscribes from the link, so no new events can be added to its chain. Then
  `ArnEvent::inhibitPendingChain()` traverses the chain under the link mutex, sets the target of
  every pending event to null and takes each event fully out of the chain (both its link to the
  next event and its back link). A later delete of such an event touches neither the item nor
  the other events, which may be deleted by then.

* A handler that gets an event without a target drops it ("No target, deleted/closed").
  A Retired event also sets its target to null after it has closed the item.

* ArnAdaptItem gets its events directly in the sending thread (they are not posted), so it
  doesn't use the chain.

* The chain only protects the target item. Other data in a posted event must be a copy, e.g.
  the start path in the Retired event.

### Retired window ###
* A retired link stays in the tree until all its items are closed, e.g. an item in another thread
  that hasn't handled its posted event yet.

* During this time it is not possible to open the same path or a path below it.
  `ArnM::getRawLink()` refuses a retired link or parent and logs `ArnError::Retired`.
  A new object with the same path can first be created when the old link is deleted.

### Zero ref and deletion ###
* When the links ref counter is reaching zero, a ZeroRef ArnEvent is sent to ArnM. Also a ZeroRef
  pending counter is increased.

* The event is handled by `ArnM::doZeroRefLink()`, always in the main thread. First the ZeroRef
  pending counter is decreased. Next both ref counter and ZeroRef pending counter is checked to be
  zero, which indicates that this is the final ZeroRef for this link.
  This is to prohibit a scenario where the link has been reused during ZeroRef ArnEvent delivery.
  Also this reuse might have been followed by a dropped usage resulting in a second ZeroRef
  ArnEvent.

* In `ArnM::doZeroRefLink()` if this is the final ZeroRef, it will set the link ref counter
  to -1, to mark the link as fully de-referenced.
  The link and parent (and grand parents ...) are deleted if they don't have any children
  and ref = -1 and they are marked retired. A not retired link (e.g. a folder that only lost a
  child) is never deleted here.

* Deleting a link also deletes its twin, and the folder and leaf counters of ArnM are updated.
  Only a folder owns a list of children. All leaves share one static empty list, which is not
  deleted.

### Destroy over the network ###
* Leaf: when the ArnSync, which is eventHandler for ItemNet, is handling the Retired ArnEvent, it
  will delete the corresponding ItemNet from the sync map and all queues. Then a command can be
  queued with its netId (`ArnSync::destroyToFluxQue()`).

* The queued command depends on retire type:
    1. LeafLocal: a nosync command is used. The remote ItemNet is removed, but the remote
       _Arn Data Object_ stays.
    2. LeafGlobal: a delete command is used to spread the destruction to server and other
       clients (the command is named destroy for a remote side with version below 2).
       A server always sends a global destroy for a leaf.
    3. Tree: no command is sent at item level, see tree below.

* No command is sent when not connected, when the ItemNet is disabled, or when the remote side
  hasn't given the Delete right.

* Tree: ArnClient is using a monitoring ArnItemNetEar at each mount point to catch the Retired
  ArnEvent for a tree below. Such an event is resulting in a delete or nosync command, depending
  on global or local destroy. The command is sent with the remote path of the destroyed tree,
  i.e. the path is changed by the mount point.

* When the mount point folder itself (or a folder above it) is destroyed, the mount point
  ArnItemNetEar is closed like any item. It then opens the same path again (auto reopen),
  retrying until the old link is deleted, so the mount point keeps working for new objects.

* Tree: ArnServer is using a monitoring ArnItemNetEar at root to catch the Retired ArnEvent for a
  tree below. Such an event is resulting in a delete command (a tree destroy on a server is always
  global). The command is sent with the path to the destroyed tree.

* Receiving a delete command (with netId or path) needs the Delete right.

* Receiving a delete command with a netId (leaf): the corresponding ItemNet is disabled (set as
  defunct), which prohibit sending the destroy command back to the originator of the command.
  Then the link is destroyed in the same way as a locally initiated destruction, and the
  destruction is set to be global.

* Receiving a delete command with a path (tree): ArnClient maps the remote path to the local
  path of its mount point, ArnServer uses the path as it is. Then `ArnM::destroyLink()` is called.

* Receiving a nosync command only removes the ItemNet(s), with the netId or below the path.
  The local _Arn Data Object_ stays.

* When a delete command is echoed back to the originator, it will stop with this only echo
  as the affected tree is already marked for retire and this will terminate the command.

### AutoDestroy ###
* An item can be set in sync mode AutoDestroy at the client (`ArnItem::setAutoDestroy()`,
  before open). The server stores this mode in its ItemNet.

* When the server session ends (the client closes or the connection is lost), the server
  destroys all ItemNet links with AutoDestroy globally, twins disappear in pairs. This is spread
  as a normal global destroy to the other clients.

### Persistent objects ###
* ArnPersist gets `arnLinkDestroyed()` for an object it keeps persistent, and then it only stops
  tracking it.

* The stored value (file or database) is not removed by a destroy. When the object is created
  again in Save mode, the stored value is loaded again.

# Co-op internals

How the dedicated co-op server and its clients work: admission and reconnection, replication, command
authority, checkpoints, and the installed process test. Much of it was written while the first parts of co-op were
built, and it describes those parts in detail. For what works today see
[`COOP_COMPLETION.md`](COOP_COMPLETION.md), for the protocol [`MULTIPLAYER_ARCHITECTURE.md`](MULTIPLAYER_ARCHITECTURE.md),
and to play [`COOP_PLAYING.md`](COOP_PLAYING.md).

The full-engine `JA2 --dedicated --dedicated-mode=coop` path now creates or
resumes a campaign-isolated, deterministic strategic save and accepts
transport-bound admission on a configurable endpoint (default
`127.0.0.1:60005`) selected with `--dedicated-coop-bind` and
`--dedicated-coop-port`. A LAN host must explicitly select a reachable interface,
for example `--dedicated-coop-bind=0.0.0.0`. Session epochs, peer identities, and
reconnect bearer tokens come from the operating system's cryptographic random
source. First joins are permissionless and the transport is plaintext, so this
is trusted-LAN/VPN admission, not user authentication or safe public hosting.
The passive client
publishes every accepted bearer before its admission ACK as a private, atomic
224-byte canonical bootstrap + `AdmissionAck` + SHA-256 record outside the
mounted profile. Exact records are idempotent. After installed-content/runtime
compatibility succeeds, a same-epoch record is restored before connecting; an
epoch-only stale record is erased, while corrupt, unsafe, or differently bound
storage fails closed. The live hello must match the preflight epoch before any
admission request. A retained same-epoch durable bearer may retry without an
attempt cap through an intentional server admission blackout; its unsigned
retry counter saturates instead of wrapping. A never-admitted credential-less
client retains the eight-attempt startup limit, and an epoch mismatch fails
closed.
The waiting screen distinguishes opening/admission, automatic reconnection,
campaign transfer, and tactical-baseline readiness. Losing the server reports
reconnection even while the client retains its network composition and seat;
one flushed log records the interruption, and another records recovery only
after campaign readiness is restored. Repeated retries do not repeat the log.

In worldless strategic play, either ready player can order shared travel or
answer an arrival decision. The server validates and serializes these requests,
publishes committed observations, and reports the outcome. Only the designated
time leader runs and stops the clock. Pending arrival decisions hold time.

Global co-op protocol v14 also provides explicit voluntary self-retirement.
Alt+X is deliberately a two-step control: the first key-down must be followed by
a physical release and a later second key-down within the bounded prompt, while
the passive screen continues to drain its complete input FIFO. The exact
24-byte request contains only protocol version, session epoch, and request ID;
it has no peer or victim field, so the ACK-authenticated transport can retire
only its own server-resolved identity. The server preflights a bounded same-
epoch tombstone slot before closing that peer's gameplay authority. Once
accepted, the listener freezes all admission, tactical, and campaign input,
discards queued wire work, and waits only for already-authorized local command
correlations, inbox work, receipts, cancellations, and tracked commands to
drain. It commits the credential tombstone and releases the seat before the
best-effort 48-byte truthful result, then stops and reconciles the network
layers before compacting replication, command, ACL, authority-sequence, Ready,
and participant state. Survivor cursors and receipt histories remain exact; a
distinct fifth identity can take a retired slot in the four-seat roster only
through a fresh baseline and cursor.

The client retains an in-flight leave request and replays its exact ID after a
same-process reconnect ACK instead of silently resuming play. On committed
success it atomically renames the exact private 224-byte bearer to
`client-reconnect-credential.retired` before entering clean `Retired` state or
closing the socket. That marker is idempotent, is validated at startup before
network construction, and remains terminal across server epochs; ambiguous,
corrupt, or unsafe evidence fails closed. There is one explicit
combined-failure boundary: if the server commits retirement, marker publication fails
before the rename (leaving the active bearer), and the server independently
rolls epoch before same-epoch convergence, late verified startup classifies
that active record as stale, erases it, and may fresh-admit. Same-epoch startup
still fails closed, and cross-epoch terminality starts only after the
`.retired` marker publishes.

The production
dedicated server now composes ACK-gated actor assignment, exact-dimension
baseline/delta replication, authoritative execution of fourteen bounded tactical
intent kinds (move, face, stance, stop, end turn, exact-target aimed
single-shot firearm attack, selected-actor reload, and synchronous adjacent
visible-door open/close, exact-serial interrupt pass, adjacent teammate
first-aid initiation, ordinary hand/pocket inventory swap, same-owner item transfer,
exact-tile ordinary ground pickup, and confirmed whole-stack pocket drop) through JA2's command
queue, and ordered receipts.
First aid requires an already equipped usable medical kit and a distinct,
cardinally adjacent wounded teammate. The authority revalidates the exact patient, kit,
skill, service, obstruction, and AP conditions before starting native treatment.
An Applied receipt proves initiation, not completed bandaging. Public medical
state includes bleeding, usable equipped hand-kit points and native providing/
receiving activity. The HUD shows the current published patient and bleeding;
zero bleeding or an Applied receipt alone never marks a service complete.
Esc requests cancellation; an incapacitated recipient must use the medic.
For an inventory action the server checks placement, AP, exact object state and
private inventory revision, and a transfer checks both inventories again.
First aid does not include surgery. See
[inventory scope](MULTIPLAYER_ARCHITECTURE.md#owner-inventory-passive-equipping-and-same-owner-transfers).

Commands based on an already acknowledged state can now survive consecutive
updates that change only actor animation frames. Any gameplay change still
requires current acknowledged state; movement, AP, turns, equipment, lighting,
palettes, and animation surfaces are not treated as cosmetic. The server keeps
the existing identity, ownership, sequencing, and live gameplay checks, with
no protocol change.
Campaign-ready peers arriving after the first cohort join only at a clean,
fresh-baseline boundary; disconnect does not silently transfer their actors. An
exact untouched initial campaign gets the four cheapest eligible healthy A.I.M.
mercenaries (charge then profile ID), hired on seven-day contracts with profile
equipment and normal finance/history records. That complete roster and its
arrival events are checkpointed
before admission, and the ordinary first-arrival path starts the configured
hostile encounter after clients commit the campaign transfer (immediately for
four ready peers, or after a ten-second gather grace for at least one), and all
four hired actors must become controllable within two minutes.

The same `JA2` executable now has a passive `--coop-client` mode. It obtains the
server's campaign descriptor before random/VFS initialization, installs a
private scratch profile and the exact simulation seed, then mounts data
packages. A distinct rollback-safe `co-op installed content manifest`
subsystem captures and caches installed-content identity after package mounting
and before `legacy content` and `game`; capture failure unwinds the active
package subsystem. Enumeration validates and counts every occurrence before
omitting exclusive runtime directories plus the separately allowlisted exact
root-level `Strategic Decisions.txt` and `DebugMessage.txt` diagnostics and, in any folder, the files an
operating system adds by itself (`.DS_Store`, `Thumbs.db`, `desktop.ini`, `.directory`, `._*`), applies the effective normalized
read-only overlay (including case-only spellings across layers), and still
rejects same-layer ambiguity, duplicates, and remaining writable shadows. The
later dedicated/client open uses that cached digest without
re-enumerating content, verifies the runtime fingerprint, transfers and
atomically commits the active campaign checkpoint, then cold-loads it. After
exact outer campaign-identity validation, a restart atomically quarantines any
nonempty disposable client VFS profile to a private
`profile.orphan.<pid>.<seq>` sibling and recreates an empty profile. `Temp`,
`ShadeTables`, settings, and old scratch output move with that tree, while
reconnect credentials and the retired marker remain in the held parent. Both
co-op modes bypass the ordinary `InitMainMenu` transition during INIT, so the
dedicated host reaches its stage-four campaign-entry request and the passive
client reaches its worldless INIT waiting/diagnostic fallback before a pending
main-menu transition can commit. The passive client bypasses `INTRO_SCREEN` and
enters INIT state zero directly; otherwise its INIT-only frame policy would loop
before `InitializeJA2` could open live transport. Only the dedicated
new-campaign branch calls `InitGameOptions()`
immediately before `InitNewGame(FALSE)`: bypassing the interactive settings
screen would otherwise leave an invalid zero difficulty and zero squad capacity.
The canonical defaults select installed difficulty 2 and a six-actor squad;
resume preserves checkpointed options. During a dedicated full load,
`ScopedSavedGameFaceReconstruction` covers the complete synchronous load scope:
saved faces use profile-derived presentation timing without consuming the
canonical RNG, while ordinary face creation retains its three legacy draws.
Strategic AI uses `StrategicAILoadPolicy::DedicatedExactRestore`;
current SAI save v29 restores without compatibility or repair gameplay, and
a stale SAI version is rejected. Tactical snapshot wire v1 carries the
authority's exact
dimensions, the path-safe exact `.dat` map asset basename captured from the
successful world load, canonical actor hostility, a bounded visible-door projection, the
public `commandsBlocked` bit, compact interrupt phase/serial, per-actor
interrupt-action eligibility, ambient light, a bounded 44-byte actor-render
presentation, and five bounded 12-byte combat-equipment records:
primary hand, secondary hand, helmet, vest, and legs. Each record captures only
the first object in that slot: item ID, stack count, and object condition. For
an ammunition-bearing hand object it also captures loaded-ammunition item/count,
signed ammunition condition (including a negative jam state), and whether a
round is chambered; those fields stay canonical zero for ordinary equipment.
During native locomotion, JA2 may advance an actor's logical grid to the next
path tile before its sub-tile render coordinates cross the boundary. Both
values remain independently map-bounded, and the snapshot permits only that
same-or-adjacent-tile transition so a valid walking frame cannot terminate
replication while unrelated coordinates still fail closed.
Production capture failures retain a bounded classification for the server's
observer diagnostic, including invalid actor presentation. These diagnostics
contain no actor identity or payload and clear on the next capture, so a later
successful or unavailable capture cannot reuse an old failure reason.
Older layouts are rejected rather than inferring missing state. The server
keeps native interrupt lists private: `Resolving` blocks input, while `Active`
permits ordinary actions only for exact eligible actors. Pass votes are bound
to both actor incarnation and interrupt serial, and the final eligible player
vote resumes native turn flow; active AI interrupts remain under native AI
control.
Its SDL3_net adapter feeds a transactionally committed snapshot replica. While
campaign, map, baseline, or resynchronization readiness is incomplete, the
worldless `INIT_SCREEN` remains a waiting/diagnostic fallback with an
authority-sized logical-grid diamond, actor-state table, assignment and receipt
status, and typed controls. Once an exact local map plan and its matching
committed baseline are both ready, a transactional presentation host enters the
normal `GAME_SCREEN`. That guarded path replays static JA2 map layers, applies
the authority's ambient light, publishes renderer-only actor proxies, and keeps
selection and the camera on a server-assigned actor. It does not invoke the
legacy tactical interface, panels, radar, scrolling input, visibility
calculation, or any local gameplay phase.
Authority capture always retains player-team actors; a non-player actor enters
the replicated snapshot only while the player team's public opponent knowledge
is exactly current. Losing and reacquiring that knowledge produces ordinary
actor-left/actor-entered deltas.
The same isolated co-op input controller is used by the diagnostic and tactical
views; it drains input before legacy tactical handling can see it. The
controls themselves are the original game's, listed in
[Playing the campaign in co-op](COOP_PLAYING.md#controls).
This input is a bounded, isolated click translator: it does not call
`HandleTacticalUI`, install legacy mouse regions, request local pathing, or run
local tactical simulation. A public `commandsBlocked` value disables every
action and closes any open move, attack, or door modal until a committed
snapshot or same-serial turn delta clears it. Reload carries no client-selected slot
or ammunition: the authority prepares an exact `ReloadWeaponCommand` and
revalidates native `AutoReload`, including manual chambering. The client predicts
neither action-point spend nor damage and does not advance JA2 clocks, AI,
pathing, campaign, or tactical simulation locally. A production-adapter loopback
test drives a real socket through campaign synchronization and reconnect, then
through authoritative Move, aimed-fire, reload, and exact-serial interrupt-pass
deltas with queued/applied receipts.

The generic SdlNet peer retains a 256 KiB/s sustained inbound rate and a 1 MiB
burst. `SdlNetInboundMessageBudget` is configurable only before `Start()` and
remains capped at 32 MiB/s and 4 MiB. Only a full-engine client with a
non-null campaign sink opts into those ceilings; bootstrap, core-only, and legacy peers
retain the strict defaults. A compile-time bound covers one campaign window at
144 FPS. The production socket E2E transfers one exact 11,796,517-byte
checkpoint twice—193 chunks per transfer—at 7 ms pump pacing.

A legal authority flush can publish more named frames than the passive
client's fixed 16-entry callback FIFO, and independent server/client scheduling
means no larger finite FIFO alone can make that safe. The full-engine client
therefore opts into a single-connection SDL parser batch of 16 before startup.
Complete excess frames stay in the transport's bounded input buffer and resume
in exact wire order on later polls; each batch reaches the client core only
after its SDL callbacks have unwound and before a following BYE, malformed
control frame, EOF, or connection-loss notification. A deliberately smaller
configured callback FIFO remains a fail-closed capacity limit.

The authenticated co-op listener keeps tactical and campaign input in separate
bounded shared FIFOs. At saturation, if another transport owns strictly more
queued entries than the incoming sender, that dominant producer is disconnected
and its entries are evicted so the incoming frame can be retained. With no
strictly dominant producer, the incoming sender still fails closed.

A click on a door sends only the public
`{baseGrid, structureId, desiredOpen}` token and never speculates the mutation.
The authority accepts only a visible, adjacent, unlocked, untrapped, ordinary
ground-level door and a controllable non-stealth actor with exact AP/BP and
idle-state preconditions. It revalidates private actor/object fingerprints and
performs one synchronous native partner swap; AP/BP, one door noise, sight,
opponent-list, interrupt, and AI effects occur only after the logical door,
status, graphic, and movement-cost mutation succeeds. A post-swap integrity
failure latches the tactical world and stops replication without charging
points or publishing noise.

The nested wire bounds are explicit: snapshot v1 uses a 314-byte header,
148-byte actor (including five 12-byte combat-equipment records and 44 bytes of
render presentation, plus signed 16-bit bleeding and unsigned 16-bit equipped
hand-kit points and an eight-byte medical-service descriptor), and 7-byte door
record for a 617786-byte generic maximum.
Delta wire v1 permits 10243 generic events, publishes ambient-light changes, and
coalesces all changes to one actor into a single full actor-update event. A
same-turn-serial phase change is one exact 43-byte turn event. The
co-op envelope uses inner tactical wire v1, caps a world at 256 actors, 1024
doors, and 2563 delta events, and bounds the baseline payload/envelope at
45626/47238 bytes and delta payload/envelope at 54109/54181 bytes under the
public 64 KiB ceiling. Tactical intent wire v1 has
an exact 72-byte header, 26-byte maximum payload, and 98-byte maximum record.
First-aid kind 10 carries only a six-byte exact patient identity; command
journal v4 appends `BeginFirstAidCommand` as tag 35 and `SwapInventorySlotsCommand`
as tag 36; `TransferInventoryItemCommand` is tag 37 and
`AuthoritativePickupWorldItemCommand` is tag 38 and
`AuthoritativeDropInventoryItemCommand` is tag 39. Inventory kind 11 carries
two slots and an independent private revision. Transfer kind 12 adds an exact
recipient and that recipient's private revision. Pickup kind 13 adds an exact
ground-item incarnation, empty destination pocket and private revision. Drop
kind 14 carries only the source pocket and private revision (10 payload bytes).
Global session protocol remains
v14; client and server executables are rebuilt together during development.
The service descriptor extends the public actor
suffix. Owner inventory has a separate bounded 6,480-byte
maximum replacement frame, sent only to the current controlling peer. It also
supplies location-only hints for up to 128 discovered ordinary loot piles within
12 tiles of the selected merc, on the same floor. A click on a
marker walks the merc there, and picks the top item up once the merc stands on it. A cross marks a pile containing ordinary medical supplies
with remaining points. Hidden and owned piles are not revealed by this view.

Same-connection tactical resynchronization is implemented. When a
client detects a delta-sequence gap, payload-checksum mismatch, state mismatch,
replica rejection, invalid envelope, or rejected baseline, it retains the last
committed view, freezes input, and sends an authenticated, exact 88-byte
self-only resync request. The server answers on the same socket with a fresh
baseline and requires its normal ACK before play resumes. Across rotated
replacement-baseline retries, the server validates the last committed
checkpoint rather than a rejected staged baseline. Admission, socket, identity,
actor assignment, the authoritative command cursor, pending commands, and
receipt history remain intact. A bounded connection-scoped ledger records only
baselines and deltas successfully handed to transport. An exact late ACK may
advance committed recovery evidence without changing the current phase or
staged send; monotonic send ordinals prevent equal-revision regression. An
accepted resync request purges the prior sent-proof set after validating its
committed checkpoint. Exact cursor reconciliation clears an outstanding
command only when an unchanged cursor proves it unconsumed; otherwise its
causal lock survives baseline ACK until retained Queued and terminal receipts
replay within the same tactical world. A newer-world baseline adopts its
authoritative cursor and retires any old-world lock; a late old-world receipt
is then idempotent. A reconnect baseline waits behind a retained pending
command so its causal receipt can drain, while same-connection resync remains
baseline-eligible with that lock intact. Three failed replacement baselines
close the connection. Reconnect remains transport-loss recovery. Focused,
integration, and real-socket tests cover the implemented recovery path.

The six co-op translations that reuse legacy command shapes (end turn, move,
face, stance, stop, and reload) carry
`TacticalCommandAuthorityPolicy::DedicatedCoop`. Only `NetworkPeer` or `Replay`
may carry that policy, and simulation-command journal wire v1 preserves it when
playback substitutes replay provenance. Execution repeats the live world and
controllable on-foot actor checks and, during combat, the player-turn,
no-pending-action, and no-interrupt checks; end turn also rechecks its exact
next team, while reload repeats its weapon/ammunition/chamber/AP validation.
Default `Legacy` commands retain established replica and system behavior. Aimed
fire remains on its separate strict synchronization-source resolver.

The server independently enforces one pending command per peer. An exact-next
pipelined command receives a non-consuming `InvalidCommandSequence` receipt and
may be retried only after the earlier command becomes terminal; it never reaches
gameplay or advances either cursor. Exhausting the global authority sequence is
instead a consuming `AuthoritySequenceExhausted` reason 20. The server stays
active long enough to flush that terminal receipt, and the client records its
exact cursor/history before failing and closing the unrecoverable connection.
Every accepted reservation also captures the coordinator's main-thread pump
frame. A configurable nonzero deadline defaults to 3600 frames. If no terminal
receipt arrives by that boundary, the server pump result identifies the exact
peer and command and fail-stops tactical authority without removing the pending
obligation, advancing its cursor, or fabricating a result for work the engine
may already have applied. The world-drain loop advances the same watchdog, so a
disconnect or unload cannot leave reconnect/admission recovery waiting forever.

An installed-data process certification is registered with CTest when both explicit
CMake cache paths `JA2_COOP_INSTALLED_SMOKE_EXECUTABLE` and
`JA2_COOP_INSTALLED_SMOKE_DATA_ROOT` are configured. It is absent from the
default test graph and currently POSIX-only. The serial harness
selects free loopback ports and private temporary server/client/run roots,
creates a campaign, waits for the client's stable Ready marker, captures its
private 224-byte credential, restarts an independent client on the same state
root, and requires the credential to remain byte-identical at Ready. It then
cleanly stops the still-worldless server through SIGTERM, requires the final
checkpoint and zero exit, then resumes that checkpoint and starts two
independent clients concurrently. A separate bounded tactical deadline covers
both installed-data client cold loads and the starter-actor arrival window. The
harness requires the server's playable-tactical-world marker plus each
client's exact-map-verified, committed-assignment, and tactical-presentation-
ready markers. Dedicated hosts suppress interactive Help overlays
without changing save-owned Help preferences, so first-entry Help cannot block
the server-owned helicopter arrival while waiting for nonexistent local input.
They also take the existing immediate helicopter-skip insertion path instead of
making authoritative actor arrival depend on a presentation-only cinematic.
The harness then restarts client B with its original private state and requires
the same credential, tactical world/map, assigned baseline, and presentation
readiness while client A and the server remain running.
The active-world server then rejects an unsafe cold
checkpoint and exits with its documented failure status. Both clients must
report connection loss and remain alive across repeated automatic retries,
without claiming a restored connection or publishing another Ready marker;
no tactical persistence
is claimed. Installed configuration/content metadata is
fingerprinted before and after, child process groups are deterministically stopped, and temporary state
is removed unless diagnostic retention is explicitly requested; installed data
is never used as writable process state.

The same script accepts `--gameplay-client-executable` to extend that lifecycle
with actual movement. Explicitly rebuild the optional `full_engine_coop_installed_client`
target alongside `JA2_ENGLISH` after code changes and pass its absolute executable
path: that test target is excluded from the default build. This separate test executable
runs the normal installed client, including campaign loading and rendering;
its local stdin driver uses the existing roster/terrain-click controller and
ordinary network intents. It adds no command interface to the shipped game or
server. The harness moves an assigned actor on client A and then on B, waits
for both replicas to reach the exact destination with matching position and
AP, and verifies the moved state again after B restarts. An Applied receipt
alone is insufficient: native movement must finish. The default script run
without this option retains its lifecycle-only coverage.

Add `--verify-transfer` to give and return an existing ordinary ammunition stack
between nearby mercs controlled by one client. This uses the real controller,
requires both private inventory revisions to advance, checks exact whole-stack
summary conservation and both clients' public state, and restores the original
loadouts. It also checks the native 2-AP cost for each actor when the action stays
in one combat phase. This does not certify hidden object graphs or the transfer
panel's mouse-input path. No items are injected and a gameplay rejection fails
the check without replaying it. `--transfer-timeout-seconds` defaults to 60.

Add `--verify-loot` to correlate each client's copied nearby-loot render model
with its current owner-private inventory and both public replicas. This issues
only read-only observations and retains `loot-evidence.json`. Empty or entirely
offscreen marker lists do not certify a nonempty view; this check does not claim
pixel rendering, mouse interaction or pickup. `--loot-timeout-seconds` defaults
to 30 and is capped at 300. It requires the gameplay driver, but not firing.

Add `--verify-drop` to drop one existing ordinary pocket stack and recover that
exact ground-item identity into its original slot. Both replicas must agree on
the actor state; private source/ground summaries and nearby-loot markers must
change coherently, then return to their original contents. Native AP costs must
be positive and equal when both actions remain in the same combat phase. This
uses the controller, not physical X/P key presses, and certifies exposed summary
conservation and the copied marker model, not opaque object graphs or pixels.
No items are injected and a refusal fails without replaying the action.
`--drop-timeout-seconds` defaults to 90 and is capped at 300; the gameplay driver
is required.

Add `--verify-fire` to check one native firing action after the movement and
reconnect checks. The test-only driver uses the existing targeting controller;
both clients must observe ammunition consumption with matching current hand
and AP state, beyond the terminal Applied receipt. It then waits for both
replicas to agree on current shooter/target state and a cleared native command
block before stopping the server. This narrow check does not require a hit or
claim that every projectile effect has finished. Add `--verify-reload` together with `--verify-fire` to
require a subsequent native reload to increase that shooter's primary-hand
ammunition on both replicas. It uses existing reserve ammo; a chamber-only
action or unavailable reserves cannot silently pass as a magazine refill.
Add `--verify-turn-cycle` alongside `--verify-fire` in the gameplay-driver run for one shared-team EndTurn
and explicit serial-bound interrupt passes. It requires both clients to agree
on a stable ordinary player combat turn at least two turn serials later, with
fresh revisions and cleared command gates. The full installed lifecycle passed
this check on 2026-09-05 (turn 4 to 7, one explicit interrupt pass); see the
[multiplayer evidence record](MULTIPLAYER_ARCHITECTURE.md#installed-turn-cycle-evidence).
That run predates the medical wire change and does not certify first aid or
active-battle persistence.

The client now has a bounded JA2 static-map and actor viewport plus
adapter-owned native TEAM chrome. The radar, the overhead map and the message
lines are stock's own code, on the client's copies of the replicated people and
lines. The TEAM chrome now shows an authority-copied controlled roster:
names, AP, simple life/breath bars, static portraits with neutral silhouettes
for unavailable artwork, and bounded
primary/secondary hand condition/jam indicators. Six actors are visible at a
time, and clicking a visible entry selects that exact assigned actor; this is
an ownership view, not a reconstructed strategic squad. Hostile people are
limited to records admitted by the server's shared team-public
`SEEN_CURRENTLY` visibility gate. Terrain clicks and targeting clicks pass only
through the isolated co-op translator described above; door-mode clicks select
only exact adjacent public door records, and all modal feedback stays in the
same native status strip. Client-side send failures are shown there in red and
cannot masquerade as authoritative receipts or survive into a later tactical
world. These visuals do not
invoke the legacy TEAM/SM panel, animated faces, full inventory,
clock/town, cursor, mouse regions, or tactical mouse handlers. The
complete interactive tactical interface, per-peer visibility/fog, dynamic world
effects, renderer-facing door proxies, and animated face/gear overlays are not yet present.
The five-slot public combat-equipment projection and owner-only carried-slot
summaries are not full inventory objects. Hiding
opposing markers on the logical plot is presentation only: the actor table still
shows every record that passed the server's public-current-visibility gate,
including non-player actors. That shared-team gate is data minimization, not a
complete per-client fog-of-war or confidentiality system.
Strategic mission/session control is limited, and there is no TLS or public-host
authorization. The opt-in process smoke certifies lifecycle, Ready, same-epoch
credential continuity, final checkpoint/resume, one actual tactical-world start,
and two clients verifying the exact map, committing assigned baselines, and
reaching renderer-ready tactical presentation against one local installed data
set, live tactical client restart, and client recovery status after server loss.
Without the optional gameplay client it submits no gameplay action; with it,
the additional certification covers A/B movement and restored moved state.
This is not a full playthrough, broad interoperability matrix, or soak.
Use client and server executables rebuilt together, with matching installed data,
on a trusted LAN/VPN only. Co-op is still in development; old wire formats and
credentials are not a compatibility commitment. Use fresh private client-state
directories if a stored credential is rejected, preserving the old directories.
The native server checkpoint format is unchanged. In particular, the current mission entry accepts only an
exact untouched initial campaign (including an empty cold resume) or an exact
prepared-initial resume with the complete four-mercenary in-transit roster and
matching delayed-arrival events. A cold established strategic checkpoint with
at least one valid on-foot squad mercenary may resume byte-preserved at entry.
Once a client is campaign-ready, the server enters the canonical hostile sector
occupied by such an actor; vehicle bodies, drivers, passengers, and non-squad
duties never enter the direct-control ACL. A peaceful-only established campaign
stays connected and worldless in strategic idle. At the first committed exact-
victory observation with the gameplay/dialogue/timer hazards clear, the server
immediately stops admission, reconciles Ready peers away, and discards queued
inbound work, so new ACKs or intents cannot starve the return. On the next
committed frame a pure decision rechecks the evidence: regression restores
`Playable` and same-epoch admission, stable evidence waits for the fresh
assignment/receipt/replication boundary, and only then does the server cold-
unload through JA2's normal sector-temp/`TrashWorld` path. It drains the tactical
server, commits a required strategic checkpoint, supersedes campaign transfer,
and only then reopens admission. Native unload owns removal of tactical-only
temporary schedules, and the required cold checkpoint verifies that none survive.
Dedicated co-op suppresses the interactive auto-bandage prompt at victory. This
is one automatic hostile-sector enter/return policy, not a general replicated
strategic map or mission selector. Ambiguous or partial initial states fail
closed rather than being repaired.

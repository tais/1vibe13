# Server-authoritative co-op completion

This is the ordered implementation and acceptance checklist for playable co-op,
not a declaration that a milestone, alpha, or the complete campaign is finished.
This checklist tracks the requested implementation, not separate requests to
authorize each item.

The dedicated host owns gameplay. Clients present authorized state and submit
intent; enabling client-local tactical or strategic simulation is not a shortcut.
The existing legacy multiplayer path remains separate. PvP has **not** been
migrated to this authority model, and this work is not equivalent to existing
legacy multiplayer or proof that all possible desynchronization is eliminated.

## Current implementation (2026-09-28)

Native scene PR [#878](https://github.com/tais/1vibe13/pull/878), shared
scene/protocol PR [#879](https://github.com/tais/1vibe13/pull/879), and bounded
client callback PR [#881](https://github.com/tais/1vibe13/pull/881), server
listener PR [#883](https://github.com/tais/1vibe13/pull/883), native-arrival
PR [#884](https://github.com/tais/1vibe13/pull/884), and content-identity
PR [#885](https://github.com/tais/1vibe13/pull/885) have merged after
all 15 checks passed. #881 merged as
`4d4a06870a1fbf75942035c25f444d77b67614c0`; #883 merged as
`d73c472294bf3fef2f04471f2ee953a859dbdac8`; #885 merged as
`0d96882fc53e6f6a4754491cace0f969968a5967`. #884 merged after its
corrected Windows/Linux checks passed as
`588ef151b1441104ebae716d252d45f5c3e998cb`.

- [#880](https://github.com/tais/1vibe13/pull/880), `07bff6b84`, isolates the
  passive campaign core, current observations and exact request/receipt handling.
  Six focused checks pass after rebase; transport and controls remain separate.
  Its Windows real-socket fixture subsequently crashed without a symbolized
  trace. A local 512 KiB thread-stack diagnostic reproduces an overflow in
  coordinator startup; heap-owning the two large fixture coordinators reduces
  frames by 247,744 bytes each and makes that diagnostic pass. Normal socket
  coverage passes again. All 15 corrected-head checks, including Windows,
  passed before merge as `138a5abbf2d8d493566109af30b26a9f26579c17`.
- [#882](https://github.com/tais/1vibe13/pull/882), `805839525`, connects seven
  campaign observations/results and three request types to the passive client.
  Socket tests cover nonleader travel, hiring and scene Skip, leader-only time,
  duplicates, ordering, directions and widths. It is now based on development
  after #880 merged. Its complete final Debug build and six focused checks pass,
  including architecture (208.17 s), both bounded-callback tests and the corrected
  socket fixture. The transport also passes integrated strict ASan.
- [#883](https://github.com/tais/1vibe13/pull/883), `406e5f084`, adds authenticated
  server bindings with a coordinator opt-in for mutation requests. Disabled
  handlers reject the sender before an unsupported command reaches a sync-only
  coordinator. Four checks including architecture, isolated JA2 build, four
  integrated ASan checks and a guard-removal negative control pass.
- [#884](https://github.com/tais/1vibe13/pull/884), `91531bc99`, isolates native
  strategic time, adjacent on-foot travel and arrival decisions. Shared native
  prebattle preparation/deployment/retreat code preserves gameplay decisions;
  arrival choices remain explicit and unsupported choices remain pending. The
  event queue commits departure events atomically without changing existing
  node identities or equal-time FIFO order. Established paid AIM flights retain
  their ordinary native arrival path. The isolated application and 226 macOS
  CTests passed, as did 29 integrated ASan cases. Windows/Linux CI then found
  an FPE in the scout fixture: native morale reached campaign-progress divisors
  normally loaded from XML. The corrected fixture supplies all three inputs
  and asserts their nonzero native totals. All 19 arrival scenarios now pass
  normally and under ASan; three separate missing-input negative controls fail
  on ARM too. All 15 corrected-head CI checks passed before merge. Equal-time ordering
  and the independent arrival hold also retain passing negative controls.
- [#885](https://github.com/tais/1vibe13/pull/885), `422573756`, excludes only the
  exact root-level native diagnostic logs `Strategic Decisions.txt` and
  `DebugMessage.txt` from installed content identity. Classic asset archives
  contain historical copies which otherwise conflict with fresh writable logs.
  Gameplay shadowing and similarly named directories remain rejected/hashed.
  Normal, integrated ASan, architecture and two negative controls pass. This
  changes identity for manifests which previously included those log entries;
  mismatched existing manifests are not automatically trusted or migrated.

#880 and #882 have merged. All 15 checks passed on #882's final `805839525`
head before merge as `93e5b4121824f0ad52796f01f1fbfa156d8ff2fb`.

Server activation is now [PR #886](https://github.com/tais/1vibe13/pull/886),
head `216b5311d`, on current development. Its complete isolated build and all
226 CTests pass (191.25 s); the four runtime/application source files match the
matching installed qualification byte for byte. After #880/#882 merged, all 15
checks passed before #886 merged as `30fac932db6649f680fec389d546150d3f07c605`.

The server runtime integration originated as `50b4d8157` on preserved branch
`codex/campaign-runtime`, with prerequisite commits from #883, #884 and #885
and fixture correction `68c092186`. It publishes
current campaign observations, serializes time/action/hire requests, recaptures
observations after each mutation and orders them before terminal receipts.
Either ready player may act; only the time leader may control the clock. Native
scene/arrival/defeat holds keep networking alive without implicit choices. The
shipping Debug server builds; 225 non-architecture tests pass (143.51 s), and
the final architecture check passes (188.84 s). The passive client bindings and
native prerequisites merged before activation.

Installed qualification with that isolated Debug server and the integrated
normal client now passes: `ja2-coop-pending-hire-flight-y9zq30jv`. The nonleader
explicitly skips the first-battle scene, the server executes native consequences
while remaining paused until the leader resumes, and Grunty arrives at minute
2250 as actor `4:5`, group `30:30`, contract end 12300. Both clients agree on the
five-person roster and balance 13640 through save, cold Resume and reconnect.
All seven processes exit 0; installed inputs, source/private state and binaries
remain unchanged. Final generation 17 save SHA-256 is
`b9466ea2d0a00b25bfef648a99e72615166ec6e063e670e273647ff399626b55`.
This run is worldless and has a controlled-victory ancestor; it does not qualify
unseeded combat, two-player combat contribution, physical input or rendering.

Earlier isolated attempts exposed two real dependencies: #885's diagnostic-log
manifest fix and a legacy first-visit help dialog which prevented the map-screen
handler from reaching the shared scene. A read-only process sample established
`MapScreenHandle -> HelpScreenHandler`. The runtime activation now disables
local help dialogs on dedicated hosts without changing save-owned help bits.
The qualifier additionally waits for a coherent notice on both clients and
recaptures the held campaign before asserting stability or sending input.
Seven scene-helper tests and eight flight-helper tests pass. The readiness wait
alone did not fix the help-screen stall; the successful run includes both fixes.

Client campaign controls are now [PR #888](https://github.com/tais/1vibe13/pull/888),
head `6837bc1f2`, based on development in `native-opplist-expiry` on
`codex/shared-campaign-screen`. This slice adds live campaign status, leader time
controls, adjacent travel and explicit arrival/surrender/defeat/scene choices,
plus two-step AIM hire confirmation. Current revisions invalidate armed choices;
key repeats cannot submit again. It retains the existing passive tactical renderer.
The complete isolated Debug build and **228/228 CTests pass** (187.67 s including
architecture 187.66 s). All sixteen production/behavior-test files match the
previous qualified slice byte for byte; independent CMake/architecture/sanitizer
registrations were combined. ASan workflow coverage validates 160 executable
targets. Five prior integrated ASan UI policy tests and two negative controls
also pass. An additional architecture-only commit moves the identical checks
beside the passive-screen contracts, removing the demonstrated EOF conflict
with #886; architecture passes again (189.96 s), and simulated merges with the
runtime, wire and equipment branches are clean. After #882/#886 merged, all 15
checks passed before #888 merged as `181019f8852625dc1952db8255c9e6bc82c3b303`.
This is not physical-input or complete-rendering qualification.

The preserved combined branch `codex/campaign-integration`, head `27df29437`,
contains the runtime,
client core/wire/controls, bounded callbacks and both fixture corrections.
The complete Debug build and **228/228 CTests pass** (345.60 s, including
architecture 183.26 s). ASan target coverage, source linters and release-workflow
checks pass. This integration is local, not a merged development release.
A campaign-only opt-in probe was built against the same library set without
adding a shipping hook. Matching installed qualification now passes:
`ja2-coop-pending-hire-flight-02o2qo61` covers nonleader scene Skip, native
paid-hire arrival, save, cold Resume and reconnect. All seven processes exit 0;
installed inputs, ancestor/private state and binaries remain unchanged. Its
final generation-18 save SHA-256 is
`63c53654b3eeafa68fe7a10035a6a6e958f327294de566a6f04a5b0f7454434a`.
The matching `ja2-coop-hiring-33l__sz8` also passes: first Enter only arms the
nonleader's seven-day Grunty contract; confirmation debits $5500 exactly once,
creates one in-transit actor and converges both clients before a pending-hire
checkpoint. All three processes exit 0, and input/private state is unchanged.
Both native AIM screenshots retain identical offer and contract pixels; the
armed screen adds the correct confirmation. Separate input and completion
manifests record clean integration HEAD and unchanged application/probe hashes.
These captures qualify only the two shown framebuffer states. Seeded ancestry,
unseeded combat, two-player combat contribution, physical input and complete
rendering remain outside these passes. The desktop computer-use service cannot
start, so physical-input qualification is still open.

Checked native equipment construction is [PR #887](https://github.com/tais/1vibe13/pull/887),
merged after all 15 checks passed as `817b8e348799f0ca37bbdc92ceec4e834f6779b6`.
Native sorting runs on a private profile with quantity and
condition conservation, checked creation cannot omit failed/unplaced items,
and existing constructors retain their route. The isolated build and all 226
CTests pass (186.01 s), both native hiring tests pass under integrated ASan/UBSan
(1.96 s), and removing sorting conservation or checked construction independently
fails its native regression. Live gear offers remain disabled in that PR.

The next local slice is on `codex/campaign-hire-equipment` in `native-surrender`,
now head `b934e3c1b`, above checked-equipment integration `8c8ba17a7`. It includes
offers/controls `556955d2b`, ammunition regression `5d378f231` and the final
undefined-magazine guard `b934e3c1b`.
It offers validated original unpurchased kits, includes gear in the shared total,
and adds released-key G selection with fresh confirmation after any change.
Native payment/input tests pass normally (0.55 s) and under integrated ASan/UBSan
(1.15 s); architecture passes (182.29 s). The real native fixture delivers three
80-point medical kits and records the exact equipment/salary/deposit payment.
This is fixture evidence, not installed inventory or first-aid acceptance.
Installed two-client purchase/checkpoint qualification now passes as
`ja2-coop-hiring-2_6ozu3c` with a matching opt-in probe. The nonleader confirms
seven-day Grunty with equipment: salary $4000, deposit $1500 and gear $2115,
charged exactly once ($19140 to $11525). Both clients agree on actor `4:5`,
pending arrival 2250; all three processes exit 0. Input/source/private state
remains unchanged, and recorded binaries/scripts/checkpoint hashes were
rechecked. Final generation 4 save SHA-256 is
`d543b8be43a5565790238b15e54e08da9a6cd30402bd7f8ed4d19dd0f8238c62`.
Two native screenshots show the gear-inclusive price and confirmation; their
offer/price rows are byte-identical. Six negative oracle controls reject missing
gear, non-boolean flags and incorrect charges. The inherited final stdout label
says "no-gear"; the executed qualifier explicitly requires both gear flags true
and the full $7615 debit. The original log/script remain unchanged, and the
completion manifest records this label correction. Installed inventory contents,
arrival after this gear purchase, physical input and full rendering remain open.
Gear repurchase needs authoritative kit selection/repricing; paid kits are not
offered again for free.

Cold native Resume now independently passes as `ja2-coop-hiring-restore-g8nftcto`
using a separate read-only GameLoop observer linked against unchanged native
libraries from clean `556955d2b`. It reads the actual restored Grunty actor:
all nine original items retain their quantities and normal conditions; the
three spare magazines each retain their full fifteen rounds. Both clients
retain the paid pending hire and $11525 balance, and shutdown commits generation
7 with save SHA-256 `0a9fd8e9ac24f946384d192fa4fe602f0b9ccc9fe49f16a4de3dc8055f46be07`.
All three processes exit0; inputs/source/private state/binaries remain unchanged.
This is native observation with an instrumented server, not a shipping-only
server run. Loaded gun rounds, attachments, LBE contents, first-aid, physical
input and full rendering remain outside the proof. The earlier observer attempt
`i5m1jzm2` failed because it interpreted the ammo ObjectData union as item
condition; native CreateItem deliberately uses magazine capacity for ammo.
Its original files/evidence are retained. The corrected observer exports both
catalog capacity and actual rounds and passes eight negative oracle controls.

The gear slice additionally retains `5d378f231`'s real native transaction case:
three 80-point medical kits plus three fifteen-round magazines, full payment
and no duplicate charge. It passes isolated normally (0.56 s) and integrated
ASan/UBSan (1.07 s). A new malformed-magazine regression then demonstrated that
zero-capacity ammunition could be offered and charged while constructing an
empty stack. Checked preflight now rejects that catalog entry before creating
an actor or writing ledgers. The regression fails before the guard; both native
hiring suites pass after it (1.04 s normal, 2.03 s integrated ASan/UBSan).
The final shipping build and architecture pass on clean `b934e3c1b` (186.84 s).
Matching two-client purchase/checkpoint run `ja2-coop-hiring-671nv_ba` also passes:
one $7615 debit, both clients at $11525, one pending Grunty and clean shutdown.
All three exits are0; input/source/private state and recorded binaries remain
unchanged. Final save SHA-256 is
`58b52c6a38d442b7935b643a5f907ab82cf19a267ef6210f5b022233bea61605`.
Inputs/completion records are in `gear-final-01`; the preceding qualified
shipping binary was archived unchanged before this rebuild. The cold native
inventory proof above remains explicitly tied to `556955d2b`.


The normal AIM medical-supply route also passes on clean `b934e3c1b`.
`ja2-coop-hiring-cjn6k2os` hires Spider (profile19) with original equipment through
the nonleader's confirmed request: one $7783 debit leaves both clients at $11357,
with one pending actor `4:5`. Cold native Resume `ja2-coop-hiring-restore-fc9agafw`
uses a separate read-only observer and confirms all nine original items,
including a real Med Kit (item202) with100 supply points in slot14 and two full
six-round magazines. Both clients retain the paid actor, original four teammates,
contracts and funds. All six processes across the two runs exit0; installed
inputs, source/private state and recorded binaries/scripts remain unchanged.
Final generation7 save SHA-256 is `e835577e0d88364b11dd492c4074794c5255c8963405e848a5274800600aeb86`.
Five negative inventory oracles reject missing/spent kits, wrong catalog class,
unpaid gear and a substituted actor. The first medical restore helper stopped
before process launch because adapting a profile literal also changed its hash
width; the corrected helper validates the real source and nine fingerprints
before launching. Both versions and the failure log are retained. This closes
medical-kit purchase and cold persistence. Native flight arrival is now qualified
below; equipping through client inventory controls, treatment, physical input
and full rendering remain open.
Records: `medical-gear-01/qualification-completed.json` and `restore-completed.json`.

The equipment work is now split into two reviewable PRs. Server offers and the
zero-capacity magazine guard are [#889](https://github.com/tais/1vibe13/pull/889),
head `07dab6bff`, based on merged #887. All three files match the qualified
`b934e3c1b` integration. The complete isolated Debug build and 226 CTests pass
(185.77 s). The first full run had one history-write assertion in the existing
pending-hire death fixture; its cause remains unconfirmed and the failure log
is retained. Death/capture subsequently passed 20 runs each normally and 10
runs each under strict ASan/UBSan, followed by the successful full rerun.
No production suppression was introduced. All 15 CI checks passed before #889
merged as `a1e288c2ff981770ca5e569339ca20fbbeee5aab`.

Client equipment selection is [#890](https://github.com/tais/1vibe13/pull/890),
rebased from `839e538e0` to `573d0285b` on development after #888 merged. The
four changed files still match the qualified integration; range-diff confirms
the same single equipment commit. The prior application build and eight
focused/architecture checks passed (186.13 s). The rebased JA2 application and
all eight focused/architecture checks pass (189.93 s). All 15 CI checks passed
before merge as `0eca0c791af54ba3cba1b3ca8c7612e61cc6e0a6`.
Actual treatment remains open; the arrived kit is observed below.

Inventory codec foundation [#891](https://github.com/tais/1vibe13/pull/891),
head `5751c0d6f`, adds bounded typed owner inventory/ground summaries without
activating the stream. Four focused/architecture checks pass (188.47 s), as
does strict ASan/UBSan. A regression first proved that two incarnations of one
native ground slot were accepted; encoder and decoder now require strictly
increasing native slots. A separate padding-guard removal fails nine cases.
The corrected three source/test files were copied to the integrated checkout
only after verifying exact preimages and releasing the installed-run freeze.
The branch was rebased from `3cd54c30d` onto current development. The sole
conflict was the shared CI target line; inventory now has a separate build step
and preserves all campaign targets. All three codec/regression files remain
byte-identical. The rebuilt codec and architecture tests pass (189.19 s), and
ASan coverage validates 161 executable targets. All 15 exact-head CI checks
passed before merge as `aafef9ef3677c55ec786506157d87fe875f476ca`.
The superseded workflow was cancelled after the exact-head push.

The medical campaign's integrated battle-return attempt `ri9kemqz` passed
native victory history and unload/checkpoint, then failed cold-resume validation
because the full test client did not expose the gear-selection field required
by the paid-equipment observer. All six launched processes exited 0; 2254 source
files and eleven input/binary hashes remained unchanged. The failed evidence
is retained. The test client now reports the selection and binds it to AIM
input/capture, with strict typed validation; 651 helper tests and two focused
input-policy/codec checks pass. The complete rerun `_jdmbysl` now passes native
victory history, world retirement/checkpoint, shipping cold Resume and reconnect.
All seven processes exit 0, with all 2254 source and eleven input/binary hashes
unchanged. The paid Spider actor remains pending at minute 2250, alongside the
four original teammates and unchanged $11357 balance. Final generation 11 save
SHA-256 is `0e266bf7512d0e2c678654cf87c5d9bf9aa6e21da2a741a5428c733ebd71fa2e`.
The shipping-only native flight successor `ocr8bu3k` also passes: the nonleader
explicitly skips the first-battle scene, the leader resumes native campaign
time, and Spider arrives at minute 2250 as actor `4:5` in group `30:30`, with
contract end 12300 and balance $11357. Both clients retain that cohort through
save, cold Resume and reconnect. All seven processes exit 0; 2254 source and
eleven input/binary hashes remain unchanged. Final generation 15 save SHA-256
is `5468ddfbcef3f2e888e89a7a2a0858dac62ed6a120db36d9f992e32c610d66e1`.
This run uses the existing `JA2_VSYNC=0` presentation option for the dummy display;
the normal frame cap and native campaign-clock controls remain active. It does
not observe the arrived actor's private inventory contents. The battle ancestor
is still controlled, and unseeded combat, physical input, complete rendering and
first-aid treatment remain unqualified.

Shipping continuation `ja2-coop-medical-session-f2zrl8vv` now proves explicit
nonleader orders through A9→A10→A11→A12→B12→B13, with only the designated leader
advancing time. A separate A12→A13 request was rejected with
`NativeInteractionRequired` and left the squad in place. Both clients agree on
the five-person cohort, $11357 balance, native prepared B13 battle at minute
2744, and the nonleader's Applied Spread entry. The ordinary loader publishes
one tactical world with all five actors and disjoint 3/2 ownership; no enemies,
health, gear or events were injected in this continuation. Its ancestor remains
the controlled victory described above, and no combat outcome is qualified.

Spider's arrived private inventory retains the 100-point medical kit in pocket
14 and both six-round magazines. Queued shipping Tab/I/mouse controls select
Spider and the kit. One actual hand-slot click receives `GameplayRejected`
(command 1, reason 12); every private inventory remains unchanged. Native
inspection identifies the blocker: the otherwise ordinary, unchanged offhand
canteen is `IC_MISC`, excluded by the inventory object proof. The captured
frame shows Spider's real inventory and the kit's 100 points; it is one shown
frame, not physical-input or complete-paint qualification. No AID was attempted.
Both clients exit 0; the server exits 2 because active tactical worlds cannot
checkpoint. The last checkpoint remains generation 15 at minute 2250, so this
travel/entry is not save/resume proof. All frozen sources, binaries, installed
inputs and ancestor/private state remain unchanged through shutdown.

The resulting native regression fails on that exact canteen/kit preparation
before the fix. Plain miscellaneous objects now receive the same complete
ordinary-object proof while retaining trap, attachment, active-LBE/alternate
payload and exact metadata checks. World-control markers remain excluded even
if tagged as miscellaneous. Miscellaneous first-status values keep an unknown
metric instead of being mislabeled as condition or water points. Ten native
swap/transfer/pickup/drop checks pass normally (3.00 s) and under ASan
(4.77 s), including canteen stow/restore,
unchanged offhand conservation, stale offhand rejection and failure cases.
The architecture check passes (194.66 s); shipping binaries were relinked in
the existing build directory.

Installed continuation `ja2-coop-medical-session-9002vaqj` now verifies the
medical equip: after the same five-leg route and native Spread entry, queued
shipping Tab/I/mouse input moves Spider's 100-point kit from pocket 14 to hand
5. Command 1 is Applied and private revision advances 1→2. The existing swap
oracle verifies exact slot conservation, unchanged offhand canteen/ammunition,
and both clients' matching public hand. A screenshot confirms that shown frame.
An earlier capture request failed because replacement inventory cleared the
selected item; the operator verified that no input/capture occurred, selected
the new hand item, and captured once. The failed request remains in the journal.
This is real-time equip evidence, not combat AP, treatment, physical-input or
complete-rendering qualification.

That continuation later crashes with SIGSEGV during Barry's movement toward
the airport. The final move was accepted but never completed; no AID was sent.
The server exits -11, both clients exit 0, and all frozen source, binary, asset,
ancestry and private-state checks remain unchanged. Its last checkpoint is
still the original generation 15, so the route is not save/resume proof.
The native crash stack ends in `StateRegistry::handle`, which does not by
itself establish the original corrupting operation.

Sanitizer continuation `ja2-coop-medical-session-vmi3g6e_` repeats the same
shipping travel and Applied native entry with the existing strict-ASan server.
It stops at the first tactical frame: `ReduceStringLength` passes an assumed
1024-character capacity for `RenderTownIDString`'s actual 80-character buffer.
The formatter's final terminator writes outside that buffer into a retired
stack frame. This establishes a concrete memory-corruption bug; the relationship
to the later Debug crash still requires the corrected campaign run. The server
exits -6, clients exit 0, and all frozen inputs remain unchanged. Treatment and
the complete encounter remain unqualified.

The correction is [PR #892](https://github.com/tais/1vibe13/pull/892),
`54e1c3bd3`, developed in the reused, clean sector-label worktree on current
development. The native font/shortening regression fails before the fix and
passes afterward normally (0.62 s) and under strict ASan (1.15 s).
Arrays retain their actual capacity; pointer callers must supply it explicitly.
Shortening now copies only the bounded suffix in place, with no 1024-character
temporary, and rejects unterminated storage without mutation. Coverage includes
the actual 80-character caller, exact fit, tiny buffers, narrow pixel budgets,
literal percent signs, accented text, zero-width glyphs and 2000-character input.
The isolated shipping build and native/architecture checks pass (227.47 s),
as do source ratchets and sanitizer-target coverage. All 15 checks passed
before merge as `110e4e257fe1ba7c546600666de5f60f006b84d8`. The corrected installed
ASan replay has reached B13 with both tactical replicas ready beyond the former
first-frame failure. Barry also completes the exact movement leg that failed
in the previous Debug run; native radio animations continue without a sanitizer
error. The reused `build-asan-final` flags enable AddressSanitizer only; the
recorded `UBSAN_OPTIONS` does not establish UBSan instrumentation for these
latest native misc/word-wrap checks.

That replay, `2io7fx1d`, subsequently enters native combat. Spider reaches a
cardinal-adjacent tile with her real kit; Barry fires at an actually visible
hostile, and both clients record ammunition 6→5 and combat AP 77→55. A later
EndTurn and one serial-bound Spider interrupt pass are Applied, but the native
AI turn does not complete within 120 seconds or an additional 180-second
readiness observation. No EndTurn is replayed and no AID is submitted. The
server logs an AI move-to-climb deadlock; the compiled `JA2TESTVERSION` branch
sets a local debug-UI hold instead of invoking `EndAIDeadlock`. This is the next
reproduction/fix target; no live debugger flag value was obtained because the
OS denied attachment. The session closes with server exit 2 (active tactical
checkpoint unsupported), clients exit 0 and every frozen source, binary, asset,
ancestry and private-state check unchanged. The native combat shot is proven;
the turn cycle, treatment, combat outcome and tactical persistence are not.

[PR #893](https://github.com/tais/1vibe13/pull/893), `661b01267`, reproduces
that dedicated Debug hold through the actual native watchdog with two native
actors and a queued AI successor. Before the fix, three dedicated recovery
assertions fail while interactive Debug passes. Dedicated hosts now run the
existing `EndAIDeadlock` cancellation and actor handoff; interactive Debug keeps
its local inspection behavior. Both native cases, the isolated shipping build
and architecture pass (182.87 s including architecture), as do both integrated
ASan cases (1.14 s), source ratchets and ASan target coverage. This uses the
existing native-opplist worktree/build and root ASan build. Linux CI exposed a
coordinator fixture race: Dave's delayed hire broadcast could be mistaken for
Alice's next hire. A two-observer barrier fixes the reproduced 100 ms delay
negative control; all four focused native/coordinator checks pass (9.78 s).
All 15 corrected-head checks passed; the PR merged as `6244894b6ae94ba0b020aaa232bf6c644dabd5d9`. Both root shipping binaries were relinked before
the subsequent frozen-input replays. The native move-to-climb failure itself
and treatment remain unqualified.

Replay `mo9e3gae` reached real enemy fire: merc `1:2` fell from life 73 to 42,
with bleeding 31, beside Spider's 100-point kit. The attempted next move was
correctly refused because both before-states already showed enemy turn 2. The
operator helper lacked that phase check. A separate phase-aware helper now
waits through native AI and records exact interrupt passes using the existing
shared probe cursors; seven offline behavior checks pass. That stopped run
does not prove an enemy-to-player return or treatment.

Replay `vpj4fcc9` repeats native travel/entry and verified Spider equip. Her
first move to 20555 is Applied but stops at 20553. After stable ordinary control
and exact receipt verification, a distinct destination 18965 is GameplayRejected;
the original move is not replayed or claimed complete. No shot, EndTurn or AID
is attempted. Both runs close with server exit 2 (active tactical checkpoint
unsupported), clients exit 0, and unchanged source/binary/asset/private-state/
ancestry checks. The subsequent read-only trace in `qx_hi9j4` reproduces a
partial Spider walk from 17636 toward 20555, stopping at 20546. The distinct
follow-up to 18965 is rejected with native path cursor 30/30, retained final
20555, standing animation 1, delayed movement 1 and blocked tile 20547. AP 82,
breath 76 and no-AP/paused flags remain unchanged. This identifies the route
admission rejection; it does not prove the original tile-wait cause. The run
closes with the same clean immutable-input checks and tactical-checkpoint exit
limitation. The temporary trace is retained as an artifact and removed from ROOT
byte for byte; the ASan server is relinked without it.

Native carried inventory capture is [PR #894](https://github.com/tais/1vibe13/pull/894),
`82cfca2b2`. It adds exact-actor/world revision tracking, complete ordinary-object
fingerprints and typed stack totals, plus shipping linkage for the merged codec.
Unsupported graph internals remain untracked; ground context and runtime stream
activation remain separate. Native capture/codec checks pass (0.53 s), architecture
passes (199.93 s), and removing private flag hashing fails four assertions.
Its sanitizer build registration covers 162 executable targets; no additional
local sanitizer runtime pass is claimed. All 15 CI checks passed and the PR
merged as `a15095dc8708dd07a584245ea384db3ea94a77a9`. Runtime activation remains
separate from capture and does not relax active-battle checkpoint eligibility.

Reinforcement fidelity is [PR #895](https://github.com/tais/1vibe13/pull/895),
`0b7190f31`: an optional versioned 24-byte native extension captures the turn
counter, enemy/militia deadlines and backlogs. Present invalid extensions reject
before domain load; absent extensions retain the exact legacy conditional RNG
draws. Native disk-envelope/headless/runtime/eligibility tests and architecture
pass; bypassing exact restoration fails three checks. Its domain prefix is an
opaque fixture, so installed map save/load and active battle resume remain open.
All 15 CI checks passed before merge as `d32a2a8d18f4f931e80af8bcf8a5731e7d46627c`.

Server owner delivery is [PR #896](https://github.com/tais/1vibe13/pull/896),
`deb364487`: exact-owner staging waits for baseline ACK and public publication,
then publishes bounded private replacements before retained/transient receipts.
Lifecycle resets revoke tokens, and logical waiting still permits inbound ACKs.
Four focused suites including real two-client sockets pass (5.59 s), architecture
passes (206.54 s), and two independent ordering guard removals fail regressions.
All 15 CI checks passed before merge as
`0e3a04145e1c218cf9073ef15f36e8a79971ed54`. The merged reinforcement extension
and this stream do not alone activate owner inventory or battle persistence.

Passive owner inventory receive/cache is [PR #897](https://github.com/tais/1vibe13/pull/897),
`aaf5e183d`: it validates owner/session/world/baseline/actor/revision before replacing
bounded carried state; same-revision conflicts fail closed and lifecycle changes
clear the cache. Private replacements are handled before terminal receipts. An
actual socket loss during baseline/delta ACK sends becomes a resumable disconnect
without swallowing malformed-frame or allocation failures. Five focused suites
pass (6.50 s), architecture passes (311.81 s), two independent negative controls
fail as intended, and the ASan build covers 162 registered executable targets.
All 15 CI checks passed before merge as
`26585544bfefe23f362d484405802e9934c1c106`. Runtime activation, new inventory
verbs and UI remain separate.

[PR #898](https://github.com/tais/1vibe13/pull/898), `7128e64b7`, fixes a separate
native fence continuation bug: a stale cached fence cost could advance the route
and set a continuation lock despite no physical fence or pending jump. Native
preflight now checks the real fence and landing first, preserving reserved-landing
waits and existing pending jumps. The real-structure negative control fails twice
before the fix; native/headless/strict runtime, Debug ASan and architecture pass.
This is not evidence for the cause of `qx_hi9j4`'s original tile wait. The patch is
integrated into ROOT with one fixture isolation adjustment: the flat-route test
now temporarily removes the preceding traversal test's physical fence. Combined
native/headless/strict runtime/coordinator checks pass 4/4 (18.15 s), including the
merged #893 broadcast barrier. Shipping relinking has now completed with the
movement corrections below. All 15 CI checks passed before merge as
`8ae952f88e1676d7177df1d4eac01ba364e5c0e1`.

Native ordinary same-actor inventory swaps are in [PR #899](https://github.com/tais/1vibe13/pull/899),
`84ffd6247`. Placement, stack conservation, AP cost, equipment continuations and
post-mutation failure handling are native; a specialized idle-pose gate rejects
pending movement, traversal, attack and schedule work before retention and again
before execution. Six focused tests and architecture pass. All 15 CI checks
passed before merge as `6865727ffb59cb8829dbc5f158a25561c3e56c4f`;
activation through wire/server/host remains a separate dependent change.

Native schedule fidelity is [PR #900](https://github.com/tais/1vibe13/pull/900),
`7867f3427` (reviewed persistence delta `4bfbeec69`). The optional bounded SCHD section preserves the ordered schedule list
and allocator exactly, validates restored actor/event associations and replaces
reconstructed schedules without changing RNG or event state. Four tests and
architecture pass; its opaque-domain disk fixture does not prove installed
battle save/load. All 15 CI checks passed on the original head; a CMake test
registration conflict with merged #898 was then resolved by moving the identical
block. Rebuilt native schedule tests pass (0.54 s), and the new head merges cleanly
against the current base and all pending PRs. Fresh CI is pending. Tactical
checkpoint eligibility remains closed.

The reviewed passive checkpoint candidate is preserved at `e41038298` after
combining SCHD and PCVW. Its same-build shipping installed run `lmfxqcpp` passed
in 349.89 s: native creation, first client Ready, same-root exact-credential
reconnect Ready, clean strategic checkpoint, and cold-resume admission. All four
process exits were 0 and source, binary, harness, configuration and asset checks
remained unchanged. Actual client/server files contain CHKP/PGST/GRNG/RINF/SCHD/PCVW
at minute 1500 with 235 bounded profile labels. The passive client prepares this
owned projection without invoking native authority restoration. Nine integrated
suites and architecture pass. This qualifies strategic bootstrap/reconnect with
the combined codec; populated tactical schedules, ROOT static/proxy rendering,
legacy missing-PCVW refresh and active battle resume remain unqualified.
Publication waits for #900 and a fresh isolated rebase.

[PR #901](https://github.com/tais/1vibe13/pull/901), `5fa642fb4` (reviewed gameplay
delta `409d8a732`), fixes the native
long-route continuation guard. Overhead legitimately exhausts the 30-entry route,
then requests its next segment at cursor 30/30. The old guard rejected that
continuation; a real-pathfinder fixture reproduces the installed 20546/20555 stop
with delay 1 under both pathfinders. Only the safe ContinueMovement branch accepts
that exact sentinel and copies the fresh route before use; collapse/cowering and
other origins remain rejected. Three focused suites (5.30 s), strict local ASan
(1.00 s), and architecture (333.69 s) pass.

[PR #902](https://github.com/tais/1vibe13/pull/902), `317a042f0`, merged after all 15 checks
as `fc7f33921f3ddc7f90ae2279370c6fc16a503990`. It shares native move
readiness between admission and execution. It preserves ordinary steady aim poses,
rejects pending work and stale targets, checks native first-step AP cost, and
isolates admission pathfinding from campaign RNG and shared path scratch. An
explicit replacement move safely releases a completed 30/30 delayed route only
after execution revalidation. Native/host tests and architecture (415.12 s) pass;
four independent negative controls fail as intended. Both movement changes are
integrated in ROOT. Six integrated suites pass (7.95 s), and the three native
movement suites pass under ASan (4.76 s). The old combined fixture explicitly
clears its prior traversal continuation/turn lock while restoring the actor after
its independent idle-route assertions. Installed long-walk/combat qualification
is next; native tests do not establish arrival or an enemy-turn return.

[PR #903](https://github.com/tais/1vibe13/pull/903), `29e77e542` (reviewed gameplay
delta `aea30b266`), removes an unused
unconditional path-cursor read from native animation initialization. A test-only
array-bounds-instrumented translation unit reproduces the old read at cursor
30/30; real standing, cowering and recovery transitions pass after removal.
Seven focused suites and architecture (312.92 s) pass. ROOT shipping binaries
are relinked with this delta; its native fixture passes normally (0.78 s) and
with ASan plus array-bounds (1.81 s). Production remains ASan-only. The new
installed continuation `qv9bf3zg` freezes 2259 source files, 11 helpers and both
shipping binary hashes in `movement-recovery-01/fix-inputs.json` and starts from
the preserved paid medical flight. It completed five native travel legs and B13
entry, then its first kit-to-hand swap was GameplayRejected. No movement, fire,
end-turn, interrupt-pass or aid followed. Both clients exited 0; the server
returned 2 for the unsupported active-world checkpoint. All source, binary,
asset, private-state and ancestry checks remained unchanged. This is a rejected
inventory action, not passing movement or medical evidence.

A separate diagnostic continuation `74uk31bb` freezes the same sources plus two
read-only, environment-gated trace additions. They record private revision,
native orientation/animation readiness and existing ordinary-object fingerprints
without changing acceptance or gameplay state. Its trace is temporary and is not
part of a published fix. The first ordinary kit swap succeeded, with native
current/desired direction both 2 and all readiness/object proofs valid. This does
not explain the earlier rejection. Spider then reached grid 20555 from 14415 on
both replicas with Applied command 2. The first 45-second oracle timed out while
AP was 80 versus the initial 82; a later read-only observation of the same command
passed every unchanged original predicate, including exact centered stable
coordinates and AP 82. No move was replayed. Five moves ultimately passed the strict arrival oracle across both peers:
Spider 14415→20555→18965→17375 and actor 1:2 24557→20554→18964.
The next move, peer 1 command 3 to 17374, was explicitly GameplayRejected with
unchanged grid/AP. Further inputs stopped; no fire, end-turn, interrupt-pass or
aid was submitted. Both clients exited 0 and the server returned the expected
unsupported-active-checkpoint status 2; all immutable checks passed. No first-aid
or whole-campaign success is claimed. The two temporary trace sources were then
restored byte-for-byte; the production ASan server relink passed and all 2259
production source hashes match the pre-trace manifest.

The next diagnostic build integrates reviewed default-off native MOVE tracing
from `abb145d19`, with an independently reviewed three-file ROOT graft. It records
the existing admission/readiness/path-start rejection stage without altering
acceptance, receipt reasons, pathfinding calls or command ordering. ROOT's shared
decision gate and broader medical/stop behavior are preserved. Its isolated
native/host suites and architecture pass. ROOT shipping relinks pass, and the
integrated native/host tests pass normally (2/2, 0.90 s) and under ASan (2/2,
1.40 s). Continuation `y276o7ke` froze 2262 sources, 13 helpers and both binary
hashes. Five travel legs, native entry and the ordinary kit swap passed. Spider's
first move 14577→20555 passed the unchanged strict oracle after read-only AP
recovery observation of the same Applied command 2 (81→82); no replay occurred.
Command 3 toward 18965 stopped at 19760 when native combat began and exposed
enemy 270:45 at 18972. The route remained unqualified: native combat entry
explicitly stops active routes. After fresh combat-state checks, new short moves
passed for both owners: Spider 19760→19761 (AP 82→74), actor 1:2 19245→19246
(AP 84→76). The next Spider move, command 5 toward 19584, was GameplayRejected
without position/AP changes. The trace reports `admission/non-idle-pose`, native
WALKING, route 0/0, final destination equal to current grid 19761. Subsequent
read-only observations retained that state.

Source inspection identified the completed-route mismatch: Overhead clears the
route to 0/0, then the enabled `NO_STANDING_ANIM_ADJUSTMENT_IN_COMBAT` policy
retains locomotion to preserve restart costs. Move readiness's existing
`completedLocomotion` branch incorrectly requires a nonzero route size. A native
regression now drives actual Overhead arrival and both native pathfinders. The
reviewed fix `7166ae51c` admits only the exact centered, empty-route, native
retained-pose policy boundary; it preserves running restart costs and rejects
partial routes, pending work and insufficient AP. It is integrated in ROOT,
with combined diagnostic/fix publication following #902. No fire, end-turn,
interrupt-pass or aid was submitted in this run. Both clients exited 0; the
server returned unsupported-active-checkpoint status 2. All source, binary,
asset, private-state and ancestry checks passed; the operator exited 0. The run
retains seeded ancestry and does not establish first aid, full battle success,
physical input or paint qualification.

Read-only native tactical evidence is [PR #905](https://github.com/tais/1vibe13/pull/905),
`93fcd615a` (original reviewed collector `01a9a7d6c`). It records separate turn, actor, event, effect and continuation
evidence, including away actors, without ticking or changing state. It exposes
no combined checkpoint-eligible result and has no runtime caller. Seven native
suites (0.69 s), architecture (200.52 s), and sanitizer target registration pass.
Independent review found and fixed malformed item-stack dereferencing before
publication. Frame/package/transport drains and native save/load fidelity remain
separate requirements; tactical persistence is still disabled. The identical
CMake registration block was moved to avoid a pending schedule-test insertion
conflict; rebuilt native tests and architecture (239.30 s) pass.

Instantaneous runtime checkpoint evidence is [PR #906](https://github.com/tais/1vibe13/pull/906),
`90afc7bde`. A const diagnostic captures frame/tick identities and errors, message
queue/callback state, separate native/host command counts, tactical public,
private and receipt obligations, campaign delivery counts, and stored listener
lifecycle state. Missing sources, package-owned work and socket output remain
explicitly unobserved. It has no production caller, freeze or checkpoint
permission; existing drain, retirement and save/load behavior are unchanged.
Six real native/protocol suites pass (2.00 s), architecture passes (203.59 s), and
independent source review passes. Current-base, pairwise and aggregate pending-PR
merge audits are clean. These fixtures do not establish installed delivery or
tactical checkpoint restoration. Fresh CI is pending.

Runtime owner inventory activation is [PR #904](https://github.com/tais/1vibe13/pull/904),
`6fd93c4cf` (reviewed runtime delta `9f900dfca`): native private capture follows staging of the current public world
and precedes inbound processing/publication. The real two-owner transport fixture
checks privacy, baseline ACK, private-only replacement and terminal ordering.
The isolated commit was rebased onto merged #896/#897 with an identical
range-diff; shipping linkage, four focused suites (2.18 s), and architecture
(422.22 s) pass. CI remains pending. Wire activation, controller and panel are
separate dependent slices; carried summaries do not represent arbitrary item
graphs or ground inventory.

The identical CMake registration blocks for #901/#903/#904/#905 were relocated
to independent anchors; rebuilt focused tests pass, and all 21 pairs of pending
PR changes merge cleanly in a read-only local audit. Fresh CI is required for
each changed head before automatic merging.

Dependent isolated groundwork is preserved locally: inventory wire activation
`243d963e5`, controller `5df99789d`, and panel `380e530ec`. The panel uses copied
authoritative slot summaries, bounded native geometry/art, inspection/select/
swap/cancel, and no item/AP prediction. Four suites (1.09 s), architecture
(242.25 s), and independent review pass; stale choice and glyph negative controls
fail as intended. Controller slot-click-to-wire tests and separate geometry tests
do not prove queued SDL/OS input or painted UI. Publication remains dependency
ordered after #899/#904. Native first-aid extraction is now separately published.

The isolated native first-aid extraction is [PR #907](https://github.com/tais/1vibe13/pull/907),
`f796b82c6`, with a deliberately narrow idle-pose scope. Independent review reproduced false Applied results when native aid
animation mapping failed but the old idle surface remained loaded; startup now
must prove actual aid or an exact pending-aid stance transition and a valid
requested mapping. Post-callback identity checks precede all actor reads, and
partial startup failures quarantine the world before retained retries. Native
fixtures and negative controls cover those cases. On the actual merged base,
15 native/codec/inventory cases pass (2.67 s), architecture passes (205.85 s),
and independent review passes. CI is pending. Completed retained locomotion is still outside its
scope until an explicit Stop settles the actor; readiness integration is a
separate follow-up, not an installed first-aid qualification.

The reviewed movement delta and four-path native medical graft are integrated
in ROOT with raw preimage backups and exact delta checks. ROOT's 30/30 route
continuation repair and shared inventory readiness/fingerprint helpers remain
intact. Ten separately registered medical regressions are byte-identical to
#907's reviewed fixture. All 19 focused movement, host, medical and inventory
cases pass normally (3.73 s) and under ASan (6.40 s); shipping client/server
relinks pass and sanitizer registration covers 186 executable targets. The
installed client now has a bounded ordinary-controller STOP probe; it does not
normalize native state or claim queued/physical Screen input. Integrated
architecture passes (207.90 s); new installed treatment qualification is next. Artifacts and backups:
`../coop-artifacts/2026-09-28/retained-medical-root-integration/`.

Continuation `hopz3fii` (closed 2026-09-29 local time) froze 2263 sources,
15 helpers and rebuilt ASan server/normal client binaries. Five travel legs,
native entry and the queued Screen kit swap passed. Peer 0 actor 1:2's route
23432→20556 was interrupted at 21356 by native combat entry (revision 785→786,
WALKING→STANDING, exact center); its original arrival remains unqualified.
After explicit fresh-state diagnosis, new command 2 moved 21356→21355 with
strict two-replica arrival and AP 83→75. Command 3 toward 21354 was Applied
but stopped at old grid 21355, X=192870 instead of target center 190720,
Y=341760, AP still 75. Native Overhead reported a route ending one tile short.
The second arrival is unqualified and was never replayed. Source review traced
the likely gap to same-moving-pose initialization skipping first-tile geometry
when forceRestart is false; the new regression must exercise Overhead through
that next arrival, beyond the earlier dispatch-only proof. The combined MOVE
publication is held for this correction. No Stop, EndTurn, interrupt pass,
fire or aid was submitted. Both clients exited 0, server returned the expected
unsupported active-world checkpoint status 2, and every immutable input check
passed. This run retains seeded ancestry and no physical/paint qualification.

The combined correction is [PR #908](https://github.com/tais/1vibe13/pull/908),
`1fb7538e20317c8a5e010cec163e881fda2ed568`. Dedicated execution captures
accepted retained locomotion before route normalization and requests native
first-step restart while keeping the old pose for run-start cost accounting.
The actual Overhead regression now reaches two consecutive exact tile centers
for walking/running with both pathfinders, and checks one exact AP debit per
step. Disabling the new force flag fails 24 assertions; restored native/host
2/2, shipping link, architecture (287.56 s) and independent review pass.
Current-base and pending PR pair/aggregate audits pass before publication.
ROOT's exact two-path delta preserves all broader WIP; with the Stop regression,
19/19 tests pass normally (4.03 s) and under ASan (6.71 s), and integrated
architecture passes (305.78 s). Corrected installed run `jpiucr3o` is now closed
with all 2263 sources, 17 helpers, both binaries, installed assets and ancestry
unchanged. Five native travel legs, battle entry and the queued shipping inventory
kit swap passed. Two consecutive combat moves by peer 1 reached exact tile centers
(16576 -> 16735 -> 16576, AP 82 -> 71 -> 60); the second began in retained WALKING.
Ordinary controller Stop then returned both owners to STANDING without AP or
inventory changes. A native shot consumed one round and AP 63 -> 42 on both
replicas; no hit is claimed. Three native enemy-turn cycles returned stable player
control (serials 1 -> 4 -> 7 -> 10), each with one EndTurn and no interrupt pass.
These movement, Stop, shot and turn checks use controller/network inputs, not
queued Screen or physical input. The equipment swap separately uses queued Screen
input. The initial long route stopped at natural combat entry and remains
unqualified; a distinct eastward step was explicitly rejected as path-not-found.

A later move after firing exposed a separate unresolved case: peer 1 command 13,
from AIM_RIFLE_STAND toward 15455, was Applied but remained at grid 15779 off-center
(x 254869, y 251909), AP 24, animation WALKING_WEAPON_RDY (331). Both replicas agreed
across revisions 36974–38604 with no interrupt, outstanding command or phase change.
No command was replayed or issued after that failure. Enemy 270:45 reappears
on the exact stopping update (revision 36270), consistent with the deliberate
combat sighting halt in `haltForSightingUnchecked`; hidden native stop/pause/timer
fields were not observed, so the live cause remains an inference. Native sighting
halt -> ordinary Stop -> fresh movement is being tested without weakening the
partial-route guard. Evidence is
`coop-artifacts/2026-09-28/runs/ja2-coop-medical-session-jpiucr3o/` including
`raised-weapon-movement-failure.json`, the separate successful qualification files
and `session-outcome.json`. No mercenary was wounded and no AID was submitted;
treatment remains unqualified. Clients exited 0/0 and the active-battle server
exited 2 because tactical checkpoints are still unsupported. The operator exited 1
through cleanup before the manually queued close record ran; its exact signal
was not logged (`session-stop-audit.json`). This is not a
save/resume pass or complete medical/campaign pass. The seeded ancestor remains
explicit. A focused native raised-weapon reproduction now uses the existing
`native-attack-receipt-contract` worktree; ROOT remains untouched apart from this ledger.

Test-only commit `818295d48` separately proves actual native Stop transitions
retained WALKING/RUNNING to loaded STANDING for both medic and patient roles,
clears the out-of-AP marker and spends no AP/breath, including AP=0. Strict aid
then admits a sufficiently funded medic, while AP=0 still rejects medic cost.
All ten native medical cases pass (3.32 s); published #907 is unchanged. The
installed Stop helper passed independent review and four centered Stop commands
now passed in `jpiucr3o`; this does not claim mid-route recovery.

Automatic GitHub mutations were suspended when two worker turns reported
application network permission revoked. Local implementation/review continues;
GitHub publication/merge requires the ordinary authorized connection to return.
The same normal git/gh connection subsequently succeeded on read-only #900
status; the existing exact-head/15-check watcher resumed. No alternate network
route or relaxed merge gate was used.

The previous complete integrated build and **294/294 CTests passed**
(203.83 s), with all three applications and both installed drivers built.
That run covers the wider working tree, not the isolated activation branch.
The newer shipping runs below still explicitly retain their seeded ancestry;
none establishes unseeded combat, physical input or paint qualification.

The clean strict-ASan controlled victory run
`ja2-coop-controlled-victory-return-7kc0wuht` now **passes the complete path**:
native deaths and exactly one new A9 defense record at minute 1875, world
retirement, generation-8 checkpoint, automatic resynchronization of both
existing clients, shipping cold Resume and nonleader reconnect. All seven
processes exit 0; source/private state, installed inputs and binaries remain
unchanged. The four ordinary mercenaries retain their identities/contracts and
Grunty retains actor `4:5`, pending flight 2250 and transit contract end 13740.
Balance remains 13640 and the native world clock remains 112505 seconds across
cold Resume/reconnect. Final generation 13 has save SHA-256
`e13bcd7e144174c94f34cb7cb9e953c1faaf54576a4b35090cf50aa68b3af655`.
This is seeded native battle-return evidence, not unseeded combat or physical
input/paint qualification. The first shipping-only flight successor
`ja2-coop-pending-hire-flight-olwtbjuf` failed at the native first-battle
“Meanwhile…” dialog before arrival. All three processes exited cleanly and
immutable inputs remained unchanged. The shipping server lacked a handler
for this local cinematic choice; the event cannot be discarded because its
ordinary Skip path dispatches the Queen's strategic response.

The new native scene hold retains its definition, clock/world context and pause
lock. An explicit shared Skip is acknowledged first, then consumed once at a
later committed boundary before native consequences run. Time remains paused.
[PR #878](https://github.com/tais/1vibe13/pull/878) isolates the native seam
(`bcfa0c4e9`), unbound by default. Four native cases verify actual first-battle
troop creation, payment and arrival scheduling, stale contexts, subsequent
scenes and a partial native quest failure. Architecture boundaries pass
(183.98 s); strict ASan passes (part of 5/5 tests, 2.45 s). Removing either the
hold or the consequences fails the positive oracle; restored code passes.
The opt-in strict-ASan shipping successor
`ja2-coop-pending-hire-flight-viwmcyhu` now **passes** with the protocol-19
runtime/client integration: the nonleader receives the exact Applied Skip
receipt, native consequences run, and the clock stays at 112800 seconds until
the time leader explicitly resumes. Grunty arrives through the actual flight
event at minute 2250 as the same actor `4:5`, joins group `30:30`, and has native
arrival contract end 12300. Both clients retain balance 13640 and all five actors
through a generation-17 arrival checkpoint, shipping cold Resume and nonleader
reconnect. All seven processes exit 0; installed inputs, ancestor evidence and
private state, and binaries remain unchanged. The final generation-18 save has
SHA-256 `3f456bc33c526cce694625d233333e14643a5530452464762744b6195dff351d`.
This certifies the shipping scene/flight/restore path after the explicitly seeded
victory ancestor; unseeded combat, two-player combat contribution, physical input
and paint remain unqualified. The native and wire contracts are being submitted
separately from the wider runtime/client integration.
[PR #879](https://github.com/tais/1vibe13/pull/879) (`5a385c137`) isolates the
128-byte scene observation, serialized shared Skip and protocol-19 admission.
It retains checksum-validated retirement of old protocol 8/9 and experimental
14–18 reconnect records. Its complete isolated JA2 build and all 193 CTests pass
(183.18 s), including architecture boundaries; 13 integrated ASan contract/credential tests pass
(3.67 s). Removing either scene hiring exclusion or notice-lineage validation
fails the positive regression, and byte-for-byte restoration passes again.
The integrated checks now all pass: 293 tests in the complete run (65.94 s),
then the corrected architecture ratchet separately (204.21 s), with the added
hiring-exclusion case also passing. All three applications and both installed
drivers build. The shipping pass above used immutable pre-8/9-migration binaries;
those additional credential compatibility cases were verified separately.

[PR #880](https://github.com/tais/1vibe13/pull/880) (`0ff9c5f82`) extracts the
passive client campaign core from the larger integration. It retains coherent
clock, group, economy and offer observations, submits shared requests using the
current revisions, correlates exact receipts, and discards unknown outcomes on
reconnect without replay. Transport message registration, host publication and
controls remain separate from this core PR. It was initially stacked on #879 and is now rebased directly onto development
after that prerequisite merged. Its exact-head watcher requires all 15 checks.
Review found that an exact duplicate terminal receipt was rejected during
explicit session retirement. The regression reproduces the old failure for
time, travel and hiring. Retained private context now accepts only the exact
settled duplicate while all player-facing observations stay hidden; an
unrequested receipt still fails closed. Seven isolated client/transport/socket/
architecture checks pass (187.84 s), and six related integrated strict-ASan
checks pass (5.71 s). All three applications and both installed drivers rebuild,
and the complete integrated suite passes **294/294** (200.73 s).
The shipping flight evidence above predates this additional retirement fix.

Post-guard defeat `ja2-coop-controlled-defeat-return-gio7hzjy` and capture
`ja2-coop-controlled-capture-return-c42ji7l5` both pass all seven strict-ASan
processes, including native return/checkpoint, hot client synchronization,
shipping cold Resume and reconnect. The seeded-combat limitations still apply.
PRs #875, #874 and #877 merged after all 15 checks succeeded, as `47349ad7f`,
`4150679a1` and `1d05b5afd`. Battle PR #876 exposed an uninitialized native AP wound divisor in
its test fixture on Linux x86-64 and Windows; ARM did not trap. The fixture now
reads ordinary AP/BP defaults from its private VFS. Its corrected native test
passes normally (0.57 s) and under strict ASan (0.99 s); CI is rerunning at
`69008615d`. The production battle guard is unchanged by that fixture fix. All 15 CI checks
then passed, and #876 merged as `a987e256af03fc7120da8dbc38c2a7b0884d84b1`.

The traced normal run `ja2-coop-controlled-victory-return-1grd1ih4` restored
both existing clients, then correctly failed its independent history oracle:
fourteen incapacitated enemies produced fifteen identical native town-defense
records. The same duplicate history is present in the retained ASan checkpoint
`w6s8doyq`. Both ledgers were recovered from their native save sections with
source offsets and SHA-256 fingerprints in `diagnostic-native-victory-history.json`.
The qualifier now preserves the live history bytes before checking the oracle,
so rejected outcomes survive ordinary native temporary-file cleanup.

The additional ASan trace `ja2-coop-controlled-victory-return-9cri80wx`
identifies the remaining hot-load RNG consumption in
`AdjustToNextAnimationFrame`, called by native actor reconstruction. The random
idle-animation opcode can run with a saved, already-due idle counter. It now
skips choosing a new idle action while `LOADING_SAVED_GAME` is set, retaining
that counter and the exact campaign RNG state/consumption epoch. Separately,
`CheckForEndOfBattle` now owns a scoped re-entry guard: finishing incapacitated
enemies still runs their real death callbacks, but those callbacks cannot
repeat the outer victory history, morale or control effects. The new native
tests exercise actual animation interpretation and battle/death/history paths,
including ordinary live idle behavior, an unfinished battle and a later battle.
Both pass normally (0.71 s) and under strict ASan (1.92 s). The trace files were
restored byte-for-byte before the clean installed run qualified above.

Removing each guard reproduces its regression: the two-enemy native battle
writes three defense records, and saved idle reconstruction changes both its
counter and RNG consumption evidence. Restored fixes pass again in isolated
branches (battle 0.48 s, idle 0.60 s), with battle architecture boundaries
passing in 194.35 s. [PR #876](https://github.com/tais/1vibe13/pull/876)
isolates battle re-entry (corrected fixture head `69008615d`);
[PR #877](https://github.com/tais/1vibe13/pull/877) (`3e4906c44`) isolates saved idle
reconstruction and has merged. Both include the #875 CI prerequisite. All three applications,
both installed drivers and the headless dependencies build locally, and the
complete integrated suite now passes **288/288** tests (209.94 s), including
architecture boundaries. The clean strict-ASan installed run is
`ja2-coop-controlled-victory-return-7kc0wuht`; its eventual flight successor
may run only after every victory-return requirement succeeds.

The first music PR CI run passed its native music regression but failed an
existing coordinator test's immediate observation of shared-bomb reset state.
`GAMEOVER` is sent before the server clears the completed match. The dedicated
test observer now publishes the actual set size atomically and uses the
existing bounded wait for its clearing. A forced reset delay reproduces the
old failure and passes with the fix; omitting actual clearing still fails.
[PR #875](https://github.com/tais/1vibe13/pull/875) isolates this test-only change
at `56b4d0a85`. Music [PR #874](https://github.com/tais/1vibe13/pull/874) includes
that prerequisite at head `d908d3f03`; both have since merged after #875's prerequisite and all 15 checks passed.

The controlled fixture now also supports `--outcome victory`: it seeds only
enemy incapacitation after the same real Resume/time/battle-entry sequence.
Native battle completion owns deaths, history, control and world retirement.
The strict-ASan attempt `ja2-coop-controlled-victory-return-7ifgpaih` remains
**failed**. Fourteen native enemies resolved and the server committed its
post-combat checkpoint, but both clients rejected loading that checkpoint with
`PackageSaveStateError::RandomConsumed` (13). Exits were host 0, clients 2/2;
source/private state, installed inputs and binaries remained unchanged. This
does not certify victory return or pending-hire arrival. The failed checkpoint
is retained for isolated load diagnosis; no random-stream guard is relaxed.

The isolated trace identifies `PickRandomSongFromList` calling gameplay
`Random(4)` from `LoadSavedGameFromPathImpl`. Music selection now shares the
audio system's cosmetic RNG with ambient scheduling. The new native regression
discovers two-track playlists and verifies that repeated victory/quiet mode
selection preserves the exact campaign checkpoint and consumption epoch even
without an audio device. It passes normally (0.59 s), in isolation (0.49 s) and
under strict ASan (1.00 s); restoring the original gameplay-RNG call makes the
test fail. Architecture boundaries pass (187.71 s). Temporary trace edits were
removed, restoring both instrumented files byte-for-byte before the fix build.
The retained failed checkpoint now loads in a fresh shipping host and both
clients (`ja2-victory-load-fixed-_p1jsk3i`): all three exit 0 and the source state
is unchanged. [PR #874](https://github.com/tais/1vibe13/pull/874) isolates this
music fix initially at `cbae5f845`; its updated head and complete combined
victory-return evidence are recorded above.

The separate `full_engine_coop_installed_pending_hire_arrival.py` qualifier is
prepared to run an already-paid flight on shipping hosts after a qualified
controlled victory. It permits observations and scoped leader time controls, with a separate
explicit opt-in for a first-battle scene Skip by the nonleader. It requires exact
native arrival/contract/group/funds behavior, then saves, resumes and reconnects.
The shipping pass is recorded above; the ancestor's seeded-combat limitation
remains explicit.

[PR #873](https://github.com/tais/1vibe13/pull/873) isolates the actual native
paid-hiring transaction from runtime activation. It revalidates economy/quotes,
constructs the pending actor/event, writes exact salary/deposit/history rows,
and identifies partial failures that require fail-stop. Five isolated native
tests pass (2.29 s), architecture boundaries pass (182.23 s), and the transaction
test passes under integrated ASan (1.42 s). All 15 CI checks succeeded on exact
head `e3bf10f37`, and the authorized watcher merged the PR at
`b1d5a29aa5fb660dd12979c754a6dcfa9ac14c1d`.

The strict-ASan music-fix rerun `ja2-coop-controlled-victory-return-w6s8doyq`
remains **failed**: native victory/unload/checkpoint succeeds, but both existing
clients still encounter `RandomConsumed` during automatic resynchronization.
Fresh-process restore of the retained prior checkpoint passes as recorded above;
the subsequent `9cri80wx` trace identifies that second draw in idle-animation
reconstruction, as recorded above.
Host/client exits are 0/2/2 and all immutable-input checks pass. The flight
qualifier did not launch because its complete victory-return prerequisite failed.
All three applications and both drivers build with the music fix. The integrated
suite recorded 285 passing tests before interruption of its final architecture
check for the additional load diagnosis; this is not a completed 286-test pass.

The guarded background watcher merged both remaining September 27 PRs after
all 15 checks succeeded on their exact heads: prisoner Resume
[#868](https://github.com/tais/1vibe13/pull/868) at `a2f4f0ef0`, and native
knowledge expiry [#871](https://github.com/tais/1vibe13/pull/871) at `0abf5a75d`.

The controlled scenario keeps ordinary server Resume, leader time control
and nonleader A9 battle entry. Only then may the test-only entry host consume
one trigger scoped to the observed native world/turn. It seeds defender health
and lets native death cleanup and `CheckForEndOfBattle` produce the loss,
capture, history, sector control and held notice. The client must explicitly
acknowledge; the normal runtime must retire the world, checkpoint, resynchronize
both clients and support a fresh shipping-host Resume plus reconnect. This
runner now passes both defeat and capture under strict ASan, including shipping
cold Resume and nonleader reconnect. It does not qualify unseeded combat.

The first controlled defeat-return attempt `ja2-coop-controlled-defeat-return-5dpvaonz`
remains **failed**. Native loss history, the held notice, exact nonleader Applied
acknowledgement, native unload and the server checkpoint marker were observed;
the runner rejected the resulting roster before qualifying that checkpoint.
Its oracle had incorrectly copied pre-entry `inSector=false` into the expected
post-battle roster. Native `TrashWorld` deliberately retains player actor flags,
and save/load serializes them. `LoadSavedGame` then calls `UpdateMercsInSector`,
which clears them with no loaded sector. The validators now require historical
flags after live battle return and cleared flags after cold Resume, while
retaining false for the pending hire and transferred prisoners. World retirement is separately
checked through campaign phase, cleared client tactical controls and save headers.
All three normal executables and both installed drivers build, and all 284
integrated CTests pass (223.94 s). The updated native economy regression also
checks the retained flag without a loaded world.

The next defeat and capture attempts, `ja2-coop-controlled-defeat-return-ujiwjoay`
and `ja2-coop-controlled-capture-return-i2656nfv`, remain **failed**. Both passed
explicit acknowledgement, world retirement, new checkpoints and two-client
resynchronization, then resumed successfully on shipping hosts. Their cold
validator rejected the native flag clearing described above; every other
semantic value matched exactly. All six processes per run exited 0 and immutable
inputs matched. Corrected validators require that precise transition without
ignoring flags during same-host reconnect. Successful complete runs are recorded below.

The strict-ASan controlled defeat run `ja2-coop-controlled-defeat-return-ybn0q69t`
now **passes the complete path**. Starting at the paid-hire generation 4, it
enters native A9 battle, holds the real defeat/sector-loss notice for 12.05 s
(53 paired samples), observes the nonleader's exact Applied acknowledgement,
retires the world and commits generation 8. Both clients resynchronize with
cleared tactical controls. A fresh shipping host restores four native deaths
and Grunty's unchanged pending flight; a new nonleader process reconnects with
the same live identities and designated leader. Final shutdown commits
generation 13, at minute 1875 with balance 13640. All seven processes exit 0,
and source/private state, installed inputs and binaries remain unchanged.
Final save SHA-256:
`b2fa05d27b19cd95e0d10e00d9cac90dbcb4c59215e61fd1a25c1d491e8a4f27`.
The qualification scope is `seeded_native_defeat_battle_return`, with unseeded
combat, two-player combat contribution, victory, hire arrival, gear recovery,
physical input and painting explicitly unqualified.

The capture retry `ja2-coop-controlled-capture-return-725tmk23` remains **failed**:
its held-notice oracle treated a native group revision update (3 to 4) as a
replacement notice, although notice 2, the paused clock and world 1 were stable.
No acknowledgement was sent. Its shutdown correctly rejected a checkpoint with
the tactical world still active (host 2, clients 0); immutable inputs matched.
The validator now retains the exact notice identity/outcome/sector and requires
nondecreasing observation revisions, a paused unchanged clock, and the original
loaded world. A new regression covers that update and rejects revision regression,
notice replacement, time advancement, unpause and world retirement. All nine
controlled-runner tests pass. The full 284-test suite passes after the cold-flag
correction (211.63 s), and all four affected runner CTests pass after the revision
correction (0.47 s). The complete capture retry is recorded below.

The strict-ASan controlled capture run `ja2-coop-controlled-capture-return-cmr8ab2e`
also **passes the complete path**. Native loss moves Gary and Bull to the first
Alma prison while Kaboom and Vinny complete death cleanup. Grunty remains in
transit with arrival minute 2250 and contract end 13740. The shared capture and
sector-loss notice remains held for 12.07 s (53 paired samples), then the
nonleader's explicit acknowledgement receives its exact Applied receipt.
Native unload commits generation 8 and clears both clients' tactical controls.
A fresh shipping host restores the exact cohort, a new nonleader process
reconnects without changing live identities or leadership, and shutdown commits
generation 13. Minute 1875 and balance 13640 remain unchanged. All seven processes
exit 0; source/private state, installed inputs and binaries remain unchanged.
Final save SHA-256:
`7caab06c5ea61d1f53d0937510c032fb1d3d80c7b7a04c7ecde4d927e3d036f5`.
Its scope is `seeded_native_capture_battle_return`, with the same explicit
unqualified areas as the controlled defeat run. The independently verified
artifact index is `coop-artifacts/2026-09-28/controlled-battle-return-result-index.json`
in the parent project directory.

Repeat the controlled battle-boundary scenarios from the qualified paid-hire
save after building the installed entry/client drivers and shipping executable:

```sh
python3 tests/full_engine_coop_installed_controlled_battle_return.py --source-evidence /path/to/qualified/hiring-evidence.json --outcome defeat
python3 tests/full_engine_coop_installed_controlled_battle_return.py --source-evidence /path/to/qualified/hiring-evidence.json --outcome capture
```

[PR #872](https://github.com/tais/1vibe13/pull/872) isolates the actual native
friendly-group, employment/funds and AIM-offer readers from runtime activation.
Its native group/economy tests pass in the clean worktree (2/2, 1.02 s), as does
the architecture check (227.62 s). Both readers pass under strict integrated
ASan (2/2, 2.78 s), including malformed groups, stale handles, all 260 native
player slots, pending hires/vehicles, ledger mismatches and invalid prices.
All 15 CI checks passed on exact head `da9ea567e`, including Linux ASan and all
three applications on Linux, Linux ARM64, macOS and Windows. The authorized
watcher merged the PR at `2ecc858310192206b4fbfed044370675726f409d`.

PRs [#862](https://github.com/tais/1vibe13/pull/862) and
[#863](https://github.com/tais/1vibe13/pull/863) merged after all 15 checks
succeeded on each exact head. The native battle notice and shared contract
remain separate from the integrated runtime activation.

The actual-defeat run `ja2-coop-defensive-entry-ydttglmk` remains **failed**.
All four defenders died and both clients observed the same native defeat and
A9 town-control loss. The nonleader submitted Continue and Enter, but no exact
Applied receipt was observed before the server rejected its required checkpoint
because native dialogue was still active. No post-battle checkpoint is certified.
[PR #864](https://github.com/tais/1vibe13/pull/864) adds a bounded native exit wait
with admission closed and the full checkpoint eligibility check retained.
It merged at `dc5a73de2` after all 15 checks passed on exact head `44b79b447`.

[PR #865](https://github.com/tais/1vibe13/pull/865) isolates strict cold-resume
classification for traveling/wounded squads, exact paid pending hires and
completed native deaths. This includes the last living merc dying while a paid
hire remains en route. Three native/policy tests pass in isolation (1.02 s),
also under integrated ASan (1.36 s); isolated architecture checks pass (185.94 s).
The Linux ASan job exposed missing difficulty data in the real death fixture;
its corrected setup initializes the native progress divisor and SAM-sector
data. The corrected fixture passes isolated (0.53 s) and integrated ASan
(0.96 s). The corrected Linux ASan job passes. After resolving the independent
sector-label test registration overlap, the three native tests pass (1.54 s)
and all 15 CI checks passed on exact head `bbc7b5e1b`. It merged at
`9f41c6a0e`. An unseeded post-battle loss restart remains unqualified.

The subsequent run `ja2-coop-defensive-entry-fsc5t1cm` also remains **failed**.
Both players moved and fired; the nonleader declined surrender. Native gameplay
later captured the surviving defenders and published capture plus town loss,
but the server crashed in the tactical overlay frame before acknowledgement
(server -11, both clients 0). Source/private state, installed data and binaries
remained unchanged. A native regression reproduces a 50-character dialogue
sector-label buffer being overwritten by the formatter's assumed 60-character
capacity. [PR #866](https://github.com/tais/1vibe13/pull/866) now uses actual
caller capacity; the native regression passes normally (0.62 s), under strict
ASan (1.01 s), and in isolation (0.54 s). Isolated architecture checks pass
(186.58 s). It merged at `ea992efae` after all 15 checks passed on exact head
`31a73ceba`.

The diagnostic ASan run `ja2-coop-defensive-entry-zlogl1zx` stopped earlier,
during cold Resume: ambience restoration indexed the absent tactical tileset
(ID -1). It reached neither admission nor combat. That independent load error
is fixed in [PR #867](https://github.com/tais/1vibe13/pull/867), which skips
tactical ambience without a loaded world and checks any loaded tileset ID.
It merged at `fdedaaf6e` after all 15 checks passed on exact head `966446a44`.
The retry `ja2-coop-defensive-entry-59cgry3i` passed cold Resume and reached a
native defensive encounter, then ASan stopped it on a trait-label table read.
That run is **failed**, with no acknowledged outcome or cold checkpoint.

The installed travel seed had changed to old-style traits after native
profiles and actors had loaded new-style trait IDs. It now preserves the loaded
trait system and checks all seeded actor/profile trait IDs before checkpointing.
The old September 26 seed and descendants are retained as diagnostic evidence;
they must not qualify a completed campaign. The fresh ASan run
`ja2-coop-campaign-actions-w1pk7jyq` passes nonleader travel and explicit retreat,
leader-only time advancement, a matching peaceful A9 return on both clients,
and clean checkpoint generation 3 at minute 1870. Its save SHA-256 is
`0312891472911567f9c8315f7ddefc8336808f89759d81e88f21ae368cc83700`.
The shipping ASan hiring run `ja2-coop-hiring-2ysc22la` also passes: the
nonleader confirms Grunty `4:5`, both clients agree on one salary/deposit debit,
and his pending arrival at minute 2250 is saved in checkpoint generation 4
(SHA-256 `66da364a898d8924886b10da69c7aa602029d6a425aad441e9193ce3a8caba34`).
The fresh ASan battle-return run `ja2-coop-defensive-entry-ygo3sdns` failed:
both players moved and fired, but both clients aborted on an out-of-bounds
sprite depth-table read during animation. A finite-profile regression reproduces
the read under ASan; [PR #869](https://github.com/tais/1vibe13/pull/869) bounds
opaque, transparent and left-clipped lookups and passes all seven blitter variants.
The isolated renderer test passes (0.82 s) and architecture boundaries pass
(200.95 s). Native death, native capture and renderer
tests pass together under strict ASan (2.60 s).
It merged at `bf675a47c` after all 15 checks passed on exact head `4a439e4df`.

The retry `ja2-coop-defensive-entry-hhm4b87a` also failed, after both players
moved and fired. The server aborted (-6) when an enemy bullet replaced a window
structure and then dereferenced that freed structure in the following shield
check (`MoveBullet`, `LOS.cpp:7824`). Both clients exited cleanly and all source,
private-state, installed-data and binary fingerprints remained unchanged.
[PR #870](https://github.com/tais/1vibe13/pull/870) skips the stale-pointer path
after the native window swap. Its native fixture reproduces the exact ASan
use-after-free before the fix, then passes all eight orientation/direction cases
under strict ASan (1.01 s) and in isolation (0.49 s); isolated architecture
boundaries pass (184.48 s). It merged at `5d8cfb5ce` after all 15 checks passed
on exact head `d0c6ddd79`.

The retry `ja2-coop-defensive-entry-670giwri` remains **failed**. Both players
moved and fired; ordinary native turns reached serial 23 before ASan detected
a public-opponent knowledge table overread in `UpdatePublic` during expiry.
The server exited -6, both clients exited 0 and all immutable inputs matched.
[PR #871](https://github.com/tais/1vibe13/pull/871) checks the explicit forget
request before indexing the table with transient expired knowledge. Actual
native hearing and sight decay both reproduce the ASan error before the fix
and pass afterward (2/2, 1.11 s). Both isolated cases and architecture checks
pass (3/3, 181.03 s). All 15 checks passed on exact head `72c0695b4`; it merged
at `0abf5a75d`.

[PR #868](https://github.com/tais/1vibe13/pull/868) adds
read-only cold-resume validation for the first native Alma prisoner cohort.
It checks the real capture count, quests, unique insertion positions, completed
death cleanup, empty inventories and absence of squad/group membership while
preserving the exact paid pending hire. The fixture uses actual native capture;
the old classifier fails six positive cases. Four isolated native/policy tests
pass (1.17 s), three ASan cases pass (1.02 s), and isolated architecture checks
pass (190.80 s). It now targets the main development branch after #865 merged;
six native/policy cases pass after updating through #870 (2.27 s). All 15 checks
passed on exact head `346fb614e`; it merged at `a2f4f0ef0`. Controlled installed prisoner persistence passes
as described below. Acknowledged capture from actual combat remains unqualified.

At the user's request, repeated full-battle crash hunting no longer gates all
campaign persistence work. The alternative runner
`tests/full_engine_coop_installed_cohort_restore.py` starts from the qualified
paid-hire checkpoint and uses the test-only entry host's native death cleanup
or first-capture routines to create a controlled cohort. The normal runtime
must commit it; a fresh shipping server must restore it for two read-only
clients, preserve exact profiles/contracts/funds/clock/pending hire across
nonleader reconnect and commit another checkpoint. No tactical battle outcome
or acknowledgement is fabricated. Evidence explicitly excludes combat,
battle return, confiscated-gear recovery, hire arrival and physical input.
Ten runner checks pass, including corrupt cohorts, stale/mismatched identities,
contract/clock/fund drift, reconnect mutations and seed checkpoint rotation.
The strict-ASan controlled death run `ja2-coop-cohort-death-lbg90e8e` passes:
the native fixture committed generation 5, a fresh shipping host restored all
four completed deaths plus the exact pending Grunty hire, both clients agreed,
the nonleader disconnected/reconnected without changing identities, and normal
shutdown committed generation 9. Both paused holds retained minute 1870 and
balance 13640. All five processes exited 0; source/private state, installed data
and binaries stayed unchanged. Final save SHA-256 is
`85f2819d691a51c7d14f358e07b9cc97cdcc5572e20ea759d875a66b0512261e`.
Its evidence scope is `seeded_native_death_cohort_restore`; it does **not**
certify a combat outcome, loss acknowledgement or tactical unload.
The strict-ASan controlled capture run `ja2-coop-cohort-capture-oegxieho` also
passes the entire path: generation 5 contains two completed deaths, two native
Alma prisoners and the unchanged Grunty flight. A fresh shipping host restores
those exact profiles/assignments/contracts, both clients agree, the nonleader
reconnects with unchanged identities, and shutdown commits generation 9. The
clock remains at minute 1870 and balance at 13640. All five processes exit 0;
source/private state, installed inputs and binaries remain unchanged. Final
save SHA-256 is
`75b4a119f73f95dfad6ce925a76f94bc35a64fa75c75dc10309add7faa8451c5`.
Its evidence scope is `seeded_native_capture_cohort_restore`, with the same
explicit combat/acknowledgement/unload exclusions as the death scenario.

Repeat either controlled case from an immutable, successful pending-hire
`hiring-evidence.json` using the explicitly supplied source path:

```sh
cmake --build build --parallel 6 --target JA2_ENGLISH full_engine_coop_installed_entry full_engine_coop_installed_client
python3 tests/full_engine_coop_installed_cohort_restore.py --source-evidence /path/to/qualified/hiring-evidence.json --outcome death
python3 tests/full_engine_coop_installed_cohort_restore.py --source-evidence /path/to/qualified/hiring-evidence.json --outcome capture
```

For an ASan build, explicitly point `--fixture-executable`, `--server-executable`
and `--client-executable` at that build's binaries. Each run owns separate
private state; the source evidence/save and installed inputs must remain
unchanged. The seed checkpoint is preserved outside the rotating runtime slots.
Only native cohort persistence can pass here; the existing battle-return and
post-battle restore runners retain their stricter outcome/acknowledgement gates.

PRs [#857](https://github.com/tais/1vibe13/pull/857),
[#859](https://github.com/tais/1vibe13/pull/859),
[#860](https://github.com/tais/1vibe13/pull/860) and
[#861](https://github.com/tais/1vibe13/pull/861) also merged on September 27,
each after all 15 checks succeeded on the exact reviewed head. They cover
shared surrender requests, native interrupted-attack receipts, suppression
stance costs and authoritative stance affordability.

The integrated checkout now uses protocol **18** (snapshot 12, delta 11, SDK
0.3). Native defeat/capture callbacks retain their real outcome and pause for
an explicit shared acknowledgement. Either ready player may select Continue
and confirm Enter. Acknowledgement does not unload inline: the runtime queues
its receipt, drains tactical work and closes ingress before a later native
unload and the existing strategic checkpoint barrier. New native notices are
merged in [PR #862](https://github.com/tais/1vibe13/pull/862); their
portable shared contract is merged in [PR #863](https://github.com/tais/1vibe13/pull/863).
The executable activation remains in the integrated checkout.

The explicit-loss run `ja2-coop-defensive-entry-es9v8hht` remains **failed**.
Both peers fired once, then ended ordinary turns; the native game captured the
two remaining unconscious mercs after two observed deaths. The server published
kind 3 (capture), then stopped on the separate A9/Omerta sector-loss message.
All source/private-state, installed-data and binary fingerprints remained
unchanged; server exit was 2 and both clients exited 0. No acknowledgement or
post-battle checkpoint succeeded in that run.

The follow-up adds the committed contested-town control-loss flag to the exact
shared outcome, retires its earlier notice ID, and guards native unload calls
until explicit completion. It retains unrelated sector, mine and SAM notices.
Six native notice cases and status/action/time/client tests pass (10/10, 1.01 s),
also under strict ASan (10/10, 2.36 s). The separate `--finish-capture` qualifier
requires kind 3 plus visible sector loss on both clients, actual prisoners at
the configured initial Alma prison, their exact death/prisoner partition,
unchanged contracts/funds/pending flight, explicit nonleader acknowledgement,
cold checkpoint and synchronized return. It never qualifies a victory or an
all-dead defeat. Installed capture return and cold Resume remain unqualified.

All **283 CTests** pass after the prisoner-resume, sprite-depth, native
window-collision, knowledge-expiry and controlled-cohort changes (206.26 s,
`controlled-cohort-integrated-tests.log`). All three shipping applications and
both installed drivers build. The controlled installed scenarios use the same
ASan shipping server and corrected trait-preserving source; full battle return
and restart from an acknowledged combat outcome remain separate acceptance work.

The protocol-18 run `ja2-coop-defensive-entry-z_0ck411` remains **failed**:
both players moved, contributed 23 confirmed shots (9 and 14), changed stance
with native AP costs, reloaded and explicitly declined surrender. It reached
the 16-player-turn bound with no native outcome, so it proves neither victory
nor defeat return. The server exited 2 and both clients 0; source state, assets
and binaries stayed unchanged. The separate explicit loss scenario now fires
one confirmed shot per peer and then uses ordinary EndTurn. It still requires
a new native loss record, the exact shared notice and acknowledgement receipt,
post-battle checkpointing and reconnect; it never counts a loss as a victory.
Its new strategy, notice and cold-restore checks pass 55 Python tests (0.100 seconds).
Installed acknowledgement and cold restore are **not yet qualified**.

On September 27, PRs [#855](https://github.com/tais/1vibe13/pull/855),
[#856](https://github.com/tais/1vibe13/pull/856) and
[#858](https://github.com/tais/1vibe13/pull/858) merged after all 15 checks passed
on each exact head. The installed qualifier now permits a connected player to
continue observing after losing every controllable defender, retains earlier
contributions, and still rejects missing participants and replica disagreement.
Its observer and stance checks pass all 62 Python tests (0.172 seconds).

The September 27 run `ja2-coop-defensive-entry-hq6a8cyc` remains **failed**.
Both players moved and six shots completed. Actor `3:4` then stood up on turn 4:
both replicas progressed from crouched aim through `KNEEL_UP` to `STANDING`,
with an Applied receipt, but AP stayed at 50. The qualifier correctly rejects
that free combat stance change. Source state, installed assets and binaries
remain unchanged; server exit is 2 and both client exits are 0. No victory,
observer continuation, surrender response or hire arrival is certified by this run.

A native regression reproduces the suppression waiver leak for both crouch and
prone: suppression already charges its intended 20 AP, then leaves a waiver
that discounts the next player stance change. Removing that stale assignment
preserves the suppression penalty and native completion counter while restoring
the later action's full AP cost. All four native modes pass normally (0.86
seconds) and under strict ASan (1.44 seconds). All three shipping applications
and both installed drivers rebuild. Logs and new run artifacts are under
`/Users/mathijs/Projects/bughunt/coop-artifacts/2026-09-27`.
The fix is isolated in [PR #860](https://github.com/tais/1vibe13/pull/860).

The fresh run `ja2-coop-defensive-entry-zywfsjjp` verifies the fix in actual
replicas: four stand-up actions complete with native AP expenditure, including
actor `3:4` at 50 → 44. Both players contribute 17 shots (9 and 8), both move,
one normal reload conserves eight rounds from the reserve, one player interrupt
pass completes, and the nonleader explicitly declines surrender. Ten player
turns are observed. Peer B loses its last controllable defender at revision
6402 and peer A at 6404; both remain admitted observers and keep receiving
matching state. The native defeat timer then opens “You have been defeated in
this sector!”, which the dedicated process does not yet handle. The run remains
**failed**, with no post-battle checkpoint, cold restore, victory or hire arrival.
Server exit is 2, both client exits are 0, and source state, installed assets and
binaries are unchanged. Failure history is retained with SHA-256
`a58444229a285ecf48c6689e6d9ad54e2dfd87a248c8a301793acdf8b9d79643`.
Defeat/capture notice continuation is now a confirmed native integration gap.

A separate server-admission regression shows that remote stance commands
bypass the normal UI affordability check: five AP could buy a six-AP crouch,
and a movement turn exemption could make a later explicit prone rise free.
The dedicated executor now checks the complete native stance cost before any
transition and resets the movement-turn exemption only for an accepted player
request. It also rejects noninterruptible native animations; forced system
stances retain their original policy. All five native modes pass normally
(0.96 seconds).

The interrupted-attack portable receipt contract is isolated in
[merged PR #859](https://github.com/tais/1vibe13/pull/859).
Three protocol/client/server tests pass normally (0.58 seconds) and under ASan
(0.65 seconds), together with architecture and ASan coverage checks. The new
reason is legal only for terminal cancellation; this foundation does not yet
activate the integrated protocol-17 native completion and client feedback.

The September 27 integrated rebuild now passes all **269 CTests** (386.37
seconds), including both new native stance regressions and the merged transport
fixture improvement. All five focused native modes also pass strict ASan (1.57
seconds). Logs are `stance-validation-all-build.log`,
`stance-validation-all-tests.log` and `stance-command-asan-tests.log` in the
September 27 artifact directory. The server-admission fix is isolated in
[merged PR #861](https://github.com/tais/1vibe13/pull/861).

The earlier September 26 rebuild passes all **267 CTests** (200.16 seconds),
including architecture boundaries and the protocol-17 attack lifecycle. Eight
focused native, protocol, client, loopback-server and credential tests also pass
under strict ASan (6.25 seconds); the final native ownership, stale-incarnation
and existing-action controls pass in all three native modes (1.30 seconds).
All three shipping applications and both installed-test executables build.
Logs are `attack-ready-ctest.log`, `attack-v17-asan-tests.log`,
`attack-ready-asan-tests.log`, `attack-ready-all-build.log` and
`attack-ready-drivers-build.log`. Evidence from this
date is stored under `/Users/mathijs/Projects/bughunt/coop-artifacts/2026-09-26`.
The earlier temporary run directories were cleared during the pause; the
September 22 results below are historical records, not currently available
save artifacts. New installed runs regenerate their source checkpoints.

The fresh `ja2-coop-campaign-actions-u5qbzk2a` run passes nonleader travel,
confirmed native retreat, leader-controlled time and the peaceful A9 return.
Its clean generation 3 slot A checkpoint is at minute 1870 with four mercenaries,
SHA-256 `5d7517a2c9a41b0839f46ebf35d1f35157cece1f1b7a50251fe3201526176a79`.
This is the fresh source for pending hiring and the defensive-battle rerun.

The fresh `ja2-coop-hiring-lwhqd5kv` run also passes. The nonleader hires Grunty
(profile 6) for seven days without equipment for exactly $5,500, reducing shared
funds from $19,140 to $13,640. Both clients and the server exit cleanly. Generation
4 slot B retains actor `4:5` pending at minute 1870 with arrival scheduled for
minute 2250, SHA-256
`0cc0983604d6a778df7f463861e8df25da479106b75e73ac8cd372d571b3a217`.
Both offer screenshots were reviewed; that review does not certify complete
tactical painting or physical keyboard input.

The next full-battle run, `ja2-coop-defensive-entry-ya2f2v27`, remains **failed**.
Both players moved and completed five native shots, including the previously
stalled off-turn hit-recovery case. During the next enemy turn the dedicated
host logged an unhandled native `Surrender?` dialog and screen-handler failure.
Three defenders were still alive; no victory was witnessed. The owned server
was explicitly stopped after diagnosing that hold. Its teardown removed the
private live history before the qualifier's next read, so the final JSON's
failure is the secondary missing-history error; `operator-stop.json` and the
copied `unsupported-surrender-history.dat` preserve the original diagnosis.
Server exit was 2, both client exits were 0, and source saves, installed assets
and binaries remained unchanged. This run proves neither victory nor hire arrival.

The surrender rerun `ja2-coop-defensive-entry-yqq47eom` also remains **failed**
as a complete battle. Its nonleader explicitly confirms offer 1 with `N`, then
released `Enter`; both clients observe the exact Applied campaign receipt and
clear the offer. Native combat resumes. Five shots and both movement
contributions are confirmed. A later FIRE command 6 by actor `0:1` receives
Applied, then native sighting cancels it while leaving cower. No round is spent.
The qualifier preserves that final command as unattributed and reaches its
600-second deadline (the final error is the campaign probe at that deadline).
Its failure history is copied before teardown. No victory checkpoint exists.

The next implementation uses protocol **17** and retains each remote attack's
native shooter through completion. Dispatch alone no longer produces a terminal
Applied receipt. Actual native cancellation without a discharge gets a distinct
Cancelled reason, allowing the client to explain the outcome and a later fresh
intent to proceed. The real sighting callback and attack-busy drain tests pass
normally and under ASan. The rebuilt installed rerun is retained below; battle
completion remains unqualified. The native seam is
[merged PR #856](https://github.com/tais/1vibe13/pull/856);
that PR remains unbound by default and excludes the integrated protocol/UI.

The protocol-17 run `ja2-coop-defensive-entry-knhqg5oq` remains **failed** as a
complete battle. Both players move and complete four shots in total; a native
player interrupt pass and explicit nonleader surrender decline also complete.
At revision 4592 the qualifier rejects the shared ownership set. Both replicas
actually agree: actor `1:2` is dead, actor `2:3` is unconscious at health 10,
and the two conscious survivors `0:1` and `3:4` each have one owner. The native
`OK_CONTROLLABLE_MERC` rule correctly removes control below `OKLIFE` (15); the
qualifier incorrectly required ownership for every living actor. Its corrected
check records unconsciousness separately from death, retains exact identities
and native poses, permits recovery at 15, and still rejects missing healthy
ownership, retained unconscious control and equal-revision contradictions.
Both defensive Python suites pass all 56 tests (`unconscious-defender-tests.log`),
and the corrected check accepts the retained final actor observations without
changing the failed run's evidence. The server exits 2, both clients exit 0,
and source saves, installed assets and binaries remain unchanged. Native history
is retained before teardown; there is no victory or hire-arrival witness.

The corrected qualifier's fresh run `ja2-coop-defensive-entry-bkpjj150` also
remains **failed** as a complete battle. Both players move, five shots complete,
and the nonleader explicitly declines surrender. It passes the earlier
unconsciousness transition and continues through 14 observed player turns.
At revision 7569 / turn 47 both clients agree that `1:2` and `2:3` are dead,
`3:4` is unconscious at health 14, and only `0:1` is controllable (health 60).
The current qualifier stops because one peer has no controllable defender;
this is its two-owner scope limit, not an observed replica disagreement or
native victory. Continuing battle qualification must distinguish an admitted
peer observing without an assigned actor from a lost participant, while
retaining the already proven contributions. Source state, assets and binaries
remain unchanged, server exit is 2 and client exits are 0. Failure history is
retained with SHA-256
`08b4ebca7962c3dfd2f088b8d7b9b9467c37b0e3127854732944c13210f8986f`.
There is still no victory checkpoint, victory restore or completed hire arrival.

Protocol **16** now represents the exact pending native surrender offer in the
campaign status and adds explicit decline/accept actions to the shared request
barrier. Either ready player may answer once. Client confirmation requires a
choice followed by a separately pressed Enter. Native gameplay and checkpointing
hold while transport and observations continue. The native continuation retains
world, turn and speaker incarnation and preserves native quote RNG consumption.
Its focused tests pass normally and under strict ASan, including duplicates and
stale contexts. The new installed rerun explicitly requests `--surrender-choice
continue-fighting`; a qualifier without that option cannot silently answer.
Acceptance invokes the existing native capture path, but captivity and subsequent
persistence still require qualification.

[PR #849](https://github.com/tais/1vibe13/pull/849) and
[PR #853](https://github.com/tais/1vibe13/pull/853) are also merged after all 15
checks passed on each exact head. The passive actor directory is also merged in
[PR #854](https://github.com/tais/1vibe13/pull/854) after all 15 checks passed,
with isolated normal and ASan tests covering all 2,048 slots and 4,096 replacement
operations. Native surrender continuation is in
[merged PR #855](https://github.com/tais/1vibe13/pull/855); that isolated seam is
unbound by default and does not enable the integrated runtime or protocol-16 UI.
The portable offer/status and shared decline/accept serialization is isolated in
[merged PR #857](https://github.com/tais/1vibe13/pull/857). Its four campaign tests
pass normally (0.07 seconds) and under ASan (0.13 seconds) on updated head
`0534b047c3bceefa19e7b0c134ad2211c8acf393`, including reserved
bytes, retired offer IDs, competing answers and duplicate outcomes. That PR
retains the development branch's protocol version and requires a later explicit
activation alongside the native hold and client confirmation.

PR #855's first Windows test run passes its native surrender tests but fails
the existing `mp_sdl_net_transport` test while binding its required IPv4
reserved-loopback listener. The test tried 128 adjacent ports; its old diagnostic
does not report the underlying bind error. The failure is retained in
`pr-855-windows-failure.log`. That single failed job passed on its unchanged-head
rerun, and #855 merged after all 15 checks succeeded.
The bounded port-selection and bind-diagnostic improvement is isolated in
[merged PR #858](https://github.com/tais/1vibe13/pull/858), without a production
transport change. Five consecutive real transport runs pass (26.26 seconds),
as does strict ASan (5.81 seconds); architecture and ASan coverage checks pass.

The user-confirmed campaign policy permits any campaign-ready player to order
shared travel, choose supported battle actions, hire mercenaries and spend
shared funds. Only campaign time advancement and speed belong to the designated
time leader. Authoritative hiring and its client interface are now being
implemented and qualified under that policy.

Protocol **14** introduced the bounded `coop.campaign.action.request` (56 bytes) and
`coop.campaign.action.result` (80 bytes) API. The shipping client and dedicated
runtime now connect adjacent surface/on-foot travel, wilderness-NPC
acknowledge/stop, prepared battle entry with native forced insertion or explicit
Spread, and supported native retreat. Authentication, checkpoint readiness,
observed control/group revisions, exact group/decision identity and fresh native
validation all precede execution. Shared actions and leader-only time requests
consume the same control revision before calling native gameplay. Retained
terminal outcomes survive backpressure and same-transport resync; duplicates
cannot repeat a native action, and reconnect does not replay an unknown outcome.
The server queues current status/group observations before a terminal action
receipt can release client input.

Protocol **15** added complete economy
and AIM-offer observations and a separate 56-byte hire request / 96-byte receipt.
The complete friendly roster includes mercenaries still in transit and up to
254 mercenaries plus six vehicles. The server rechecks current availability,
willingness, prices, shared funds and ledger append readiness before creating
one native actor and delayed arrival. It then records salary, any enabled
medical deposit and hiring history through checked native writers. Any failure
after mutation requires fail-stop; cached authenticated receipts suppress
duplicate execution. Quotes are queued after the exact economy they reference,
and receipts wait for current status/groups/economy/quotes to be queued. An
Applied client additionally verifies the exact hired actor and profile.

The actual native paid-hire composition now passes all six combinations of
one-, seven- and fourteen-day contracts with enabled/disabled medical deposits.
The same fixture checks stale offers/funds, read-only storage, unsupported gear,
partial finance/history writes and historical request retries. The 13 affected
native, authority, client and socket tests pass under AddressSanitizer with
allocator mismatch detection enabled
(`/tmp/ja2-hiring-targeted-asan-final.log`, 4.56 seconds).
Installed hiring through pending-arrival checkpoint creation now passes the
bounded two-client scenario below. Pending-hire cold restore also passes;
arrival execution remains under qualification. The nine protocol/client/socket CTests
also pass at protocol 15
(`/tmp/ja2-campaign-hire-protocol15-tests.log`, 3.11 seconds). Initial offers
exclude optional equipment: the legacy copy routine can silently omit items,
so paid equipment needs a checked transfer boundary before it can be offered.
Contract renewal remains open.

The pure economy/offer/hire contract is merged in
[PR #847](https://github.com/tais/1vibe13/pull/847), following #836.
Its five contract tests pass normally and under ASan/UBSan; the isolated
foundation retains its parent's protocol 7 and does not enable executable
hiring. The checked native no-gear constructor is in
[PR #846](https://github.com/tais/1vibe13/pull/846), including rejection of
the native `NO_PROFILE` sentinel even when that array row contains AIM metadata.

The reviewed foundations in PRs #835–#848 and #850–#852 are merged into
`architecture/multiplayer-first-repair` after successful CI on their exact heads.
This does not merge the integrated protocol-17 working tree or the development
branch into `master`. Remaining focused PRs receive fresh checks after conflict
resolution before merging.

Initial installed hiring run `ja2-coop-hiring-8qdk86nu` failed before either
client became ready: the new protocol-15 client treated copied protocol-14
reconnect credentials as corrupt. No gameplay input or spending occurred, and
the source campaign and installed inputs remained unchanged. The private
credential loader now recognizes that known older storage layout, verifies
its original checksums and full campaign binding, and allows only the existing
stale-session retirement path for a different server epoch. Old live network
packets remain rejected. Native pending-hire resume classification and the
credential upgrade regressions pass normally and under ASan. The failed run
remains failed.

Fresh installed run `ja2-coop-hiring-ggrgrog0` passes the pending-hire scope. The
shipping server resumes the original return checkpoint, and both rebuilt
clients successfully process their copied older credentials. Nonleader B
selects Grunty (profile 6), cycles the contract choices and confirms a seven-day
no-gear hire through two released Enter presses. The native result creates one
actor (`4:5`) in transit to A9 at minute 2250 and debits exactly $5,500: $4,000
salary plus $1,500 medical deposit. Both clients agree on the five-person
roster, `AlreadyHired` offer and balance change from $19,140 to $13,640; the
leader remains A and time stays paused at minute 1870. Both panel PNGs were
visually reviewed, including the armed confirmation. Physical OS input is not
certified.

All three processes exit zero. The required generation-4/slot-B checkpoint has
five mercenaries, no loaded world, 11,697,352 save bytes and SHA-256
`a6cae3debb56e1e5cb0926c69fb62b4407f8db2b5b91ca73d37d002d00837326`.
Source campaign/evidence and installed inputs remain unchanged. Evidence is in
the run's `hiring-evidence.json` and `/tmp/ja2-coop-hiring-upgrade-pending.log`.
This run stops before arrival; control of the arrived mercenary in battle
remains unqualified. The seven updated native,
resume, contract and credential CTests pass under ASan with allocator mismatch
detection (`/tmp/ja2-hiring-upgrade-final-asan-tests.log`, 6.25 seconds). All 487
installed-helper Python tests pass (`/tmp/ja2-hiring-all-python-tests.log`).
All three applications build and the complete **246 CTests** pass, including
the architecture gate (`/tmp/ja2-hiring-upgrade-final-build.log`,
`/tmp/ja2-hiring-upgrade-final-ctest.log`, 200.53 seconds). This full run includes
the protocol-15 goldens, native pending-hire and no-profile sentinel regressions,
credential migration and installed-hiring helper tests.

Installed cold Resume `ja2-coop-hiring-restore-ysdegk6p` passes from a byte-checked
private copy of that pending-hire checkpoint. Under fresh session
`1284208749367638060`, both clients recover the exact five-profile roster,
contracts, $13,640 balance and `AlreadyHired` offer. Grunty remains in transit
at A9 with minute-2250 arrival, contract end 13740 and no squad/group membership;
the four ordinary mercenaries retain their coherent group. Nine identical paired
observation hashes span 3.15 seconds while paused at minute 1870. This qualifier
permits only argument-free observations and sends no gameplay inputs.
All three processes exit zero and the required generation-7/slot-A checkpoint
has 11,697,352 bytes and SHA-256
`7d421ba13320374d50c35dfa16c1dd410720720563cbdc25be1c5e9bec741d52`.
Source evidence and private state, all referenced source hashes, installed
inputs and tested binaries remain unchanged. Evidence is the run's
`hiring-restore-evidence.json`; the 14 helper regressions are mandatory CTest
coverage. This proves pending-hire restoration, not flight execution.

The subsequent full-flight run `ja2-coop-hiring-l_h2m2p_` remains failed. Hiring
and leader-controlled time resume succeeded, but native enemy group `80:81`
attacked A9 at minute 1875, before the new hire's minute-2250 flight. The server
paused both clients at the same battle decision and marked its preparation
unsupported. Grunty remained in transit with the original single charge.
Clients exited zero; the server exited 2 because that held encounter could not
be checkpointed. Source and installed inputs were unchanged. The headless
pre-battle boundary rejected the defensive enemy-group path and counted pending
hires that already carry the battle sector as their future landing location.
This interruption was retained, not skipped to claim
an arrival pass. Evidence: the run's `hiring-evidence.json` and
`/tmp/ja2-coop-hiring-full-arrival.log`.

The new defensive path validates the arriving enemy union and exact nonzero
force size before using the shared native pre-battle rules. Entry and retreat
exclude `IN_TRANSIT` actors consistently with native combat participation.
Enemy attacks retain forced insertion; the player's Spread choice remains
specific to native encounters that require deployment. Three engine-linked
cases cover ordinary defense, a pending hire and town invasion, including
malformed contexts, cached preparation, missing-map entry and stale identities.
They pass normally and under ASan (0.80 and 1.31 seconds); the existing 19
arrival cases plus the strengthened pending-hire resume classifier also pass
(3.00 and 5.27 seconds). Logs: `/tmp/ja2-defensive-arrival-native-tests.log`,
`/tmp/ja2-defensive-arrival-asan-tests.log`,
`/tmp/ja2-defensive-regressions-normal.log`,
`/tmp/ja2-defensive-regressions-asan.log`. Installed defensive entry and actual
pending-hire arrival remain under qualification.

All three applications and the installed client rebuild with the defensive
path (`/tmp/ja2-defensive-arrival-shipping-build.log`). The 249 non-architecture
CTests pass in 187.17 seconds (`/tmp/ja2-defensive-arrival-full-ctest.log`), and
the architecture gate passes separately
(`/tmp/ja2-defensive-arrival-architecture.log`). The added defensive-retreat
fixture also passes: actual native retreat moves both defenders, increments
only their retreat records and schedules enemy pursuit while preserving the
pending actor and exact delayed-hire event. Repeated requests cannot replay
those effects. All four defensive cases pass under ASan (1.86 seconds), and
the four native cases plus both new installed-helper CTests pass normally
(1.30 seconds): `/tmp/ja2-defensive-retreat-asan-tests.log` and
`/tmp/ja2-defensive-retreat-tests.log`.

Two subsequent installed defense runs retain failed outcomes:
`ja2-coop-defensive-entry-imwg47d2` and `ja2-coop-defensive-entry-bujn78p1`.
Both prove nonleader entry into the native A9 defense with four defenders and
Grunty still excluded in transit. The first qualifier attempted movement during
the enemy turn; its replacement waits for a native player action window. The
second uncovered a client bug after native combat killed actor `1:2` (profile
238): native corpse removal retained the actor identity but removed its grid and
render pose, and both clients rejected that canonical dead state as an invalid
position. Neither run proves two-owner movement or successful battle completion.
Their source campaigns, installed inputs and failed evidence remain unchanged.

The presentation directory now releases proxies for canonical unposed dead
actors at `NOWHERE`, while retaining posed dying actors and rejecting malformed
or living invalid positions. Identity, duplicate-slot and capacity validation
still precede removal. Proxy rollback, cleanup and slot reincarnation pass the
two focused CTests normally and under strict ASan (1.52 and 2.53 seconds):
`/tmp/ja2-dead-actor-presentation-tests.log` and
`/tmp/ja2-dead-actor-presentation-asan-tests.log`.
The installed qualifier keeps its initial four-living-defender requirement and
accepts subsequent roster/ownership changes only with exact native death
evidence. If either player loses all owned survivors, its movement scope fails.
This change does not certify corpse rendering or completion of the battle.

Installed rerun `ja2-coop-defensive-entry-lw0aiv72` retains a failed overall
result, but its logs prove the dead-proxy correction: both clients materialize
world 1, observe four living posed defenders at revision 8, and later accept
the canonical unposed dead actor through revision 247 without a presentation
rejection. The qualifier discarded the initial living observation because
native interrupt resolution still blocked commands; by the time it checked
entry, combat had killed a defender. Initial visual/roster entry proof and the
subsequent wait for legal player actions are being separated. Neither movement
nor victory is certified. Server/client exits are 2/0/0 and all source, input
and binary immutability checks pass. Original failed evidence remains intact.

Fresh installed run `ja2-coop-defensive-entry-zeqxmcxm` **passes defensive entry
and both owners' movement**. Leader B advances time; nonleader A chooses Forced
entry into the real A9 defense. Both clients first observe all four living
defenders, then native AI kills actor `1:2` (profile 238). Both accept its
canonical unposed dead state through revision 956, and native death cleanup
sets assignment 57/group 0 without losing the other actors. Ordinary player
turn 4 arrives naturally. Owner A moves actor `2:3` (AP 83→71), and owner B moves
actor `0:1` (AP 93→81); each command is Applied and its final position agrees on
both replicas. No interrupt pass was needed in this run; that helper path has
unit coverage only. Time stays at minute 1875, balance at $13,640 and Grunty at
the exact pending minute-2250 flight/end-13740 contract.

Both clients exit zero. The active-battle server stop exits 2 at the expected
ineligible checkpoint boundary and retains the exact prior generation-6/slot-B
checkpoint (SHA-256
`fb50fd7af1e2e39dd9505a7e7f503ace1a3084751cb119029388df3a52cd82dd`).
All source, installed-input and binary immutability checks pass. Evidence is
the run's `defensive-entry-evidence.json` and
`/tmp/ja2-coop-defensive-entry-split-readiness.log`. Both pre-battle decision
captures were reviewed; tactical/corpse paint, physical OS input, battle victory
and the hired mercenary's arrival are not certified by this run. The updated
defensive/turn/movement/restore helpers pass 136 Python tests.

Checked established-campaign AIM arrival now validates the exact due event,
full event parameter, actor identity, pending contract and squad/group absence
before invoking the shared native arrival implementation. The lower boundary is
in [draft PR #848](https://github.com/tais/1vibe13/pull/848). The integrated runtime
explicitly owns when checked arrival becomes active, preserving initial-starter
behavior until that bootstrap completes. Native one-, seven- and fourteen-day
arrival fixtures and actual fixed-step event dispatch pass normally and under
strict ASan (0.69 and 1.15 seconds), including exact one-time retirement and
rejection of a parameter with an added 65536 before narrowing:
`/tmp/ja2-aim-arrival-event-dispatch-tests.log` and
`/tmp/ja2-aim-arrival-event-dispatch-asan-tests.log`.
John's distinct native arrival behavior remains outside the offered paid path.
These engine-linked tests do not replace installed flight/battle qualification.

The native campaign host now irreversibly records dedicated simulation failure
([draft PR #849](https://github.com/tais/1vibe13/pull/849)).
The generic tick dispatcher catches sink exceptions, so the application also
checks that failure before native screen/command work; runtime admission,
publication and checkpoint paths reject the partial state. An actual failing
Lua campaign event proves that later events remain untouched, subsequent ticks
cannot replay it and the frame cannot commit or save. Single-player and legacy
PvP controls retain their previous behavior. All three native failure modes pass
normally and under strict ASan, and the architecture gates pass
(`/tmp/ja2-checked-arrival-dispatch-architecture.log`).

The integrated arrival, failure and dead-proxy changes build in all three
applications and the installed driver. The complete **257 CTests** pass,
including architecture boundaries (257.31 seconds):
`/tmp/ja2-coop-campaign-failure-shipping-build.log`,
`/tmp/ja2-coop-campaign-failure-all-build.log` and
`/tmp/ja2-coop-campaign-failure-full-ctest.log`.

The pending-hire Resume classifier now separately validates completed native
deaths retained in the active roster. It requires exact identity/profile binding,
native death assignment/flags, completed death UI, a visited stationary sector
and no live or stale same-slot squad/group membership. At least one validated
living ordinary mercenary must remain. Bare zero health or contradictory death
markers cannot bypass the original strict pending-hire proof. A real native
skull-completion fixture removes heap-owned squad/group membership, appends one
death-history row, retains the AIM contract and historical profile life, and
leaves Grunty/event/funds unchanged. Repeated cleanup and read-only inspections
cannot replay those effects. The fixture, existing Resume classifier and pure
policy tests pass normally (7.69 seconds) and under strict ASan (1.15 seconds).
This is engine-linked evidence; a completed-battle disk Resume with that mixed
roster remains to be run.

The rendering-protocol foundation also exposed a lighting-only packet bug:
the decoder still assumed a five-byte minimum event, while `LightingChanged`
uses three bytes. The minimum now follows that actual event size. A standalone
29-byte delta and its full co-op envelope pass through decode and the replica,
while stale, invalid and no-op lighting updates leave committed state unchanged.
The normal codec/replica/socket tests and new native battle-history reader test
pass (`/tmp/ja2-lighting-only-delta-tests.log`, 4.55 seconds). The history reader
requires a new exact native town-defense victory record at the battle sector/time;
it is a witness for the forthcoming battle qualifier, not an installed victory.
The three affected codec/replica/socket tests also pass under strict ASan
(`/tmp/ja2-lighting-only-delta-asan-tests.log`, 5.21 seconds). All three game
applications and the separately built installed driver rebuild with both the
completed-death Resume and lighting corrections; architecture boundaries pass
(`/tmp/ja2-coop-death-resume-lighting-all-build.log`,
`/tmp/ja2-coop-death-resume-lighting-driver-build.log`,
`/tmp/ja2-coop-death-resume-lighting-architecture.log`). These latest binaries
have not yet completed the battle-to-campaign qualification. The full **259
CTest** suite now passes with these corrections (204.59 seconds), including
architecture boundaries (`/tmp/ja2-coop-death-resume-lighting-full-ctest.log`).

The explicit `--finish-battle` mode in the installed defensive-entry runner now
uses bounded ordinary owner FIRE/RELOAD/ENDTURN and exact interrupt-pass commands.
It requires confirmed ammunition/AP evidence from each owner, an independently
recorded native defense win, the required cold checkpoint, both clients'
reconnection and coherent surviving/dead/pending roster before clean shutdown.
Unknown final receipts at world drain remain unattributed and cannot be replayed.
Its 27 boundary tests pass. All 582 installed-helper Python tests also pass
(`/tmp/ja2-coop-installed-helper-arrival-cohort-tests.log`, 6.35 seconds).
The arrival witness now also requires unchanged surviving/dead teammate rows
and group membership; ten counterexamples passed the previous weaker witness
and fail the corrected one. Creating a new squad for the arriving hire remains
valid. These are qualifier checks, not installed arrival evidence.
The separate `full_engine_coop_installed_victory_restore.py` runner prepares a
read-only fresh-process Resume check of that eventual save, including reciprocal
live roster/group bindings, exact retained contracts/funds, immutable native
battle/death history and a paused hold. Its 14 tests and all 34 related restore
tests pass, including source contribution-to-journal checks; neither runner is
installed victory or post-victory Resume evidence until a fresh run succeeds.

The first complete battle attempt, `ja2-coop-defensive-entry-bngwaql8`, is
preserved as **failed** after its 600-second bound. Both owners completed native
movement and independently confirmed FIRE: actor `0:1` consumed one round and
31 AP (receipt revision 970), and actor `2:3` consumed one round and 24 AP
(revision 999). A third shot by `3:4` received Applied at revision 1027, but the
native interrupt remained Resolving through revision 3689; the qualifier did not
certify settled completion or replay it. Both replicas agreed. The preserved
native history records profile 238's death and no battle win. Clients exit 0/0;
server exit 2 correctly refuses an active-battle checkpoint. Generation 6 slot B
at minute 1870 remains byte-identical, SHA-256
`178d7e2177cfdd59b899aac545d1fbf5edefd1e58b3f9c087d0a598935718f54`.
All source/assets/binary immutability checks pass. The server trace completes
the third attack using UI-selected actor 0, despite shooter 3.

The native regression now identifies the stall: hit script 472 readies the
enemy's rifle outside its turn, replacing the shooter's pending AFTERSHOT with
BEFORESHOT. The real completion callback drains its combat counter but cannot
resolve the replacement kind. Both regression modes fail against the old
production implementation (0.72 seconds) and pass with interrupt accounting
restricted to the current team's actions. Native AP costs remain unchanged,
off-turn observers receive no interrupt credit, and normal player/enemy actions
and legacy network accounting retain their controls. Both cases pass in the
isolated PR checkout (0.67 seconds) and under strict ASan in the integrated
checkout. Deferred attack ownership still selects the UI actor and remains a
separate defect; the fixture does not claim to correct it. Installed battle
completion must still be demonstrated after this fix.

The isolated portable rendering foundation is published as
[merged PR #850](https://github.com/tais/1vibe13/pull/850). Its independent review,
normal/ASan codecs and replica tests, native compilation, credential migration,
installed SDK consumers and architecture checks pass. That branch advances its
older snapshot/delta/admission versions to 9/8/9 and the public SDK to 0.3;
the integrated working tree now uses protocol 16, snapshot 12 and delta 11.
The SDK upgrade also migrates an existing 0.2.0 default cache to 0.3.0 and rejects
incompatible version overrides. Linux CI caught a brittle negative SDK test
that expected CMake's rejection text to contain a specific phrase. The corrected
test checks that the exact installed 0.3.0 package is considered and rejected
for a 0.2 request; accepted-current and missing-package counterexamples fail.
Normal and strict-ASan SDK tests pass; all 15 GitHub checks passed on
`761cd76ae` before merge. The SDK-only subset is also integrated locally.

The native capture layer is isolated in
[merged PR #852](https://github.com/tais/1vibe13/pull/852), following #850.
It captures actual native pose, bounded palette names, portrait aliases and
applied camouflage, plus world lighting. The engine-linked fixture exercises
malformed native data, visibility filtering, completed-death omission and
transactional failure; it fails against the parent implementation. All three
affected native tests pass normally (11.50 seconds) and under strict ASan
(15.45 seconds), with portable tests, all three application translation units
and architecture checks also passing. All 15 GitHub checks passed before merge. This does
not activate the client renderer or qualify installed tactical painting.

Windows CI found that the native campaign failure host redeclared
`gfProgramIsRunning` with C++ linkage even though its canonical declaration in
`sgp.h` has C linkage. [Draft PR #849](https://github.com/tais/1vibe13/pull/849)
now includes that header and guards against the conflicting declaration.
Five native tests pass normally and under ASan/UBSan in its isolated worktree.
All 15 checks passed on the linkage fix; integrating the newly merged development
branch then required preserving both conflicting CI and architecture sections.
Fresh checks are now running on `fd63f8ad5`. The integrated shipping applications
have been rebuilt with the same correction.

An older development CI run also exposed a coordinator-test port collision.
[Merged PR #851](https://github.com/tais/1vibe13/pull/851) retries actual test
listener binds only for the exact native address-in-use error and publishes the
successfully bound endpoint before clients connect. A held first listener makes
the collision deterministic, including reuse-disabled fixture endpoints on
Windows; shipping endpoint defaults remain unchanged. The root integration
preserves its additional pre-admission transport capacity and passes all three
affected normal/strict-ASan tests. Both new Python CTests also pass
(`/tmp/ja2-coop-port-root-tests.log`, 17.02 seconds;
`/tmp/ja2-coop-port-root-asan-tests.log`, 17.41 seconds).

The first installed cold-resume attempt exposed periodic checkpoint starvation:
each cold checkpoint disconnected clients and superseded their transfer, so slow
loads repeatedly reached an overdue timer before campaign interaction. Optional
checkpoints now defer while any connection is present, including admission and
synchronization. Required bootstrap, post-battle and shutdown checkpoints retain
their existing drain and native eligibility checks. Periodic saving during a
connected session remains unfinished; it needs a checkpoint design that does not
force every client to reload. The isolated fix is available in
[merged PR #837](https://github.com/tais/1vibe13/pull/837); its listener lifecycle
regression and full architecture checks pass against the clean protocol-7 base.

The ordinary worldless co-op Screen now offers group selection with `Tab`/`]`
and `[`, one adjacent-sector choice with arrow keys, and `Enter`/`Esc` confirmation
or cancellation. Pending wilderness notices use `A` to acknowledge the final
destination or `S` to stop an interrupted route. A sole prepared battle exposes
`E` for the permitted forced/Spread entry and `R`, then `Enter`, for permitted
retreat. Unsupported native choices remain unavailable. Time and shared-action
requests exclude each other while pending, and stale observations invalidate
armed selections. These controls submit requests; clients do not move groups,
advance campaign time or load authoritative encounters locally.

Before the map/hiring follow-up, all **232 CTests**, **464 installed-helper Python
tests** and all three application builds passed. The new action codec/authority, input,
client-core and two-socket tests also pass under AddressSanitizer. The two real
socket clients prove nonleader success, a competing stale request without a
second execution, historical duplicate delivery, and time/travel serialization.
Logs: `/tmp/ja2-campaign-action-full-ctest.log`,
`/tmp/ja2-campaign-action-python-tests.log`,
`/tmp/ja2-campaign-action-final-build.log`,
`/tmp/ja2-campaign-action-asan-tests.log`.
After the connected-checkpoint fix, the listener, socket, input, checkpoint
eligibility and installed-runner tests pass again, as does the architecture gate
(`/tmp/ja2-campaign-action-checkpoint-tests.log`,
`/tmp/ja2-campaign-action-checkpoint-architecture.log`).

After the map and hiring-policy follow-up, all **233 CTests**, **470 Python
helper tests** and all three application builds pass. Quote and willingness
policies also pass under AddressSanitizer and UndefinedBehaviorSanitizer.
Logs: `/tmp/ja2-coop-shared-campaign-final-ctest.log`,
`/tmp/ja2-coop-shared-campaign-final-python.log`,
`/tmp/ja2-coop-aim-willingness-apps-build.log`,
`/tmp/ja2-coop-aim-policy-asan-tests.log`.
The subsequent bounded arrival-dialogue settlement check passes its focused
51 Python tests; the full run above predates that qualifier change.

The installed two-client run `ja2-coop-campaign-actions-00o_w4wi` now verifies
the native command pipeline. Both clients remained connected across the normal
30-second checkpoint interval: 39.111 seconds, 71 matching paused-state samples,
and no reconnects. The nonleader received an exact `Applied` receipt for adjacent
A9-to-A10 travel; the time leader advanced the native clock; the nonleader then
received an exact `Applied` receipt for Spread battle entry. The server entered
A10 and both clients received assigned tactical replicas. Installed input
fingerprints remained unchanged.

That run does **not** qualify playable battle entry: both clients rejected the
stock A10 map's trailing legacy editor bytes before tactical rendering. Its
evidence now records `passed=false` and retains the successful native steps. The
runner requires exact-map validation and tactical-presentation readiness before
it may pass. Both arrival screenshots were visually reviewed: the clock, leader,
prepared encounter and entry/retreat controls are visible. They do not establish
physical input or tactical rendering acceptance.

The passive map parser now retains legacy editor leftovers in an explicit inert
span after validating every declared section. It also accepts unused legacy
edgepoint split indices while retaining count and byte bounds. Neither is
replayed into client gameplay or geometry; modern formats still require exact
EOF and canonical split indices. A read-only census parses all 261 installed
stock maps (previously 82 passed, 175 had leftover bytes and four had stale split
indices). Synthetic regressions compare every rendered grid/layer with and
without these legacy artifacts and retain truncated/count rejection. All three
applications build and the five affected parser, world-host, geometry, scrolling
and runner tests pass. The parser, world-host and native geometry tests also pass
under AddressSanitizer, and the full architecture gate passes.

Fresh installed run `ja2-coop-campaign-actions-oznuayi5` passes the stronger
qualification. It starts from a private seeded cold checkpoint, holds two ready
clients for 39.172 seconds (71 matching samples, no reconnect), accepts nonleader
A9-to-A10 travel, advances time only through the leader, and accepts nonleader
Spread entry. Both clients validate the exact A10 map and reach tactical
presentation readiness. Each peer then moves a different assigned mercenary;
both moves receive `Applied`, settle at the same positions on both replicas and
pay native combat AP costs. Both arrival-screen PNGs were reviewed; tactical
paint and physical OS input are not separately certified. Installed inputs are
unchanged. The run's `campaign-action-evidence.json` and
`/tmp/ja2-coop-campaign-actions-run.log` retain the evidence. This qualifies the
seeded travel-to-playable-battle path, not victory/return or the full campaign.
The earlier failed run remains failed.

Reproduce the opt-in installed scenario with matching development binaries:

```sh
cmake --build build --target full_engine_coop_installed_entry full_engine_coop_installed_client
python3 tests/full_engine_coop_installed_campaign.py \
  --server-executable build/full_engine_coop_installed_entry \
  --client-executable build/full_engine_coop_installed_client \
  --installed-data-root /path/to/JA2 --battle-choice enter
```

`--battle-choice retreat` instead exercises explicit remote retreat, native
return travel and a required cold checkpoint. Installed run
`ja2-coop-campaign-actions-wyqo2tfr` passes this path: 39.158 seconds of stable
ready-cohort observation, nonleader travel and retreat receipts, native A10-to-A9
return, then a fresh leader pause after the arrival quote releases its pause
lock naturally. Both clients agree on the four mercenaries, idle A9 group and
112200 world seconds. Server and clients exit zero; the new generation-3 cold
checkpoint has a validated manifest, exact save SHA-256 and a portable header
with four mercenaries and no loaded world. Installed inputs are unchanged.
The separate shipping cold-restore run
`ja2-coop-campaign-restore-q1o7f0ya` also passes. It copies the validated saved
server and client state into fresh private directories, starts the shipping
`JA2_ENGLISH` executable with normal Resume, and restarts both clients. Their
live observations restore 112200 world seconds and the exact profile,
assignment, group-sector, transport and empty-route values under a fresh server
session. Both clients and the server exit zero; the server writes generation 4
with a validated manifest/save/header. The original source evidence/private
state and installed assets remain unchanged. No gameplay input was sent. This
qualifies the actual saved idle return state, not wounded/travelling rosters or
active-battle persistence. Restore artifacts: the run's
`campaign-restore-evidence.json` and `/tmp/ja2-coop-campaign-restore-run.log`. Logs: `/tmp/ja2-coop-campaign-retreat-run4.log` and
the private run's `campaign-action-evidence.json`.

Earlier retreat run `ja2-coop-campaign-actions-lsnq5e39` completed the same native
journey but attempted shutdown during the arrival quote and correctly failed
checkpoint eligibility with `dialogue active`. It remains failed. The runner
now waits for the native pause lock to clear within its original timeout, then
uses the leader's ordinary pause control; it does not clear native dialogue or
weaken checkpoint eligibility. All runs use private campaign/process directories
and check installed-input fingerprints.

To repeat the cold-load qualification from a successful retreat run:

```sh
python3 tests/full_engine_coop_installed_campaign_restore.py \
  --source-evidence /path/to/retreat-run/campaign-action-evidence.json \
  --server-executable build/JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH \
  --client-executable build/full_engine_coop_installed_client \
  --installed-data-root /path/to/JA2
```

The two campaign qualifier CTests pass, and the complete Python helper suite now
passes **476 tests** (`/tmp/ja2-campaign-restore-probe-tests.log`,
`/tmp/ja2-campaign-restore-all-python.log`). The previously reported 233 CTests
predate the new native willingness and restore tests.

The pure observations and campaign-command layer is available for review in
[draft PR #836](https://github.com/tais/1vibe13/pull/836). That isolated foundation
retains the clean base's protocol 7 and excludes native runtime/UI integration;
the integrated working tree uses protocol 15. The updated foundation supports
260 aggregate group members; its codec passes at the exact limit and rejects
261, with normal and ASan/UBSan coverage.

Checked salary/equipment/deposit quotes are available in
[draft PR #838](https://github.com/tais/1vibe13/pull/838) and the integrated tree.
They reject invalid contract lengths and amounts beyond the signed native
finance range without changing the existing laptop API. Boundary tests pass.
The existing AIM UI now shares a pure willingness decision in
[draft PR #839](https://github.com/tais/1vibe13/pull/839) and the integrated tree.
It preserves morale, first-hated-merc, buddy, tolerance, learned-relationship and
death-rate/reputation precedence, while rejecting absent profile IDs before
lookup. Normal/sanitized tests and 98,304 old/new wrapper comparisons pass.
All three integrated applications rebuild, and quote/willingness/runner CTests
pass. The shared native fact reader is now available in
[draft PR #842](https://github.com/tais/1vibe13/pull/842), stacked on #839, and the
integrated tree. The laptop retains dialogue effects while the reader returns a
transactional willingness decision from current native profiles/team/risk state.
Its real native regression passes normally and under ASan/UBSan; the 98,304
wrapper comparisons still pass, as do integrated and isolated architecture
checks. Logs: `/tmp/ja2-native-aim-willingness-tests.log`,
`/tmp/ja2-native-aim-willingness-asan-tests.log`,
`/tmp/ja2-shared-aim-willingness-equivalence.log`,
`/tmp/ja2-native-aim-willingness-architecture.log`.
Checked native event scheduling is available in
[draft PR #843](https://github.com/tais/1vibe13/pull/843). It detects queue and
timestamp failures without invoking legacy assertion UI. The integrated
applications, 21 affected native tests and its sanitizer regression pass.
Checked finance/history writers are in
[draft PR #844](https://github.com/tais/1vibe13/pull/844); the initial integrated
applications, six native/architecture CTests and ledger sanitizer test pass.
The follow-up read-only append preflight checks writer provenance and aggregate
row capacity before a hire starts; its isolated native and sanitizer tests pass.
The dedicated assertion boundary is in
[draft PR #845](https://github.com/tais/1vibe13/pull/845). It throws before error
screens, rendering or assertion autosaves, preserving the legacy path outside
dedicated co-op. Its three native cases pass in the integrated tree and under
sanitizers in the isolated PR. The installed paid-hire scope above uses these
foundations; delayed arrival execution still needs qualification.

Exact map identity is isolated in
[draft PR #840](https://github.com/tais/1vibe13/pull/840), with native filename
capture, snapshot/delta preservation and replica validation. Its intermediate
protocols are global 8 / snapshot 8 / delta 7; the integrated tree remains
15 / 12 / 11. Its 21 local CTests, sanitizer and architecture checks pass. The
passive parser is available in stacked
[draft PR #841](https://github.com/tais/1vibe13/pull/841), based on #840. Its public
parser passes all 261 stock maps in both normal and ASan/UBSan runs while
preserving their exact bytes and contiguous spans. The child does not add a
protocol change. Native rendering is outside both isolated PRs.

This records source implementation and the bounded installed evidence above,
not complete two-client acceptance. The
dated evidence below retains the scope of each earlier run. Multi-leg routes,
crossing-group rescheduling, manual deployment, autoresolve and unsupported
arrival contexts remain open. Hiring arrival, contract renewal, other spending,
remaining actor-ownership workflows, meaningful travelling/wounded save/resume
qualification and active-battle persistence also remain required. A completed
travel/battle/return campaign workflow must still be qualified with installed
data before this checklist can mark it complete.

## Evidence already available

Latest qualification (2026-09-07): all **229 CTests** and **455 installed-helper
Python tests** pass. All three applications and both opt-in installed drivers
build. The 21 native travel/arrival cases also pass under AddressSanitizer.
Final logs: `/tmp/ja2-coop-retreat-final-ctest.log`,
`/tmp/ja2-coop-retreat-python.log`, `/tmp/ja2-coop-retreat-final-build.log`,
`/tmp/ja2-coop-retreat-final-asan-tests.log`.

- Native headless retreat (2026-09-07) is now an explicit internal battle
  action. It shares the local button's mercenary records, group movement,
  loyalty and enemy response. Native ambush/bloodcat/concealed/just-retreated
  prohibitions still apply. The sole exact prepared decision, group/member
  identities, route ownership, prior sectors, fresh native movement costs and
  existing events are validated before mutation. Vehicles, unsupported
  assignments and militia requiring an autoresolve continuation reject without
  being silently resolved. Success consumes the decision and leaves time
  paused. Native event processing, including the actual sector Lua callback,
  completes the return journey after an explicit resume.
  Native event-queue failures used to enter the assertion renderer; during a
  headless battle action they now unwind to its fail-stop owner. Tests inject
  failure at both the arrival event and the subsequent warning allocation;
  neither may replay records, movement or RNG, or advertise actionable choices.
  Stale decisions, replaced actors, cyclic/aliased routes and another queued
  continuation are also covered. All 21 native travel/arrival scenarios pass
  normally and under AddressSanitizer. Installed seeded retreat runs
  `ja2-coop-native-entry-67bgt805` and `ja2-coop-native-entry-6vxsldmw` (ASan)
  both pass with two actors departing A10 toward A9, an unchanged paused clock,
  native enemy response, no loaded map or dialog, and no duplicate side effects.
  Both exit cleanly; installed input fingerprints remain unchanged. Logs:
  `/tmp/ja2-coop-retreat-native-tests.log`,
  `/tmp/ja2-coop-retreat-asan-tests-2.log`,
  `/tmp/ja2-coop-retreat-installed-2.log`,
  `/tmp/ja2-coop-retreat-asan-installed.log`.
  This is **not remote retreat, two-client campaign travel or complete co-op**.
  The runtime action remains gated to established strategic state; shared
  travel/battle authorization and client controls are still separate work.
- Pending native arrivals now reach both clients (2026-09-07). Campaign status
  carries the exact front decision, sector, queue count and cached preparation
  stage, including native battle options and participant counts only when
  prepared. NPC, coordination, reinforcement-required, unsupported and failed
  contexts are distinct. Capture is read-only: no native group traversal,
  preparation, RNG, clock advancement or remote authority is hidden in it.
  Canonical empty replacements clear resolved notices; server and client
  decision high-water marks prevent a consumed ID from reappearing in a newer
  status revision. Arrival changes invalidate old time-control requests, and
  even the time leader cannot resume the clock through a pending decision.
  The existing waiting screen explains the native hold and explicitly says
  remote decision controls are not yet available. Protocol remains 13 with
  matched development builds; status width is now 96 bytes, not a new version
  or compatibility shim.
  The opt-in `full_engine_coop_installed_arrival.py` fixture uses normal runtime
  admission/status delivery around a seeded native prepared A10 encounter.
  Two actual clients received matching state, retained it on reconnect and
  cleared it after server loss. Both native PNGs in
  `ja2-coop-arrival-observation-7r8lkg94` were visually reviewed for text/layout.
  The updated binaries also pass observation, reconnect and disconnect clearing
  in `ja2-coop-arrival-observation-f5o_93f2`; both of its native PNGs were also
  visually reviewed. The scripts themselves do not claim physical-input or
  visual acceptance automatically.
  The runner waits for native screenshot completion rather than mistaking a
  newly created zero-length file for a finished image. Installed input
  fingerprints are unchanged. Evidence:
  `/tmp/ja2-coop-arrival-observation-installed-final.log`,
  `/tmp/ja2-coop-arrival-final-installed.log`.
  This qualifies observation and rendering, **not remote choices, physical
  input, travel, battle entry with peers, or a complete campaign**.
- Installed ambush entry crash fixed (2026-09-07). Native enemy encirclement
  put the `+100` forced-insertion marker into the creation record's live facing,
  desired direction and AI direction. A real installed ambush Spread entered
  the structure table with direction 103 and crashed. Encirclement now creates
  an ordinary 0–7 facing and applies the marker only to deployment state before
  insertion. The shared structure lookup bounds both the octant and the
  selected file variant before changing the existing footprint. This fixes
  the native path used by co-op without introducing separate ambush rules.
  A mandatory data-free `native_actor_structure` regression exercises invalid
  direction bytes, undersized/missing tables and the queen's special variant.
  The corrected installed fixture forces encirclement and checks both mercs,
  all seven enemies, their live/desired/AI/insertion directions and render nodes.
  `ja2-coop-native-entry-tniqknro` passes ordinary Spread, forced ambush,
  leadership-enabled ambush Spread and real empty-map load failure; duplicate
  attempts cannot reload or reroll. Log:
  `/tmp/ja2-coop-arrival-ambush-entry.log`.
  The ambush Spread also passes installed-data AddressSanitizer qualification
  (`ja2-coop-native-entry-d3ybzz2u`,
  `/tmp/ja2-coop-arrival-ambush-asan-entry.log`). The structure regression adds
  all eight valid native octants and the queen's one-variant positive control;
  both normal and ASan builds pass those checks.
  Queued native message boxes now block NPC replies and preparation/entry,
  including after the real loader has run. Unexpected dedicated native dialogs
  are logged, not automatically answered. The original fixture created enemies
  in a player-occupied sector and queued an invariant warning; its earlier
  apparent qualification is superseded by the corrected enemy-first fixture.
  Qualification at this step: all 226 CTests and 455 installed-helper Python
  tests pass; all three applications and both opt-in drivers build. Logs:
  `/tmp/ja2-coop-arrival-final-ctest-2.log`,
  `/tmp/ja2-coop-arrival-final-python.log`,
  `/tmp/ja2-coop-arrival-final-all-build.log`,
  `/tmp/ja2-coop-arrival-final-drivers-build.log`.
- Explicit native headless battle entry (2026-09-07) now builds on the prepared
  arrival decision. Native forced insertion and the player's explicit `Spread`
  choice remain distinct; ordinary and leadership-enabled ambush deployment
  reuse the normal game's placement helpers without opening its widgets.
  Exact pending/prepared identities, current native context and independently
  owned bounded routes are validated before mutation. Missing real maps reject
  without consuming alternate-map selection or falling back to a placeholder.
  The normal loader still owns squad/path cleanup, entry quests, temp state,
  soldiers, enemies and AI initialization. Success consumes the sole decision;
  partial failure latches and prevents another world load or RNG reroll.
  Runtime entry rejoins existing fresh-baseline admission and victory/drain
  handling, without leaving a loaded encounter labeled strategic idle.
  Engine-linked arrival tests cover invalid choices/context, missing maps,
  stale actors, cyclic/aliased paths and other queued continuations. A new
  opt-in installed-data driver exercises real A10 loading and native placement
  using explicitly seeded, disposable fixtures rather than a remote player.
  Qualification: all 225 CTests pass (224 execution cases plus the corrected
  architecture gate), all 446 installed-helper Python tests pass, all three
  applications and both opt-in installed drivers build. Logs:
  `/tmp/ja2-coop-entry-ctest.log` (224 execution passes; initial architecture
  assertion corrected in the separate final run),
  `/tmp/ja2-coop-entry-architecture-final.log`, `/tmp/ja2-coop-entry-python.log`,
  `/tmp/ja2-coop-entry-full-build.log`, `/tmp/ja2-coop-entry-all-build.log`.
  The original installed run `ja2-coop-native-entry-y2fe4b7o` is superseded:
  it did not reject a queued fixture invariant dialog. Use the corrected
  installed qualification and ambush regression described above. Reproduce using
  `tests/full_engine_coop_installed_entry.py` with the explicit
  `full_engine_coop_installed_entry` target and an installed-data root.
  Remote travel/decision controls and their permissions, manual deployment,
  remote retreat, autoresolve and remaining native contexts are still unfinished.
  This is **not complete co-op or an installed two-client travel playtest**.
  No protocol version change, release, commit or push was made.
- Native headless pre-battle preparation (2026-09-07) now shares the existing
  PBI's participant/wake, ambush/scout, leadership/deployment, record and action
  rules with the local game UI. Coward morale uses the same native rule too.
  The dedicated runtime prepares a supported pending surface on-foot battle
  once, records the native result and continues waiting for a player decision.
  A logical native battle context supplies sector/participant queries without
  claiming a screen or loading a world. Exact retries return the cached result;
  they cannot reroll an ambush, repeat morale/records or reset the ambush radius.
  Arrival captures retreat flags before native cleanup removes them. Invalid
  context rejects before side effects; partial failure or unhealthy simulation
  RNG latches a host failure without publishing a prepared result. Adjacent
  militia requiring a reinforcement choice, coordination, unconscious-only and
  other unsupported contexts remain pending, not silently answered.
  Native scheduled-arrival tests now cover these restrictions, scout prevention,
  leadership-enabled ambush deployment, bloodcats, retained retreat flags,
  concealment, first-battle facts, morale, stale/corrupt context and RNG failure.
  Low-morale quote flags remain native, without queuing a local portrait on the
  headless host. Teardown of an old runtime cannot clear its replacement's
  logical battle context.
  Qualification: all 225 CTests (including 16 native arrival/preparation cases),
  all 446 installed-helper Python tests, all three applications and the explicit
  installed driver pass. Logs: `/tmp/ja2-coop-prebattle-native-final.log`,
  `/tmp/ja2-coop-prebattle-ctest-final.log` (224 tests),
  `/tmp/ja2-coop-prebattle-architecture-final.log` (architecture gate),
  `/tmp/ja2-coop-prebattle-python.log`, `/tmp/ja2-coop-prebattle-full-build.log`,
  `/tmp/ja2-coop-prebattle-driver-build.log`.
  This is **preparation, not battle entry or complete co-op**. Remote decisions,
  their authority policy, deployment and enter/retreat/autoresolve actions still
  need implementation. No new protocol version or release was made, and no new
  installed two-client/physical-input acceptance run has been performed here.
- Headless native arrival decisions (2026-09-07) now replace worldless dedicated
  NPC/battle/coordination dialogs with a bounded runtime-owned pending queue.
  Native detection still decides whether an interaction exists, including NPC
  exclusions and bloodcat ambushes. Unbound single-player/legacy multiplayer
  keeps its local dialog path. Decisions retain exact group/dialog-group
  incarnations, observation time, sector and native encounter code; multiple
  notices retain FIFO order and identical observations coalesce. Capture errors
  and overflow fail closed without dropping accepted notices or choosing an
  outcome. Arrival interrupts at its exact native event time. Native resume
  eligibility, fixed-step advancement and new travel cannot bypass the hold.
  Cold checkpoints cannot lose these currently unserialized continuations.
  The server logs the pending interaction without repeatedly emitting it.
  Internal NPC replies can acknowledge a finished trip or stop a retained route,
  using native path cleanup and leaving time paused. Wrong/duplicate IDs, changed
  native context and stale group incarnations cannot act on another decision.
  Stop validates all member path links/ownership before freeing any route.
  Nine engine-linked scenarios cover native NPC, enemy, bloodcat and coordinated
  arrivals; real fixed-step event interruption and later-event retention; Lua
  liberation effects; two independent notices; retained-route stop; stale group,
  malformed graph/path and bounded-capacity cases.
  Qualification: all 218 CTests, all 446 installed-helper Python tests, all three
  applications and the explicit installed driver pass. Final verification logs:
  `/tmp/ja2-coop-arrival-ctest-native-final.log` (217 tests),
  `/tmp/ja2-coop-arrival-architecture-final.log` (architecture gate),
  `/tmp/ja2-coop-arrival-python.log`, `/tmp/ja2-coop-arrival-full-build.log`,
  `/tmp/ja2-coop-arrival-driver-build.log`.
  This is **not client-enabled travel, battle entry or complete co-op**. Battle
  and coordination decisions remain pending; the later preparation boundary
  above does not implement deployment/actions, remote controls or authority.
  No installed two-client or physical-input/paint acceptance run was performed
  for this boundary. Test-owned Lua content is not installed Arulco content.
- Native adjacent travel commit (2026-09-07) now starts a validated on-foot trip
  without partially mutating a squad when preparation fails. It replans from
  current native state, allocates each member's separate two-node path and the
  waypoint privately, then atomically inserts the native arrival/warning events.
  Existing queue nodes, IDs and FIFO order survive; failed event allocation or
  capacity checks preserve the queue and next identity as well as actor/group
  state. Stale arrival/warning events are explicit conflicts, not deleted.
  The first commit supports one adjacent leg only. Longer routes, crossing groups
  requiring native event/RNG rescheduling, tactical/pre-battle and event-dispatch
  contexts are rejected without movement. Five-minute town trips post no warning.
  Start neither advances time nor consumes RNG. The native fixed-step clock then
  runs the normal arrival callback. The engine-linked regression now completes
  an A9-to-A10 trip for both mercenaries, clears their finished routes and executes
  a test-owned Lua liberation effect exactly once. Real native group observation
  sees the committed transit state. Fault tests cover event-allocation rollback,
  capacity, duplicate starts, event conflicts, stale members and unsupported
  contexts. The standalone batch test passes ASan/UBSan, including failure of
  every preparation allocation and a damaged queue cycle.
  Qualification: all 209 CTests, all 446 installed-helper Python tests, all three
  applications and the explicit installed driver pass. Logs:
  `/tmp/ja2-coop-travel-commit-ctest.log`, `/tmp/ja2-coop-travel-commit-python.log`,
  `/tmp/ja2-coop-travel-commit-apps-build.log`,
  `/tmp/ja2-coop-travel-commit-batch-asan.log`.
  This is an internal native commit, **not client-enabled travel** or an installed
  two-player acceptance run. The read-only Lua fixture is test campaign content,
  not the installed Arulco script. Multi-leg continuation, crossing-group handling,
  headless NPC/pre-battle interaction, subsequent encounter entry, travel controls
  and permissions remain unfinished. Time leadership grants no travel authority.
- Native strategic travel preflight (2026-09-07) now validates an exact live
  idle surface/on-foot group without relying on map-screen selection or changing
  native simulation state. It reuses the native eligibility and pathfinding
  rules, with isolated cost/output state: another squad's weight cache, Shift and
  GUI plotting flags cannot change the server's candidate route. Actual carried
  weight and survival traits still affect travel times. Preview never wakes or
  collapses a mercenary, writes GUI error text, installs paths/waypoints, creates
  events or advances the clock. Existing local plotting behavior is preserved.
  The planner returns every adjacent leg (up to all 255 across the playable map),
  exact members and total native minutes only after validating the destination
  and timestamp bounds. Stale identities, malformed native lists, existing
  movement, hostiles, native assignment/health/fatigue/quest restrictions and
  unreachable destinations leave the previous output unchanged. The museum's
  room-dependent restriction explicitly requires unavailable tactical context;
  it cannot read a null/stale map table or silently waive the restriction.
  The engine-linked `native_coop_travel` regression exercises those cases with
  the real group/actor directories, eligibility rules, search and cost code,
  including legacy Shift/selected-POW positive controls and a 255-leg route.
  Qualification: all 207 CTests (including architecture boundaries), all 446
  installed-helper Python tests, all three application builds and the explicit
  installed driver pass. Logs: `/tmp/ja2-coop-travel-ctest.log`,
  `/tmp/ja2-coop-travel-python.log`, `/tmp/ja2-coop-travel-apps-build.log`.
  No new installed two-client or physical-input/paint run was performed for
  this internal native-planner step.
  This is a native planning API, **not enabled travel orders**, a new wire
  protocol/UI, an installed sector-travel certificate, or complete co-op.
  The later single-leg commit above supersedes this step's commit gap; broader
  travel/encounter entry and permissions remain unfinished.
- Live friendly strategic groups (2026-09-07) now have an independent,
  server-authoritative observation channel. Both passive clients receive exact
  group/mercenary incarnations, live profiles/assignments, occupied sectors,
  vehicle/transport flags, the next transit sector and its native arrival time,
  plus the final native waypoint. Empty persistent squads and enemy groups are
  excluded. The final waypoint is not a full route or whole-trip ETA.
  The current maximum replacement is 12,352 bytes, bounded to 255 groups/260
  members after the 2026-09-22 correction for all six supported vehicle slots;
  malformed identities, duplicate membership, impossible coordinates and native
  list cycles cannot produce a partial roster. Unavailable is an explicit
  replacement; disconnect clears the cache and a new transport receives a fresh
  snapshot. Native capture failures report a bounded diagnostic and unavailable
  data instead of failing the running campaign. The current development protocol
  version is unchanged. This adds a copied runtime view and a read-only `GROUPS`
  test probe, not a second strategic UI or enabled travel orders.
  Data-free tests cover real native group/actor directories, stale slot reuse,
  live versus persistence-only profiles, native list faults and unchanged paths/
  clocks. Codec, client and actual loopback transport regressions pass; the codec
  also passes ASan/UBSan including every single-bit mutation of its fixture.
  Qualification: all 206 CTests and 446 installed-helper Python tests pass;
  all three applications and the explicit installed driver build. The installed
  two-client run passed create/Ready/private reconnect/checkpoint/cold resume,
  A/B movement, shared group/clock observations, retained time leadership and
  stale-state cleanup. Both clients reported group `30:31` at A9, revision 2,
  with the same four exact mercenary identities/profiles, checked against each
  client's tactical roster and their disjoint assigned-actor sets. Reconnect
  restored that unchanged revision; shutdown returned only `ready:false` from
  each group getter. This installed case was stationary strategically: transit
  fields/final waypoints are native-fixture tested, not an installed travel or
  arrival certification. No new physical input, paint, strategic-speed or
  leader-loss strategic-pause claim. All owned test processes stopped and
  protected installed inputs were unchanged.
  Logs: `/tmp/ja2-coop-groups-ctest.log`,
  `/tmp/ja2-coop-groups-python-final.log`, `/tmp/ja2-coop-groups-installed.log`.
  Evidence root:
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-1pelln1n`
  (`campaign-groups-evidence.json`, `campaign-status-evidence.json`, client/server
  logs). Reproduce with the existing installed smoke command plus
  `--gameplay-client-executable .../build/full_engine_coop_installed_client
  --verify-campaign-status --verify-campaign-groups --keep-artifacts`.
  Sector travel, encounter entry and travel permissions remain separate
  unfinished work; the time leader was not silently granted travel authority.
- Strategic time controls (2026-09-07) are implemented end to end, separately
  from tactical commands. Only the campaign-ready designated leader can request
  pause, 5, 30 or 60 campaign minutes per real second. The interim strategic
  waiting screen exposes `P` / `1` / `2` / `3` with pending/terminal feedback;
  this is not yet a native strategic-map clock widget or sector-travel UI.
  Controls require an established, worldless strategic host on the native map
  screen. Tactical combat, startup/helicopter arrival, world draining and loaded
  worlds cannot be paused or compressed through this path. Native pause locks,
  dialogue, battle and usable-roster checks still apply, without opening a
  headless GUI error dialog. The existing fixed-step scheduler processes time;
  the command itself neither warps time nor clears event interrupts.
  Strategic time pauses when leader loss/unreadiness is detected (also on
  voluntary leader retirement); readiness returning never resumes it. This is
  not a new tactical disconnect-pause policy. Explicit designation/handover and
  leadership persistence across server restart remain open.
  A separate control revision ignores ordinary clock ticks but invalidates
  older resumes on control-state changes. Eligible requests consume it before
  native execution, including native refusals. Exact duplicates return the
  historical result. One bounded result per authenticated transport is reserved
  before mutation and retained through backpressure/same-connection resync;
  results follow the server's clock observation. Reconnect never replays a
  potentially applied resume. No protocol-version bump or legacy compatibility
  path was added.
  Qualification: data-free tests exercise the real native clock and scheduler,
  all three rates, native locks/startup/battle/roster failures, loaded-world and
  tactical exclusions, and subsequent pause stability. Pure authority, codec,
  physical-down/up latch and client tests cover stale/duplicate commands,
  leadership/readiness gates, transport replacement, bounded result retention
  and malformed replies. Production loopback transports cover authenticated
  request queuing and ordered status/result delivery. This does **not** claim a
  new installed two-player strategic-speed/leader-loss acceptance run, physical
  keyboard/paint verification, travel, or full co-op completion.
  All three application variants and the explicit installed driver build;
  all 204 CTests and 436 installed-helper Python tests pass. The new pure
  time-control protocol/authority/input suite also passes ASan and UBSan.
  The final input-owner latch cleanup and exact higher-rate scheduler checks
  are covered by focused retests. Logs: `/tmp/ja2-coop-time-verified-tests.log`,
  `/tmp/ja2-coop-time-python.log`, `/tmp/ja2-coop-time-focused-final.log`.
- Initial live campaign status qualification (2026-09-07) was a read-only,
  session-bound server observation. The native tactical view displays the
  server day/time, phase, native pause flag, time leader and ready-player count;
  the strategic waiting screen can show the same observation without a tactical
  map. That installed run did not exercise time-speed, travel or strategic-map controls.
  The development default is the first observed campaign-ready player (lowest
  identity for a same-pump tie). Disconnect, retirement and tactical-world
  changes retain that identity; reconnect restores readiness. A new server
  session chooses afresh. Explicit designation, handover and durable leadership
  across server restart are not implemented. The strategic time-control entry
  above supersedes this initial status-only implementation's offline-pause gap.
  No hiring/spending/mercenary-command permissions follow from this role.
  All three application variants and the explicit installed driver build. All
  202 CTests (including architecture) and 436 installed-helper Python tests pass.
  The pure status codec/ledger/text suite also passes AddressSanitizer and
  UndefinedBehaviorSanitizer. The matching installed lifecycle qualification
  below passed; this does not complete campaign-time controls or co-op.
- Corrected installed run `_rzq34v5` **passed** creation, private-credential
  reconnect, clean checkpoint/cold resume, A/B movement, clock/leader agreement,
  leader disconnect/reconnect, inventory/controller and shipping Screen swaps,
  worn-equipment restoration, the Screen drop/pickup sequence, portrait capture
  and tactical/campaign stale-state clearing after authority shutdown. Client B
  was the leader: both clients agreed at campaign revision 5 / 111600 seconds,
  A observed B offline at revision 8 / 111602 seconds without taking over, and
  both agreed again at revision 43 / 111634 seconds with B still leader and
  leadership revision unchanged. After shutdown each `CAMPAIGN` response exposed
  only request/kind/`ready:false`, with no retained clock or role fields. The
  consolidated report was successfully saved this time. No test time-control
  commands, setup gear/wounds or explicit interrupt passes/EndTurn were used.
  Three final PNGs were personally inspected: both native views show day 1
  07:00:34 and their correct local leader labels; the native pause flag later
  reads `on`, real portraits and the red cursor are visible, and the selected
  Locksmith Kit shows 99/99. This native pause observation is **not** evidence
  for pause-on-leader-loss. Travel/strategic controls, installed first aid,
  firing/reload and full turn-cycle qualification remain separate.
  All owned processes exited and protected installed inputs remained unchanged.
  Artifacts:
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-_rzq34v5`.
- Installed campaign-status run `7focegwt` reached and passed creation, credential
  reconnect, checkpoint resume, two-client clock/leader agreement, A/B movement,
  leader disconnect without takeover, same-credential leader reconnect,
  inventory/Screen swaps, worn-equipment restoration, Screen drop/pickup,
  portraits and stale tactical/campaign clearing after server shutdown. Its
  overall result was **failure**, however: the final evidence writer did not
  recognize the new `campaign-status` report kind, so no consolidated campaign
  JSON was saved. This was a test-runner integration error, not a runtime
  failure. The writer now recognizes that exact kind and requires explicit
  non-claims for time controls/offline pause; two new regression tests cover
  saving it without overwriting and rejecting inflated coverage. The corrected
  rerun above passed. All owned processes were cleaned up and installed inputs remained
  unchanged. Three captured PNGs were personally inspected: both native views
  display day 1 07:00:34, client B says `Time leader: you`, client A says
  `another player`, real portraits and the red cursor are visible, and the
  inventory readout correctly shows Locksmith Kit 99/99. These images do not
  certify actual time-control input. Artifacts:
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-7focegwt`.
- The ordinary-equipment extension builds all three application variants and
  the explicit installed driver. All 200 CTests and 423 installed-helper Python
  tests pass, including the corrected inspection checks described below. Ten
  native swap/transfer/drop/pickup cases each passed ten repeated runs, including
  armor class/position/stack validation, face compatibility/counterpart changes,
  Nails' vest policy, camouflage refresh and required-light failure containment.
  These fixtures do not certify installed face equipment or painted gear effects.
- The corrected matching installed run `s5vd6oal` **passed** the complete
  requested smoke: campaign creation, Ready, private-credential reconnect,
  checkpoint resume, two-client movement and moved-state recovery, controller
  inventory and two shipping Screen swaps, worn-armor restoration, same-owner
  transfer/return, controller drop/pickup, the twelve-step Screen drop sequence,
  loot-model correlation, portrait capture and stale-state clearing after server
  shutdown. No setup objects/loadouts were injected, no explicit interrupt passes
  or EndTurn were needed, all owned processes exited, and installed input
  metadata remained unchanged. Artifacts are retained under
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-s5vd6oal`.
  Client B's Vinny `1:2` used commands 9..12 to stow his real Locksmith Kit
  6→21, remove vest item 188 into offhand 1→6, restore it 6→1 and restore the
  toolkit 21→6. Private revisions advanced 8→12, both public armor/hand
  projections agreed throughout, and every original slot was restored. AP
  remained 96; this is agreement, not inventory AP-cost certification.
  Client A's Kaboom `0:1` dropped/recovered his real pocket-35 item 924
  (six total rounds) first through the controller, then through shipping Screen
  input. The latter required twelve queued steps, rejected held-key confirmation,
  cancelled safely with Escape and used exactly commands 4/5 to create then
  retire ground identity `7:9`, restoring the original pocket. Combat AP
  76→64→52 verifies 12 AP per drop/pickup. This is real Screen queue coverage,
  not physical OS input, painted loot markers or full hidden objects. All three
  PNGs were personally inspected: intact toolkit 99/99 readout, real
  Vinny/Bull and Kaboom/Gary portraits, and visible red cursor. Installed face
  gear, first aid, firing/reload and full turn-cycle acceptance were not requested
  and gain no qualification from this run.
- Installed equipment run `0bxdziuo` passed creation, private-credential
  reconnect, checkpoint resume, two-client renderer readiness, A/B movement and
  moved-state recovery after client restart. Movement was real-time, not combat
  AP-cost certification. Inventory readiness required one explicit interrupt
  pass and no EndTurn; four controller swaps and two Screen swaps restored the
  original owner summaries. The complete run then **failed** in its old
  inspection-only test: both its helper and driver still treated ordinary vest
  slot 1 as read-only. Clicking it with the tool selected unintentionally
  submitted command 9, which the native authority rejected (reason 12), and the
  later source-toggle expectation timed out. This is a test-path defect, not a
  successful equipment test. Equipment removal/restoration, transfer, drop,
  new drop-input, portraits and final disconnect checks were not reached.
  No runtime/replication failure was logged; test processes were cleaned up and
  installed input metadata remained unchanged. Retained artifacts:
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-0bxdziuo`.
  The corrected helper and rebuilt driver now share the shipping 0..6/14..54
  swap-location policy for inspection safety, while the existing two-swap UI
  test remains hand/pocket-only. Inspection selects an actually unsupported
  worn-LBE/opaque item, and any unexpected command/receipt change aborts before
  another input. Regression tests cover ordinary armor not being read-only,
  old-inventory visibility and command-side-effect rejection.
- Ordinary whole-stack pocket drop is implemented and narrowly qualified: intent kind
  14, retained native journal tag 39, detached allocation before publication,
  and an `X` → release → `X` confirmation in the existing inventory panel.
  All three matching application variants and the installed driver compile.
  Both native drop fixtures pass, and all four native drop/pickup fixtures pass
  ten repeated runs each. All 196 CTests pass (195 regression cases plus the
  architecture suite), as do 354 installed-helper Python tests. The matching
  installed run below passed, but this is not full co-op or release completion.
  Protocol and journal versions remain unchanged.
- The matching installed `ffmlbafa` run passed creation, Ready, private-credential
  reconnect, clean checkpoint/cold resume, renderer-ready two-client A/B movement,
  moved-state preservation after B restarted, ordinary inventory controller and
  actual Screen equip/restore, same-owner transfer/return, drop/pickup, and
  shutdown-to-reconnecting cleanup without stale public state. No objects or
  loadouts were injected, and installed input metadata remained unchanged.
  Evidence is retained under
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-installed-smoke-ffmlbafa`.
  In `drop-evidence.json`, client A's Vinny `1:2` dropped pocket 25's existing
  item 77 stack (two magazines, 12 total rounds) at grid 4711 with command 11,
  then recovered exact ground identity `7:8` into the original pocket with
  command 12. Owner revisions advanced 10→11→12 and combat AP 92→80→68:
  exactly 12 native AP for each action, with matching public state and all
  original carried/ground/nearby summaries restored. The between-action copied
  loot model positively exposed that one authorized nonmedical marker at
  `(723,134)`; after pickup both selected clients' marker models were empty.
  This certifies controller execution and exposed summary/identity/model
  conservation, not physical X/P input, painted loot pixels or installed opaque
  object graphs. All three retained PNGs were visually inspected: the inventory
  kit readout, Vinny/Bull and Kaboom/Gary rosters, and red cursor render. Firing,
  reload, first aid and a full turn cycle were not requested in this run and
  gain no new qualification from it.
- The nearby-loot build compiles all three application variants and the
  explicitly rebuilt installed driver. All 193 CTests and 333 installed-helper
  Python tests pass. The two native pickup fixtures each pass ten repeated
  runs, now including nearby candidate/projection checks: radius and floor
  boundaries, no row wrap, persistent individual visibility, debug-show-all
  isolation, hidden ownership suppression, medical-point classification,
  nearest-128 selection across 169 real tile pools and unchanged revisions on
  repeated capture. Codec/session/client tests reject malformed, noncanonical
  or out-of-bounds markers and prove that a location hint cannot authorize
  pickup. UI tests cover static terrain/roof/render-height composition,
  clipping, hover raster, stale context, modal/actor priority and one-frame
  overlay clearing. The read-only installed verifier distinguishes coherent
  empty/offscreen views from positive marker-model observations; those unit
  tests do not certify installed marker paint, mouse input or pickup.
  No protocol versions were incremented.
- Installed run `ja2-coop-installed-smoke-tvrlp4sq` passed campaign creation,
  credential-preserving reconnect, checkpoint resume, both clients' movement
  and moved-state preservation after tactical reconnect. Movement was in real
  time, so this proves replica/AP agreement, not combat movement cost. On client
  A, Vinny's four controller swaps and two actual Screen swaps restored his
  inventory (private revision 2→8). Commands 9 and 10 gave his ammunition pocket
  25→Bull's pocket 26 and returned it, with private revisions 8/1→9/2 and
  2/9→3/10 and exactly 2 combat AP charged to each merc in both directions.
  One explicit interrupt pass preceded inventory readiness; no EndTurn was
  submitted. All three screenshots were personally inspected: Vinny/Bull and
  Kaboom/Gary stock portraits, Locksmith Kit tool points 99/99, intact inventory
  labels and visible red software pointer. The read-only loot correlation
  passed on its first attempt for both current owner scopes; both lists were
  empty. This is not installed marker paint, marker-click or pickup evidence.

  The complete smoke did **not** pass: its later fire stage exhausted its
  90-second deadline without an eligible public hostile target or any FIRE
  submission. The reported state-request timeout was misleading: both client
  logs contain that exact request 626 at revision 5838, with zero hostiles and
  advancing earlier revisions. No runtime/replication failure or attack-busy
  underflow was logged. Fire, reload, the final shared turn-cycle check and
  post-shutdown stale-state check were not completed on this build. Test-owned
  processes exited during cleanup and installed input metadata remained
  unchanged. Earlier combat evidence below is historical, not a substitute for
  this incomplete matching-build run.
  The fire probe now preserves the original failure plus deadline status,
  last public-target/candidate counts and submitted-command observations.
  Six additional regression tests cover deadline crossing and genuine probe
  failures without loosening acceptance or retrying gameplay. This diagnostic
  update was unit-tested after the run; the installed failure above is retained.
- The final ground-pickup build compiles all three application variants and
  the explicitly rebuilt installed driver. All 191 CTests (including the
  architecture and tile-access guards) and 313 installed-helper Python tests
  pass. Ground-pickup native fixtures pass ten consecutive runs each, including
  exact whole-stack medical-point/list-node conservation, native combat and
  real-time AP behavior, unchanged AP on rejection, competing/duplicate
  requests, retired/reused item incarnations and removal-callback failure
  containment. Real 66/67-item pools verify the 64-entry cap, sorted dense
  summaries, an ownership marker at the tail excluding the whole pool, and
  unchanged revisions on repeated capture. Mirror divergence fails without
  identity repair or changed caller output. Codec/session/host/client/UI tests
  cover exact sent-item/revision admission, malformed frames, atomic private
  replacement before Applied, context cancellation, modal isolation and panel
  geometry. No protocol/journal versions were incremented.
- Installed run `ja2-coop-installed-smoke-8i21hcir` passed campaign creation,
  credential-preserving reconnect, clean checkpoint resume, both clients'
  movement and moved-state preservation after tactical reconnect. Vinny's four
  controller swaps and two actual Screen click swaps restored his original
  inventory, advancing private revision 2→8 (movement had already advanced it).
  Command 9 gave Vinny's ammunition pocket 25→Bull's empty pocket 26, advancing
  revisions 8/1→9/2; command 10 returned it, advancing Bull/Vinny 2/9→3/10.
  Both directions charged exactly 2 native combat AP to each merc, with exact
  summary restoration and unrelated owner inventories unchanged. Fire consumed
  one round with replica/AP agreement, not combat-cost certification. Reload
  added one round with native combat-cost verification and exposed ordinary
  reserves decreasing 6→5; the shared turn cycle advanced 1→4 with two explicit
  interrupt passes. All three screenshots were visually inspected: stock
  Kaboom/Gary and Vinny/Bull portraits, Vinny's Locksmith Kit tool points 99/99,
  unclipped inventory text and the visible red software pointer. All test-owned
  processes exited and installed input metadata stayed unchanged.
  The 412 ready-state records contained 824 owner inventory observations with
  ground context present, but every observed ground list was empty. This run
  does not prove installed pickup, the P/mouse path, kit acquisition or treatment.
  It preceded only an equivalent checked tile-accessor cleanup and additional
  native fixture assertions; the final application/driver rebuild is separate.
- The same-owner transfer build compiles all three application variants and the
  explicitly rebuilt installed driver. All 189 CTests (including the architecture
  guard) and 313 installed-helper Python tests pass. Both isolated native transfer
  tests pass ten repeated runs. Coverage includes exact whole-stack kit/ammo
  conservation, both actors' AP, stale objects/identities/poses, LOS and native
  pocket/LBE restrictions, unchanged opaque offhands in pocket-only transfers,
  real hand-equipment/palette roundtrips, immediate recipient directory refresh,
  and post-mutation animation failure containment. Network tests cover both
  owners/revision tokens, duplicate receipts, both private replacements preceding
  Applied, and deferred ownership changes with a bounded watchdog that sends no
  stale state or receipts. Client tests cover source/recipient selection,
  cancellation, state invalidation, panel rendering and blocked terrain input.
  These fixture results do not certify cross-player trading, ground pickup or
  the installed transfer panel's mouse-input path.
- Installed run `ja2-coop-installed-smoke-77nvyo83` passed campaign create,
  credential-preserving reconnect, checkpoint resume, both clients' movement
  and moved-state recovery after tactical reconnect. Client B's Vinny completed
  four controller swaps and two actual Screen click swaps, restoring the original
  summaries and advancing private revision 1→7. The new controller transfer gave
  Vinny's whole ammunition stack from pocket 25 to Bull's empty pocket 26, then
  returned it exactly: command 9 advanced their revisions 7/1→8/2, and command 10
  advanced Bull/Vinny 2/8→3/9. Each direction charged exactly 2 native combat AP
  to each merc. Both complete owner summaries and public hands were restored;
  unrelated owner inventories stayed unchanged. The test made exactly two
  transfer submissions and needed no readiness interrupt pass or EndTurn.
  Both transfer checks used the real controller, not the Screen's G/click path.
  The retained records also passed the helper's two final hardening checks:
  all 393 ready-state observations had complete owner caches; command 9's six
  and command 10's 79 Applied observations each retained one identical receipt.
  All three PNGs were visually inspected: Kaboom/Gary on client A, Vinny/Bull on
  reconnected client B, and Vinny's Locksmith Kit details (tool points 99/99).
  Portraits, borders, labels and the red software pointer remain visible and
  unclipped. No transfer-mode screenshot was captured. Fire consumed one round
  with replica AP agreement (not combat-cost certification); reload added one
  round with combat-cost and exposed ordinary reserve-conservation checks.
  One shared EndTurn returned ordinary player turn 1→4 with two interrupt passes.
  Test-owned processes exited, disconnect cleared stale client state, and the
  installed input metadata remained unchanged. This is not ground pickup,
  installed first aid, cross-player trading or full campaign qualification.
- The global-v13 medical-service build compiles all three application variants
  and the installed driver. All 187 CTests, including the architecture guard, and 300 build-free
  installed-helper Python tests pass. The native first-aid fixture and all three
  isolated inventory fixtures each pass ten repeated runs. Native medical tests
  cover real startup/continuation, provider and healthy-recipient Stop, truthful
  critical-recipient rejection, self-service representation and unresolved/
  private/retired patient capture. Wire/replica/HUD tests cover service-only
  changes, canonical rejection, zero bleeding without inferred completion,
  exact-incarnation replacement, UTF-16 patient names and bounded text. Service
  changes are gameplay-significant even when an animation frame also advances.
  Native inventory roundtrips now verify equipment-derived camouflage in both
  hands, native caps, unchanged applied camouflage and exact AP/object/journal
  behavior. A genuine palette-refresh failure after mutation invalidates the
  world, charges no AP and cannot replay the swap. These are fixture/regression
  results, not installed treatment, kit acquisition or full inventory completion.
- The matching global-v13 installed run `ja2-coop-installed-smoke-dxc2zizx`
  passed campaign create/reconnect/checkpoint resume, movement from both clients
  and preservation of moved state after tactical reconnect. Vinny on client A
  completed four controller swaps and two real Screen click swaps, restoring the
  original typed summaries/public primary and advancing private revisions 1→7.
  Inventory readiness needed no interrupt pass or EndTurn. All three retained
  PNGs were visually inspected: Vinny/Bull on client A, Kaboom/Gary on reconnected
  client B, and Vinny's Locksmith Kit inventory details (`Tool points`, first/total
  99). Portraits, selection borders and text remain unclipped; the red software
  cursor is visible. Fire and reload each changed loaded ammunition by one round
  with native combat AP checks. The reload's exposed ordinary reserve rounds
  decreased 24→23, private revision 2→3, in one attempt. One shared EndTurn
  returned the ordinary player turn 4→7 with two explicit interrupt passes;
  the convergence check now also validates medical-service descriptors. All
  test-owned processes exited, clients cleared stale state after disconnect,
  and installed-content metadata was unchanged. This is matching-build
  integration evidence, not an installed first-aid action, camouflage-bonus
  measurement or full inventory/campaign completion.
- The initial global-v13 installed attempt `ja2-coop-installed-smoke-b9s332we`
  completed normal-client reconnect and checkpoint resume, but its separately
  excluded installed-driver target had not been rebuilt with the normal apps.
  Both tactical drivers were rejected at bootstrap; no gameplay was certified.
  The driver was then explicitly rebuilt before the matching-binary rerun.
- The global-v12 static-portrait build compiles all three application variants
  and the installed driver. All 187 CTests, including the architecture guard,
  and 294 build-free installed-helper Python tests pass. Native capture and pure cache fixtures
  each pass ten repeated runs. Native tests cover profile/face differences,
  IMP faces, 151–154 aliases, absent/out-of-range profiles, applied-camouflage
  priority and unchanged simulation RNG/legacy face bindings. The shipping
  native blitter passes exact face-only writes and restrictive/empty/inverted
  clipping restoration, plus fourteen malformed asset cases rejected before
  writes. Wire/delta/replica tests cover descriptor-only changes, canonical
  rejection and replacement; cache tests cover six-slot limits, revocation,
  missing assets and same-actor camouflage fallback. Installed screenshots
  remain a separate acceptance check, not something those fixtures certify.
- The matching global-v12 installed run `ja2-coop-installed-smoke-5uie3bbh`
  passed campaign create/reconnect/checkpoint resume, movement from both clients
  and moved-state preservation after tactical reconnect. Both native roster PNGs
  were subsequently visually inspected: client A shows Kaboom and Gary, and
  reconnected client B shows Vinny and Bull, with actual stock portraits inside
  the face rectangles, intact names/meters/selection borders and visible red
  software cursors. `portraits-evidence.json` records authoritative descriptor
  agreement and capture scope; the automated probe does not claim visual QA.
  Installed IMP/camouflage variants remain unverified beyond fixtures. Four
  controller swaps and two real Screen click swaps restored the original typed
  inventory summaries/public primary loadout, advancing private revisions 1→7;
  inventory readiness needed no interrupt pass or EndTurn. Fire consumed one
  round on both replicas (AP agreement only, not combat AP certification).
  Reload added one loaded round with native combat AP cost and exact exposed
  ordinary reserve rounds 6→5, private revision 2→3, in one attempt. This is
  aggregate ordinary-round evidence, not hidden LBE/full-object or per-ammunition-
  type conservation. One shared EndTurn advanced the ordinary player turn 1→4
  with three explicit interrupt passes. All test-owned processes exited,
  disconnected clients cleared stale state, and installed-content metadata was
  unchanged. Actual medical treatment and a complete campaign remain unverified.
- The global-v11 typed-inventory build compiles all three application variants
  and the installed driver. All 184 CTests, including the architecture guard,
  and 277 build-free installed-helper Python tests pass. Ordinary ammunition, medical kits and tool
  kits now expose exact whole-stack totals and distinct units; other ordinary
  items show first-object condition. Native tests cover non-first-object changes,
  depleted first kits with later points, unsigned ammunition above 32,767,
  the 255-object maximum, transitions to opaque attachment state and semantic-only
  revision changes. All three isolated inventory fixtures also pass ten repeats.
  Network tests reject conflicting metrics at the same private revision and
  replace them at a new revision while retaining owner/baseline/receipt barriers.
  This is bounded summary coverage, not complete inventory replication.
- The matching global-v11 installed run `ja2-coop-installed-smoke-pydoxj8j`
  passed campaign create/reconnect/checkpoint resume, movement from both clients
  and moved-state preservation after tactical reconnect. Four controller swaps
  and two real Screen click swaps restored all original typed summaries and the
  public primary loadout; private revisions advanced 1→7. The inspected native
  PNG shows Vinny's Locksmith Kit as `Tool points`, `First 99`, `Total 99`, with
  the red software cursor visible and the sidebar text unclipped. Its eight-input
  probe also checked that inspecting an unsupported equipment location preserved
  the swap source, then cancelled that source before capture. `inventory-evidence.json`
  records these separate actions and observations. Fire and reload each changed
  loaded ammunition by one round with native combat AP checks. The optional
  combined inventory/reload certificate observed ordinary reserve rounds 24→23
  for actor 2:3, private revision 2→3, exactly matching the one loaded round added
  in a single reload attempt. `reload-reserve-evidence.json` retains the original
  and resulting summaries. This proves aggregate exposed ordinary rounds, not
  hidden LBE, complete objects or per-ammunition-type conservation. One shared
  EndTurn advanced the ordinary player turn 1→4 with one explicit interrupt pass;
  inventory readiness needed no pass or EndTurn. All test-owned processes exited,
  disconnected clients cleared stale state, and installed-content metadata was
  unchanged. Actual medical treatment remains unverified in installed play.
- The passive-client missing pointer is fixed: both loading/reconnect and game
  frames restore the native software cursor after rendering, without invoking
  legacy tactical hover/aim hooks or inheriting a roof offset. The rebuilt three
  application variants and installed driver pass all 184 CTests (including the
  architecture scan). Native screenshot regressions verify visible pixels at
  the mouse position, recovery after hiding, inherited-clip restoration and no
  framebuffer trails. The subsequent installed run `ja2-coop-installed-smoke-oick7hka`
  also produced a visually inspected inventory screenshot with the red game
  pointer visible. A manual two-window focus check remains unperformed.
- The global-v10 cursor/inventory-click build compiles all three application variants
  and the installed co-op driver. All 183 non-architecture CTests and 258
  build-free installed-smoke Python tests pass. The full architecture scan also
  passes, including ACK progress and one-message-budget private-publication
  barriers. These are regression results, not proof of the installed equipping
  acceptance below.
- The native inventory default, post-mutation-failure and missing-animation
  fixtures each passed ten repeated runs. The default fixture now additionally
  verifies occupied loaded-gun/kit and two-ammunition-object pocket roundtrips,
  preserving complete ordinary-state fingerprints, a single retained command
  and native zero-AP costs for same-type locations. Those extra item definitions
  and animation surfaces are explicitly synthetic, not installed-content proof.
- The global-v10 installed run `ja2-coop-installed-smoke-nx773iq8` passed
  campaign creation, client reconnect, cold checkpoint resume, movement from
  both clients and preservation of moved actor state after reconnect. It then
  failed inventory prerequisites without submitting a swap: a native interrupt
  allowed actor 2:3 to act, while actor 1:2 carried the suitable ordinary kit.
  No inventory screenshot, equipping outcome or later combat action was certified
  by that run. The probe must advance that interrupt through the existing exact
  eligible-actor pass intent before requiring an ordinary-turn inventory action;
  bypassing native eligibility is not a fix.
- With that readiness fix, `ja2-coop-installed-smoke-oick7hka` passed the full
  installed lifecycle and movement/reconnect checks, four exact interrupt passes
  without EndTurn during readiness, ordinary gun/locksmith-kit equip/restore,
  two-object reserve-stack pocket/restore, and `I`/inspect/screenshot/`Esc` through
  the shipping inventory screen. The owner inventory revision advanced 1→5;
  both public primary projections agreed and original summaries were restored.
  Native fire consumed one round (AP agreement only), reload restored one round
  with combat AP cost, and one shared EndTurn returned player turn 4→7 with two
  further interrupt passes. The cursor is visible in the inspected native PNG.
  This run predates the extra click-driven equip/restore probe: its four swaps
  used the shipping controller through the test driver, not mouse clicks.
- The subsequent matching-build run `ja2-coop-installed-smoke-silm340q` passed
  the full lifecycle again, including both ordinary source/destination-click
  swaps on the actual Screen-selected Vinny. UI commands 7 and 8 advanced the
  private revision 5→6→7 and restored the original summaries/public primary.
  The inspected native PNG shows the red pointer and the unclipped `Inspect only`
  warning. `inventory-evidence.json` retains separate readiness, four controller
  actions, two UI actions and screenshot evidence. This run needed no readiness
  or turn-cycle interrupt passes; the previous run supplies that separate coverage.
  Fire consumed one round, reload restored one, both with combat AP checks;
  the ordinary player turn advanced 1→4 after one shared EndTurn. All test-owned
  processes exited and installed-content metadata remained unchanged. This
  validates bounded equipping, not full inventory graphs or installed first aid.
- The 2026-09-05 validation finished with all three application variants and
  the installed co-op driver building successfully, all 178 registered CTests
  passing (177 regression tests and the architecture guard), and 184 build-free
  installed-smoke Python tests passing. Each of the three isolated first-aid
  failure/standing-start cases also passed ten repeated runs.
  These are regression results, not completion of the acceptance items below.
- The installed two-client lifecycle `ja2-coop-installed-smoke-s912um1h`
  exercised movement from both clients, live client reconnect, aimed fire,
  reload, shared-team EndTurn, an explicit serial-bound interrupt pass, return
  to an ordinary player turn, and cleanup/reconnection after server loss.
  These were **pre-medical binaries**. This is bounded native turn-cycle and
  replica-convergence evidence, not a complete firefight or campaign soak.
  See [installed evidence](MULTIPLAYER_ARCHITECTURE.md#installed-turn-cycle-evidence)
  and the [installed lifecycle driver](../tests/full_engine_coop_installed_process_smoke.py).
- The matching global-v9 medical-state build subsequently passed the same
  lifecycle in `ja2-coop-installed-smoke-uh2nikua`: combat-cost fire and reload,
  player turn 4 to 7, four explicit interrupt passes, and strict two-client
  bleeding/held-kit-state agreement. This validates the new wire integration,
  not an installed first-aid action: no kit was equipped or treatment requested.
- First-aid initiation now has wire, authority and native regression coverage.
  It requires a usable kit already equipped and a distinct adjacent wounded
  teammate. Applied means treatment started, not treatment completed.
  Native continuation is also covered: the data-free fixture supplies the normal
  animation-completion marker, then runs real team services to prove reduced
  bleeding, consumed kit points, treatment AP cost and authoritative Stop
  cancellation. This is not an installed animation/treatment proof. The game
  already calls services at turn end and during real-time turns. Installed/manual
  first aid and a medical-kit acquisition/equipping flow remain unproved; the
  installed equipped locksmith kit is a tool kit, not a medical kit.
  Entry points: [intent vocabulary](../Multiplayer/CoopTacticalIntent.h),
  [native command execution](<../Tactical/Simulation Commands.cpp>), and
  [fresh-process native fixtures](../tests/ja2_headless_tests.cpp).
  The isolated [startup-failure fixtures](../tests/authoritative_first_aid_failure_tests.cpp)
  additionally pass real post-AP/service allocation failure, ignored native
  animation-load failure, and successful standing-to-kneeling initiation with
  pending `START_AID`. Partial failures invalidate the world, cannot produce
  Applied, and cannot repeat treatment on a forced later drain. They verify the
  native queue and observer-source boundary, not an installed network failure
  or completed bandaging.
- `EstablishedStrategicCold` accepts a bounded, validated living on-foot
  wounded/travelling roster and explicitly stops compression and pauses native
  time. Direct native inspection and policy tests cover classification and
  non-mutation; they do **not** prove a travelling/wounded disk save/load cycle.
  Existing accepted stationary mixed rosters retain their prior launch policy.
  Entry points: [classifier](../Ja2/DedicatedCoopMissionBootstrap.cpp),
  [policy](../Ja2/DedicatedCoopMissionPolicy.h), and
  [runtime lifecycle](../Ja2/DedicatedCoopRuntime.cpp).

## Ordered completion acceptance

### 1. Owner-only inventory and usable mercenary panels

- Replicate the complete authorized inventory to its controlling owner,
  including reserve ammunition, stacks, attachments and LBE; do not leak it
  through a public actor snapshot. Keep observer equipment projections bounded.
- Inspect, equip, swap and transfer through validated server intents with exact
  actor/item identity, revision checks, truthful rejection and no ambiguous replay.
- Show usable loadouts, item names and actual manifest-bound portraits instead
  of placeholder faces. Both clients must see appropriate public equipment
  changes; reconnect must replace stale private and public inventory state.
- Acceptance: a player finds and equips a carried kit or weapon using the game
  interface, without a console, fixture injection or client-local mutation.

Start at [snapshot state](../Engine/Adapters/JA2/TacticalWorldSnapshot.h),
[authority](../Multiplayer/CoopTacticalIntent.cpp),
[native inventory gateways](../Ja2/TacticalInventoryUiHost.cpp), and
[passive presentation](../Ja2/FullEngineCoopClientPresentationPassiveUi.cpp).

The first bounded slice is implemented for validation: press `I` in the passive
game view to inspect the selected owned merc's carried slot summaries. Click an
ordinary item in a helmet, vest, leggings, face, hand or pocket slot, then another
supported slot to request a whole-stack swap; click the selected source again
to cancel it, or `Esc`/`I` to
close. Item names and graphics come from the verified local content, while slot
contents and the independent inventory revision come from the server. Orange
`!` slots are inspect-only in this slice (what a merc wears on vest, thighs
and back moves as well since "Vests, rigs and packs" below). Placement, pocket capacity, backpack
access, two-handed restrictions, AP, idle state and object proofs are checked
again by the native authority. Armor must match its native equipment position;
face items must remain compatible with the other equipped face item. The native
Nails leather-jacket restriction is retained without opening a server dialogue.
There is no local item cursor or speculative swap.

Same-owner transfers now use the same panel: select an ordinary hand/pocket
item, press `G`, cycle nearby owned recipients with `Tab`/`[`/`]`, and click an
empty supported destination. The heading shows giver, recipient and stack.
`Esc`/`G` cancels; neither client's inventory is modified speculatively. Changes
to either private revision, ownership, baseline, world or eligibility cancel the
selection. During an active interrupt the client offers it only when both mercs
are interrupt-eligible (each spends AP), matching the authority; never while an
interrupt is resolving. Ordinary pocket drop follows the same rule for the
selected merc.

The retained `TransferInventoryItemCommand` follows stock inventory-panel rules:
two conscious human mercs, native distance/LOS and pocket capacity checks, a
3-AP combat admission gate and 2 AP charged to each after placement. Both exact
actors and object/pose proofs are revalidated at execution. Commands involving
hands retain checked equipment/palette continuations. Pocket-to-pocket transfers
leave hands untouched, including unsupported offhand objects, and skip those
irrelevant continuations. Any post-mutation failure invalidates world integrity
instead of returning an ordinary rejection that could be retried.

Both private inventory revisions must have been sent to the same owner before
admission; all pending owner inventory replacements precede terminal receipts.
Actor reassignments defer while retained native commands are pending, preserving
the ownership under which they were admitted. Exact unchanged assignments stay
idempotent. This is not cross-player consent or a general-purpose trade system.

Basic ground pickup now uses the same owner-private inventory stream. The server
lists at most 64 visible, neutral, ordinary items on the merc's exact tile/floor,
with exact native item incarnations and typed whole-stack summaries. Tile,
item-state or list changes advance the private inventory revision. A hidden
OWNERSHIP marker excludes the entire pool; hidden/trapped/armed/complex objects
are not offered. Read-only capture never discovers items or repairs identities.

`I` → `P` browses that list, `Tab`/`[`/`]` chooses an item and an empty pocket click
requests one whole-stack pickup. `Esc`/`P` cancels; `I` closes. Busy mercs can
inspect the list but cannot submit. Stale pose, owner, assignment, revision or
baseline cancels the selection. One retained native command rechecks identity,
actor/pool/object state, slot capacity and AP; it moves existing object storage,
removes the native pool entry/graphic, retires the exact item incarnation and
charges the native pickup cost once. A competing/duplicate request cannot take
the same item again. Post-mutation failure invalidates world integrity instead
of advertising success or replaying the move.

Nearby discovered ordinary piles now have bounded location-only markers in the
normal game view: same floor, within 12 tiles, nearest 128 tile locations. A
cross identifies positive ordinary medical supplies, not treatment readiness.
Click a marker to request normal movement, then use `I`/`P` or click the marker
under the selected merc to browse the exact pickup list. The view neither
discovers hidden items nor offers owned pools, and the location hint itself
cannot authorize pickup. Copied owner/revision/pose/camera context gates clicks;
the static renderer clears old overlays when selection or loot changes.

This is not full loot handling: automatic walking-and-pickup chains,
hidden-item discovery, theft/ownership reactions, disarming, complex objects,
merging, splitting, broader drop placement and installed medical-supply acquisition still need
implementation or qualification. The driver can observe the authoritative
ground list and submit the controller-only `PICKUP` operation; neither is proof
that an installed pickup or the shipping P/mouse flow has been exercised.

Ordinary whole-stack pocket drop is now implemented as another bounded native
command. In `I`, select a supported ordinary pocket stack (slots 14–54), press
`X`, release it, then press `X` again to confirm. The modal identifies the item
and count; `Esc` cancels and `I` closes without moving anything. Held-key repeats
cannot confirm. Hands/equipment, splitting and complex objects are excluded.
Changed private revision, owner, assignments, session/world/baseline, actor pose
or readiness cancels the confirmation. Clicking the world or another inventory
slot while confirming cannot move the merc or drop the item.

The server alone decides placement: the merc's exact dry ground-level
(`FIRST_LEVEL`) tile must have no item pool, live world item, mine marker,
roof/overhead rendering node or unsupported structure. There is no relocation,
container placement, ownership/trap conversion or client-chosen destination.
The checked insertion path prepares detached world-item storage, graphic/pool
nodes and identity capacity before rechecking source and placement. It then
publishes one fresh identity and links the complete pool/graphic without further
allocation, preserving exact object storage, including unrelated world objects
during vector growth. Success requires a canonical-empty source and the exact
new ordinary ground object before charging the native basic pickup AP cost once
(no AP charge in real time). Ordinary pre-mutation rejection leaves items/AP
unchanged; an integrity failure after publication poisons the world rather than
reporting an ordinary retryable rejection or Applied. Native fixtures cover
allocation-failure sweeps through successful nonempty-vector growth, exact
unrelated action-item/attachment storage preservation, retired-slot reuse,
identity exhaustion, stale/duplicate rejection, ambidextrous AP and backpack
access. Direct `MemAlloc` failure injection remains untested; cleanup of both
detached native nodes after a later C++ allocation failure is covered. The
matching installed drop→pickup evidence above is positive; physical X/P input,
broader placement and installed medical-supply acquisition remain unqualified.

The additional `--verify-drop-input` installed probe queues a fixed twelve-step
sequence through the shipping Screen: open/select, arm, held repeat, Escape
cancel, reselect/arm/release/confirm, open pickup, recover into the original
pocket and close. It requires no gameplay before confirmation, exactly two
Applied commands and exact carried/ground restoration. This is queued Screen
input coverage, not physical OS mouse/keyboard or painted-marker verification.
`--verify-equipment` separately exercises controller-backed worn-armor removal
and restoration, including explicit offhand stowing when needed; it does not
certify physical armor-slot clicks or face-equipment graphics.

Automatic walking/pickup is separate: it needs a cancellable
server-owned continuation and fresh exact-item checks on arrival, not an
automatic follow-up inferred from a location-only marker.

The static portrait slice is implemented and installed-verified for stock faces:
authoritative normal/IMP face identity and applied camouflage feed a bounded six-slot static-image cache in
the stock TEAM roster. Missing/corrupt art stays neutral; there is no cold client
profile lookup, random face initialization or local tactical simulation. Animated
faces, speech and facial equipment overlays are not part of this slice.

This is not complete inventory replication: summaries include item/count/first
native status, typed whole-stack ammo/medical/tool totals and an explicit
unsupported-complexity marker, not complete stack objects, attachments or active
LBE graphs. The panel labels those resource kinds separately from condition;
opaque objects retain unknown semantics and no invented total. Ordinary item classes currently cover
guns, ammunition, blades/throwing knives, armor, medical/tool kits, face items
and plain miscellaneous objects with no traps, attachments or alternate union
payload. Miscellaneous first-status values retain an unknown metric; moving a
canteen does not implement drinking or prove its water resources. World-control
markers are excluded regardless of their item class;
ordinary armor and face slots now participate in same-actor swaps alongside
hands and pockets. Equipped LBE locations, cross-player transfers,
occupied-destination exchanges between mercs, splitting,
merging and automatic stowing remain unsupported. The
native first-status union is ammunition quantity for ammo, not always condition.
Private object-state fingerprints detect observed ordinary changes; they are not
persistent item identities or proof against every unobserved remove/reinsert cycle.

The command is a single retained `SwapInventorySlotsCommand` (journal tag 36).
Both destinations, object state, AP and equipment continuations are validated
before success. Existing quick-item/UI helpers may move or stow items before
reporting failure, so they are not used as network validators.

The retained swap now also refreshes native equipment-derived camouflage, as the
stock inventory path does. Held weapons can grant those bonuses even in the
existing hand/pocket slice. Face-slot changes also preflight and refresh native
personal lighting through a checked continuation; daylight or disabled personal
lighting is a legitimate no-op, while failed required light creation is not.
Face-pair proofs include the unchanged opposite slot, and all swaps still require
ordinary public-hand object proofs: an opaque offhand can therefore block an
otherwise ordinary armor swap. Palette or required-light failure after mutation
invalidates world integrity rather than returning Applied or allowing a repeated
swap. These extensions reuse the existing intent and journal tag without version
increments; transfer and drop retain their narrower location restrictions.

The retained command design must not recursively dispatch equipment commands:
the runtime intentionally forbids recursive command execution. Use one
journaled swap parent and a private, checked native equipment-application core
shared with the existing system-command path. Preserve left-to-right equipment
effects and expose failures after mutation as integrity failures, not replayable
rejections. The checked native dispatch-reporting overload distinguishes Applied,
Discarded and deferred outcomes; it is groundwork, not that parent command.
The command processor intentionally retains throwing commands. Any composite
that can throw after inventory mutation must invalidate world integrity before
propagating, refuse further mutation on re-entry, and stop publication before
terminal receipts can use stale state. Merely throwing is not an atomic rollback.

The `coop.inventory.owner` channel sends bounded full summary replacements only
to the controlling peer after its baseline ACK. Frames are tied to the current
session, world, baseline, owner and exact actor. Assignment replacement, resync,
disconnect and baseline replacement clear private state and modal choices.
Public actor/delta payloads still carry only their existing equipment projection.
`TacticalInventoryUiHost` stores UI actor identities; it is not the native
inventory mutation boundary.

Each actor has an independent monotonic inventory revision: a reserve-slot change
need not change the public snapshot. The server accepts only the latest staged
and sent private token, then rechecks native state before queueing the command.
The reliable ordered transport sends private replacement state before terminal
receipts unlock input; it reuses the acknowledged baseline recovery barrier, not
a separate private-frame ACK. Sends are limited to two owner frames per peer per
flush with a rotating actor cursor. A pending private replacement is a logical
receipt barrier, not socket backpressure: inbound ACKs must still be consumed,
including when a flush exhausts its message budget. Complex stacks, recursive attachments and
separately referenced LBE containers still need their own bounded representation
and acceptance tests before this can be called complete inventory support.

There is an additional confidentiality limit: campaign synchronization currently
sends the same complete native checkpoint to every admitted peer. An owner-only
live stream cannot hide checkpoint-era inventories from a modified client.
Sanitize or replace that checkpoint transfer before claiming inventory secrecy
or using this bootstrap for adversarial PvP.

Passive artwork uses content-loaded item names/graphics and the authority-selected
portrait descriptor with native 151–154 aliases and camouflage fallback. The
implemented cache draws static STI frame zero in the six visible 48-by-43 face
rectangles without initializing live face objects or consuming simulation RNG.
Absent/unsupported art retains the silhouette. Descriptor codecs, invalidation,
clipping and cleanup have fixture coverage; distinct stock faces have installed
screenshot evidence above.

### 2. First aid through the normal game flow

- Select a medic, equip a kit, approach a teammate, start treatment, and visibly
  follow native bleeding, kit-use and AP changes on both clients.
- Cover obstruction, depleted kits, unsupported actors, ownership, interruption,
  cancellation and reconnect. Distinguish initiation from ongoing treatment and
  completion; never certify healing from an Applied receipt alone.
- Acceptance: an installed two-client test and manual wounded-teammate scenario
  complete this flow using the same shipping controls and authority path.

Start at [client controller](../Ja2/FullEngineCoopClientController.cpp),
[native commands](<../Tactical/Simulation Commands.cpp>), and
[medical services](../Tactical/TacticalActorMedicalSession.cpp).

Native service activity is now replicated separately from bleeding/kit outcomes.
The HUD distinguishes providing and receiving aid, resolves an exact published
patient's current bleeding, and clears departed/replaced patient details. A zero
bleeding value is not a completion signal while native service remains active.
Repeated patient clicks do not become accidental movement; explicit Stop still
cancels native service, with incapacitated recipients prompted to select the medic.
This is presentation of actual authority state, not local treatment simulation,
automatic supply acquisition, self-treatment input or installed treatment proof.

The opt-in installed first-aid verifier requires an already equipped real medical
kit and an eligible adjacent wounded teammate. It submits at most one AID and
requires both replicas to expose the exact service relation, consumed kit points
and reduced bleeding or improved critical health. It does not prepare the scene,
advance turns or infer treatment from initiation. Stock starters without those
prerequisites fail explicitly; unit coverage is not installed medical acceptance.

### 3. Authoritative campaign travel and subsequent encounters

- User-confirmed policy (2026-09-22): any campaign-ready player may order shared
  travel and choose supported battles, hire mercenaries and spend shared funds.
  One designated leader manages campaign time advancement and speed. The
  development default selects the lowest peer identity in the first observed
  campaign-ready cohort and retains that leader across disconnect.
  Strategic pause/speeds and pause-on-leader-loss are implemented with the
  qualification limits above. Shared no-gear hiring now uses the same control
  barrier and passes the pending-hire qualification above. Explicit time-leader
  designation/handover and other shared spending remain open.

- Live campaign phase/time/leader and occupied friendly-group observations are
  implemented. Group identities, membership, sectors, next-leg times and final
  destinations are replicated, as is the exact front pending arrival and its
  native preparation stage. The protocol-14 action API and ordinary client
  Screen now submit supported travel and encounter choices. Full route
  presentation remains open. Qualify observations separately from actual
  travel/time controls.
- Player-driven adjacent travel now uses native movement validation and event
  processing; qualify it with the implemented time controls in the installed
  workflow.
  No teleportation, skipped campaign events or client clocks.
  `CanEntireMovementGroupMercIsInMove` also checks unrelated map-screen-selected
  actors, and `CanCharacterBeAwakened` can mark fatigue collapse even when called
  as an eligibility check. Neither belongs in passive observation capture.
  The native preflight now reuses those underlying rules without these side
  effects, uses isolated fastest-route costs and returns a validated complete
  candidate. The separate native single-leg commit now prepares storage/events
  before mutation and has a real peaceful native-clock/arrival/Lua regression.
  Remote travel requests now reach that single-leg boundary; multi-leg and
  crossing movement still need safe native continuation/rescheduling boundaries.
  `AddWaypointToPGroup` starts movement on the first waypoint; rebuilding paths
  deletes old arrival events before validation. Travel needs a deliberate native
  command boundary, not direct use of these functions as a read-only preview or
  a supposedly atomic network setter.
- Extract a headless-safe encounter-entry action: the existing pre-battle GUI
  callback is not a server API. Preserve encounter, deployment and quest rules.
  Worldless native arrivals now pause into exact pending NPC/battle/coordination
  decisions without opening dialogs, and internal NPC acknowledge/stop is
  supported. Native headless preparation now shares local PBI rules and caches
  the result exactly once for supported surface on-foot battles. It preserves
  ambush/deployment/retreat restrictions and leaves militia reinforcement and
  other unsupported questions pending. A separate explicit entry action now
  supports native forced insertion and player-selected Spread through the
  actual loader. It shares the native placement rules and rejects partial
  failures without replay. Explicit native retreat is also implemented for
  supported on-foot squads, preserving movement events and enemy response while
  leaving time paused. Shared-player requests and client controls now reach
  these supported boundaries. Manual deployment, autoresolve and other native
  contexts remain open. Pending decisions continue blocking time,
  new travel and checkpoints until their supported explicit action succeeds.
- Reuse world draining, fresh-baseline admission and cold checkpoint boundaries
  for departure, arrival, battle entry, victory and subsequent re-entry.
- Acceptance: both players finish the starter encounter, choose a destination,
  travel, enter another encounter and return to shared campaign play. Peaceful
  travel alone or a paused pre-battle screen does not complete this item.

Start at [dedicated runtime](../Ja2/DedicatedCoopRuntime.cpp),
[group identities](../Ja2/StrategicGroupHost.h),
[native pathing](<../Strategic/Strategic Pathing.cpp>),
[movement eligibility](<../Strategic/Map Screen Interface.cpp>),
[campaign clock](<../Strategic/Game Clock.cpp>), and
[pre-battle entry](<../Strategic/PreBattle Interface.cpp>).

### 4. Shared campaign decisions, money and mercenary ownership

- Provide authoritative hiring, contracts, shared funds and roster assignment;
  present the same committed outcomes to both clients.
- The confirmed policy allows any campaign-ready player to hire, spend shared
  funds, order travel and choose supported battles. Initial no-gear AIM hiring,
  its salary/deposit transaction, client controls, and shipping native
  arrival/restore after controlled victory are qualified. Original paid gear
  also has two-client purchase/checkpoint and observed native cold-restore proof
  above; other equipment/contract flows remain open. Complete other
  money/contract transactions under that policy;
  time leadership grants no exclusive campaign-action privilege. Actor
  reassignment and recovery of an offline player's actors still need explicit
  ownership workflows.
- Acceptance: concurrent requests cannot double-spend, overwrite ownership or
  strand a required turn/interrupt indefinitely when a peer disconnects.

Start at [assignment policy](../Multiplayer/CoopActorAssignmentPolicy.cpp),
[session authority](../Multiplayer/FullEngineCoopServerSession.cpp),
[mercenary hiring](<../Tactical/Merc Hiring.cpp>), and
[campaign runtime](../Ja2/DedicatedCoopRuntime.cpp).

### 5. Save/resume at meaningful campaign boundaries

- Prove actual disk save/load for wounded and travelling rosters, subsequent
  sectors, shared funds, inventory and ownership policy—not only classifiers.
- Preserve reconnect identity and avoid command replay across every supported
  resume path; state explicitly when a new server session requires fresh admission.
- Active tactical worlds currently cannot checkpoint: stopping mid-battle can
  retain only the last valid cold campaign generation. This is a real limitation,
  not live-battle persistence. Implement and qualify active-battle saving before
  claiming uninterrupted save-anywhere co-op; until then expose the restriction.
- Acceptance: controlled stop, restart and interrupted-save recovery restore
  the documented checkpoint without hidden rollback, duplication or stalled peers.

Start at [checkpoint eligibility](../Engine/Core/DedicatedCheckpointEligibility.cpp),
[campaign store](../Ja2/DedicatedCampaignStore.cpp),
[save bridge](../Ja2/DedicatedCampaignSaveBridge.h), and
[client transport](../Multiplayer/FullEngineCoopClientTransport.cpp).

### 6. Broader combat, loot, visibility and compatibility

- Close unsupported combat/action flows needed for campaign play, including
  broader weapons, richer world-item pickup/drop placement, loot and relevant interactions.
- Verify per-peer authorized visibility and fog, hidden actors/items, deaths,
  changing geometry and replacement baselines; rendering is not visibility proof.
- Keep single-player and legacy multiplayer regressions separate and tested.
  Any future PvP migration needs its own rules, ownership, secrecy and acceptance.

Start at [tactical observer](../Ja2/TacticalWorldObserverHost.cpp),
[tactical authority](../Multiplayer/CoopTacticalIntent.cpp),
[replica](../Multiplayer/FullEngineCoopSnapshotReplica.cpp), and
[legacy multiplayer](../Multiplayer/client.cpp).

### 7. Full two-client campaign qualification

- Run an extended installed/manual campaign with actual controls: inventory,
  treatment, multiple encounters, travel, hiring, loot, saves and resumes.
- Include independent clients, repeated disconnect/rejoin, late joins, exhausted
  resources and rejected actions. Check host outcomes and both client views.
- Completion requires observed playable outcomes and recoverable failures across
  that flow. Passing unit tests or one isolated successful action is not a substitute.


On 2026-09-29, PRs #900, #901, #903, #904, #905, #906, #907, #908, #909
and #910 merged after all 15 exact-head checks passed. #904's Windows-only
`SendMessage` macro collision was corrected in the fixture; forced-macro
negative/positive checks passed before the corrected CI run. #909 merged as
`a9c2241c9dae61039da3113488e03af20ec913c8`; #910 merged as
`391c4a08dbf11fc276de97dd8b07421094607927`.

The narrow ROOT RINF/SCHD/PCVW integration passed 28 normal and 28 ASan tests,
shipping links, both expected negative controls and architecture (1164.71 s).
Installed run `ja2-coop-legacy-passive-refresh-bwr8f6rp` then passed the actual
legacy upgrade, two-client admission, follower reconnect and cold restart with
seven clean process exits. The original paid-flight generation 15 was cloned;
the shipping ASan host published generation 16 with all six strict sections
before any client launched. Time remained paused at minute 2250, with the same
five mercenaries and balance 11357. Clean shutdown published generation 17;
cold admission retained exactly that save/manifest identity without another
refresh, both clients restored into a fresh epoch, and final shutdown published
18. The source campaign, ancestry, installed inputs, frozen sources, caches and
binaries remained unchanged throughout. The exact generation-16 save/manifest
bytes are preserved alongside the evidence; a separate audit verified every
inspector SHA against its checkpoint record.

This qualifies a worldless legacy checkpoint upgrade and ordinary passive
reconnect/cold resume. It does not qualify active tactical checkpoints, passive
global-state isolation, rendered labels, physical input, first aid or an
unseeded battle. Evidence: `coop-artifacts/2026-09-28/runs/ja2-coop-legacy-passive-refresh-bwr8f6rp/legacy-passive-refresh-evidence.json`
(SHA256 `df30100c6d3df8aeb520e6a24bf9e5588a2b6b3e434a58dd2c176cd68e6f351a`).

The reviewed #909 saved-idle repair has now been applied surgically to ROOT's
five native creation/animation files and its existing fixture. Shipping links
and 14 integrated regressions passed normally (3.70 s) and under ASan (6.26 s),
including saved-idle reconstruction, movement, route continuation, passive
checkpoints and first-aid success/failure cases. The first-aid shipping modal is
separately under review; a queued-key handoff bug at campaign/tactical ownership changes
was found and corrected before integration. No installed first-aid success is
claimed.


## Installed shipping medical continuation (2026-09-29)

PR [#911](https://github.com/tais/1vibe13/pull/911) merged at
`bdf93768c53e830722d84cecca25a122cda2e466` and
[#912](https://github.com/tais/1vibe13/pull/912) at
`ccd216655c13857672adeff40811d22fa736f8b8`, each after all 15 checks passed.
The revision-bound inventory controller is draft
[PR #913](https://github.com/tais/1vibe13/pull/913), exact
`58674d6b9c6c209ae5b788ed97d15c5f6822303b`; independent composition review,
shipping build, three focused tests, architecture and ASan registration pass.
The panel and atomic medical capability remain separately preserved local work
pending the prerequisite merges and their final checks.

The reviewed 12-path ROOT medical Screen/driver integration preserves ROOT's
session protocol 19 and outer tactical wire 6. Shipping server/client builds,
21/21 focused tests normally and under ASan, architecture (1290.14 s), and ASan
coverage (190 executable targets / 164 explicit plus dependencies) pass.
The first ASan attempt had one NotRun because an existing roster-text-plan target
was not built; explicitly building that target yielded 21/21 without source edits.
All 491 unrelated pre-existing dirty/untracked paths were preserved.
Final validation and source/cache/binary hashes are indexed by
`medical-ui-root-graft/root-freeze-summary.json` under the dated artifact root.

Installed run `ja2-coop-shipping-medical-session-c3a1irt7` used the frozen ASan
server and normal installed client, resuming the preserved paid-flight campaign.
Both clients retained the five-person roster and $11357; the nonleader ordered
all five travel legs and native B13 entry. The initial kit swap command 1 was
explicitly rejected with status 2 / reason 9 (**NotBaselineReady**, not
RevisionMismatch). Its inventory and AP remained unchanged. One ordinary owner
reconnect exited the old client cleanly and retained assignments and private
inventory under a fresh baseline (1 to 3). Private cache delivery followed the
first public Ready observation; a later read-only check verified complete caches.
A new explicit kit selection then produced command 2, rejected with status 2 /
reason 12 (**GameplayRejected**), revision 6883. All owned slot data, equipment,
positions, health and kit points remained unchanged, with no AP charge. The
native preflight cause is still unidentified. No movement, fire, end-turn or
first-aid input followed. This is not treatment qualification.

The operator explicitly closed for `inventory-gameplay-rejection` and exited 0.
All three client processes exited 0; the server returned 2 because active-world
checkpointing remains unsupported. The original evidence/private states, assets,
binaries, frozen sources/helpers and ancestry all remained unchanged. The
separate `shipping-medical-attempt-audit.json` verifies rejected-command
conservation and scope. A read-only debugger attach was denied by the OS and did
not access or mutate the process. The next diagnostic must identify the existing
native inventory predicate without weakening acceptance. No physical-input,
paint, first-aid or complete-campaign qualification is claimed.

## Stationary aim poses for inventory and first aid (2026-11-25)

Armed mercs that move in combat walk weapon-ready, and native
`settleIntoStationaryStance` keeps the weapon raised when they stop: they end in
`AIM_RIFLE_STAND` (12) or the crouched/prone/dual-wield equivalent. The swap and
first-aid gates accepted only `STANDING`, `CROUCHING` and `PRONE`, and the swap
also rejected every `ANIM_FIREREADY` state. A rifle-armed merc in combat could
therefore not equip a kit or start first aid until a different-height stance
change, unlike the stock inventory panel and first aid.

The native gates now also accept the six settled aim poses `AIM_RIFLE_STAND`,
`AIM_RIFLE_CROUCH`, `AIM_RIFLE_PRONE`, `AIM_DUAL_STAND`, `AIM_DUAL_CROUCH` and
`AIM_DUAL_PRONE` (`IsStationaryAimPose` in `Tactical/Simulation Commands.cpp`).
The stock hand refresh then settles the pose; replacing a raised rifle while
standing plays `LOWER_RIFLE`. READY/SHOOT/END/RAISE/LOWER transitions remain
rejected, as do all pending-work checks (`ALTERNATIVE AIM` was refused too until
2026-12-15, see "A fought battle: what it found"). The client's
medical selection accepts the same poses with a matching stance. Native fixtures
cover crouched-aim kit equip/unequip, the standing rifle-for-kit swap, rejected
transitions, and first-aid preflight from every aim pose for medic and patient
at the same-height idle cost.

This removes the most likely cause of the B13 `GameplayRejected` kit swap above
(first input after hostile entry; the same swap succeeded before combat). That
run's logs no longer exist, so the cause is not confirmed; rerun the installed
medical flow with `JA2_COOP_INVENTORY_DIAGNOSTIC=1` to qualify it.

Transfer, ground pickup and drop now share the same rule through
`IsUnsettledFireReadyPose`: a fire-ready state is rejected unless it is one of
the six settled aim poses, and out-of-range states fail closed. Pickup and drop
have no animation; a transfer that touches a hand reuses the stock hand
refresh. Fixtures cover every aim pose for both transfer roles, pickup at the
same-height idle cost, drop at the stock cost, and rejection of unsettled
fire-ready and firing states. `PUNCH_BREATH`, `NINJA_BREATH` and `KNIFE_BREATH`
count as settled since 2026-12-15.

## Secured sectors stay loaded after victory (2026-11-25)

Previously the dedicated server froze admission and unloaded the world on the
first committed victory, so players could never loot, treat, talk or move in a
won sector. A victory now *secures* the sector instead:

- `StarterMissionState::PeacefulTactical` keeps the world loaded. (First
  shipped with the campaign clock paused; since 2026-11-28 the clock runs
  there as in single player, see "The clock runs in a won sector" below.)
- The campaign status carries a runtime-scoped `securedSector` token (wire
  bytes 121–124, zero otherwise, valid only in the tactical phase).
- Any ready player may end peaceful play with the new campaign action
  `ReturnToMap` (kind 11) bound to that token. In the client, `W` arms it and a
  separate `Enter` confirms (`Esc` cancels); held keys, a stale token, another
  pending request or any modal decision disarms it.
- The runtime only records the accepted request. The frame loop waits until
  every campaign receipt has been delivered and a fresh-baseline boundary is
  reached, then reuses the existing post-combat unload, drain and cold
  checkpoint path. Hostiles reappearing reopen the encounter.

Installed evidence (`tests/full_engine_coop_installed_peaceful_sector.py`, test
host `starter-victory` seeds only enemy incapacitation in a newly created
campaign's starter battle): both clients saw the same secured sector for 12
held samples, moved authoritatively there, client B armed and confirmed the
return through queued Screen input, the server committed the strategic
checkpoint, and the shipping host resumed it cold. Queued Screen input, not
physical OS input or painted pixels; seeded victory, not unseeded combat.

`controlled_battle_return.py --outcome victory` now performs the same explicit
return before expecting the checkpoint. Its other chain probes pin one
historical cohort (profiles, balance) and need the campaign driver before they
can be replayed on a fresh campaign.

### Peaceful sector entry from the map

From worldless strategic play any ready player may load a group's own
player-held sector, surface or underground, with the campaign action
`EnterSector` (kind 12: the exact group plus its displayed sector). On the map,
`E` arms it for the selected group and a separate `Enter` confirms; with a
pending arrival decision `E` keeps answering that decision instead.

`EnterDedicatedCoopSector` refuses vehicles, travelling or routed
groups and any sector with hostiles (those go through native arrival and battle
decisions), publishes the map selection, passes `CanGoToTacticalInSector`, and
loads the world with `SetCurrentWorldSector`. The sector is secured on entry:
the same `PeacefulTactical` state and `ReturnToMap` apply, with the won-battle
requirement replaced by the hostile-free proof, and a separate narrow unload
wrapper (`UnloadCurrentWorldForDedicatedCoopPeacefulReturn`) that requires no
hostiles, no combat and no traversal.

Installed evidence: the peaceful-sector probe now also re-enters A9 from the map
after the first return (client A, queued `E` + `Enter`), observes the second
secured sector on both clients, returns through client A, commits the strategic
checkpoint and resumes cold on the shipping host.

### Exit grids (stairs, trapdoors, tunnels)

In a secured sector any ready player may move a whole on-foot group through a
native exit grid with the campaign action `TakeExitGrid` (kind 13: the secured
sector token plus the group). In the client, `U` arms it for the selected
merc's group and a separate `Enter` confirms; at least one member must stand on
the exit grid.

- `PlanDedicatedCoopExitGridTraversal` is read-only: the group must be in the
  loaded sector, every member conscious and controllable, all occupied exit
  grids must lead to one destination. Enemies there are no obstacle; see "The
  stairs into the enemy were refused".
- The accepted plan is rechecked immediately before leaving; any change
  abandons the traversal and the players stay in the secured sector.
- The squad leaves through the ordinary shared return. Only after the cold
  strategic checkpoint does `ApplyDedicatedCoopExitGridRelocation` apply the
  stock exit-grid insertion (`INSERTION_CODE_GRIDNO` at the destination grid,
  exit-grid re-entry direction) and `SetGroupSectorValue`, worldless: the
  native unload check inside `SetGroupSectorValue` would otherwise tear down a
  live co-op world outside the drain path (a native fixture crashes without
  this guard). The server then enters the destination.

Miguel's basement is not an exit grid in stock: Fatima's NPC action moves the
squad there with a fade. That belongs to the NPC dialogue work. A10 has no
surface exit grid, so the installed exit-grid step is not exercised yet;
`native_coop_exit_grid_tests` covers planning against a real native exit-grid
table and the worldless relocation.

### Two fixes found by the installed probes

- After an in-process return to the map, player mercs kept a stale in-sector
  flag, so the travel commit refused the next order. Every earlier travel probe
  had cold-restarted first. Both co-op unload wrappers now release the unloaded
  sector's mercs through the native `RemoveSoldierFromTacticalSector`, matching
  a cold load.
- After a confirmed return the client stopped routing the `Enter` key-up to the
  secured-sector input, so a later `Enter` looked like a held repeat. Releases
  now always reach it.

Installed evidence (`full_engine_coop_installed_exit_grid.py`): seeded A9
victory, shared return, in-process travel A9→A10 by the non-leader, leader time
control, peaceful A10 arrival, `E`+`Enter` entry of A10, secured A10, shared
return, checkpoint and shipping cold resume.

## Phase 2.1: talking to NPCs

The server runs the stock talk panel headless (`gTalkPanel`, `Converse`, the
dialogue queue; the game stays paused while a conversation is open, as it does
in single player). Players only ever see a replicated copy of it.

### Conversation channel (read-only)

`coop.conversation` (544 bytes, `Multiplayer/CoopConversation.h`) carries the
one open conversation, or an empty record: its identity, the NPC and merc
(profiles and exact actor identities), the initiating player, whether a line is
still being spoken, and the current subtitle (up to 240 UTF-16 units). The
server observes the panel with `CaptureDedicatedCoopConversation`, which never
opens, advances or closes it, and publishes a new revision to every ready peer
whenever the content changes. Clients first drew the NPC's name and the
wrapped subtitle at the top of the tactical view; since 11.27a they draw
stock's talk panel.

### Starting and answering

Two tactical intents drive it:

- `Talk` (kind 15, a 6-byte target identity). In the client, `K` addresses the
  nearest visible non-hostile NPC within the stock talk radius of the selected
  merc. The server preflights it with `PrepareDedicatedCoopTalk`: peaceful real
  time (no combat), no open talk panel (a merc's idle chatter does not block:
  the stock start queues behind it), an exact controllable
  merc and an exact profiled NPC on the same level within `NPC_TALK_RADIUS`.
  It then retains the native `StartConversationCommand`. The requesting peer is
  remembered for exactly that merc/NPC pair and becomes the initiator when the
  panel opens. A panel opened by native gameplay (an NPC walking up) has no
  initiator; then any owner of the merc may answer.
- `Converse` (kind 16: conversation identity plus approach; 1 friendly,
  2 direct, 3 threaten, 4 recruit, 5 repeat, 0 leave). While a conversation is
  open the client is modal, as the stock panel is: only the answering player's
  answers do anything. They were the keys `1`-`5` and `Esc`, shown as a hint
  once the line had been spoken; since 11.27a they are clicks on the panel's
  rows and Done, and Esc.
  The server binds the answer to the published conversation, its merc and its
  initiator, and retains `AuthoritativeConverseCommand` (journal tag 40). At
  execution it re-checks that exact panel is open and idle, then runs only the
  stock button paths: `Converse(...)` or `HandleTalkingMenuEscape(TRUE, FALSE)`.

Unit coverage: wire layouts and validation in `coop_conversation_tests` and
`coop_tactical_authority_tests`, the journal round trip in
`simulation_command_world_object_model_tests`, host translation and
legacy-first rejection in `dedicated_coop_tactical_host_tests`.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`): after a
seeded A9 victory, client A walks its selected merc to Fatima (the team must
see her first; the test host logs NPC positions so the probe knows where to
walk) and presses `K`. Both replicas show "Why are you here?". Only A may
answer, and A's `1` brings her friendly reply ("How could it be that you were
sent by Enrico? ...") on both replicas, then `Esc` closes the panel on both.
Negative control: with the answer executor disabled the panel opens but the
line never advances and the probe fails at that step.

Not yet: NPC actions such as the basement fade and recruiting, and a choice
among several NPCs in range (`K` always takes the nearest). The server plays no speech audio; the speaking flag is
the native dialogue state (a line active or queued), which the stock
subtitle-only timing ends.

## Phase 2.3: giving items to NPCs

`GiveItem` (intent kind 17: NPC identity, source slot, inventory revision)
hands the whole object in one hand or pocket slot to an adjacent NPC, the way
dropping the cursor item on them does in single player. In the client: open the
inventory, click the item, press `K`; the nearest visible NPC is the recipient.

The server prepares `AuthoritativeGiveItemCommand` (journal tag 41) against
the client's exact inventory revision, the merc's pose and fingerprints, the
source object's fingerprint and the NPC's grid. At execution it re-checks all of
it plus peaceful real time, no open talk panel and adjacency, and refuses
shopkeepers (their give opens the shop GUI, which co-op does not support yet)
and recruited RPCs. Then it runs the stock path:

- The authority has no item cursor, so the source slot is emptied first and the
  object travels only in the native pending give (`SoldierGiveItem`). If no give
  pends, the object goes straight back into its slot; a mismatch marks the
  world invalid.
- The NPC keeps or returns the item in its native conversation
  (`APPROACH_GIVINGITEM`). Two native fallbacks would put a returned item on
  the item cursor; in dedicated co-op it goes to the giver, or their tile when
  their inventory is full. A give that fails during its animation does the same.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`, extended):
after the Fatima conversation, the client owning Enrico's letter opens its
inventory, clicks the letter, presses `K`; the letter leaves the merc's
inventory and Fatima's panel opens on both replicas with "Hmmm... A letter from
Enrico Chivaldori. He has not forgotten us...". Negative control: with the give
executor discarding, the client gets a terminal Discarded receipt, keeps the
letter and the probe fails at that step.

Two observations from repeated runs:

- A `K` pressed right after a walk is sometimes refused as `NotBaselineReady`
  (the client has not yet acknowledged the latest world revision). Nothing
  executes; pressing again works. The probe retries such refusals, as the
  movement probe already does. A client that held the key until caught up
  would be friendlier.
- Merc chatter (a line playing with no talk panel open) is frequent while
  paused in a secured sector. Talk and give first also required that no line
  be playing; single player refuses only while a talk panel is open (the stock
  conversation start queues behind chatter), so co-op now does the same.
- After a completed give the spent `MERC_GIVEITEM` stayed pending (stock
  clears it with the next UI command), and the co-op move gate refuses any
  merc with a pending action, so the giver could never move again. In
  dedicated co-op the give now clears its own spent action. The probe follows
  Fatima after "Follow me" to prove it: the giver walks up to her and the stock
  PC-near trigger leads her on (negative control: without the clear the walk is
  refused and the probe fails there).
- Two early anomalies (a give that never got a receipt, then five gives
  discarded exactly as under the negative control) were stale test hosts: the
  default `ninja` target does not relink `full_engine_coop_installed_entry`,
  so those runs used a server built before the give existed, then the control
  build. Probe binaries must be built by name. The give resolver also names
  each refusal stage under `JA2_COOP_INVENTORY_DIAGNOSTIC=1`.

## Phase 2.4a: following Fatima into A10

Fatima's quote records (the test host prints them) script the rest of the
Omerta opening. After "Follow me" she walks a chain of waypoints in A9; at each
she waits until a merc is within twice the talk radius (`PCsNearNPC`, the
stock named-NPC AI). Her last A9 record tags her `QUOTE_ACTION_ID_TRAVERSE_EAST`:
she does not walk off the map herself; when the squad leaves the sector, the
stock unload (`HandleDefiniteUnloadingOfWorld` -> `HandleNPCChangesForTacticalTraversal`)
moves her profile one sector east. The co-op unload wrappers run that same
native unload, so co-op needs nothing new for the crossing: the players return
to the map, travel to A10 and enter it peacefully, and she is there, back on
her script (her done-traversal record waits for a merc again).

An earlier note called her stop at the second A9 waypoint "not understood":
that is this design, not a stall.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`, extended):
after the letter the giver follows Fatima across her A9 waypoints until she is
tagged to traverse east; the squad returns through `W` + `Enter`, the
non-leader orders A9 -> A10, the leader runs time, `E` + `Enter` enters A10,
and Fatima is standing at her A10 entry grid (17806). The A9 -> A10 travel and
entry steps are now a shared helper (`travel_and_enter_a10`), also used by the
exit-grid probe, which still passes.

## Phase 2.4b: the hideout cutscene as a co-op traversal

In A10 Fatima leads on through her waypoints (17806, 17188, 11911, 9177, 8373)
the same way, and at 8373 fires `NPC_ACTION_GOTO_HIDEOUT`. Natively that action
moves the current squad with `SetGroupSectorValue` (whose unload check tears
down a live world outside the co-op drain path), fades out, loads the basement
directly, edits the surface map (crate moved, trapdoor added) and starts
Carlos's conversation on the fade-in. On the dedicated co-op server:

- The action keeps its stock bookkeeping: the exit grid it adds at the hideout
  entry (recorded in the map temp file, so players can always take it later
  with `U` + `Enter`), and Fatima and Dimitri moved to the basement. Instead of
  the squad move and fade it only flags a request.
- The runtime takes the request during peaceful play and plans a scripted
  traversal (`PlanDedicatedCoopScriptedTraversal`): the group of the conscious
  merc nearest Fatima (the squad that followed her; stock's "current squad"
  means nothing on the server), the same whole-group readiness as an exit grid,
  the stock destination and the stock `BASEMENT_ENTRY_n` grid for each member.
- It leaves through the shared return like an exit grid: re-planned
  (`ReplanDedicatedCoopTraversal`) just before leaving, cold checkpoint, then the
  worldless relocation with per-member grids and no exit-grid facing. Only then
  does it apply the stock surface edits to the unloaded A10 map, and once the
  basement is secured it starts Carlos's record 1, the stock fade-in welcome.

Native coverage (`native_coop_exit_grid_tests`): scripted planning without an
exit-grid tile, per-member grids (the last reused), refused destinations and
grids, readiness, replanning of both plan kinds, and a scripted relocation.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`, extended):
from the A10 entry the probe keeps a merc near Fatima at each waypoint; at 8373
the server logs "hideout traversal accepted to (10,1,1) with 4 mercs", returns
through the checkpoint, relocates the group, enters the basement peacefully and
starts the welcome, and both clients show Carlos's conversation ("Do not move
and no one will die."). Negative control: with the deferral disabled the native
cutscene runs, the clients lose their world and the probe fails.

## Phase 2.4c: Miguel reads the letter

No new authority code: after Carlos's welcome the stock basement chain plays
by itself. Carlos, Dimitri, Fatima, Carlos and Miguel each open a conversation
(NPC-opened panels, answerable only by the owner of the addressed merc), every
line is spoken on both replicas and each panel closes on its own; Fatima's
`NPC_ACTION_FATIMA_GIVE_LETTER` hands the letter to Miguel NPC to NPC through
the stock give, and he reads it, setting `FACT_MIGUEL_READ_LETTER`. That fact
is what lets Omerta's loyalty rise and militia training start (Phase 3).

Installed evidence: the dialogue probe now ends when the test host reports
fact 23 set, after "I do not... Let me see this letter." and Fatima's "Here...".
The whole Omerta opening, from the first word to Fatima to Miguel reading the
letter, now runs through co-op Screen input on the dedicated server.

### Scripted NPC-to-NPC scenes

After Fatima's "Here..." the chain goes on (Ira, then Miguel), but the talk
panel's other party is now Fatima, not a player merc. Capture used to skip such
panels, so the replicas showed nothing while the server kept the last panel
open, waiting for the stock "Done", and every later talk was refused as busy:
a dead end. Now:

- The conversation record carries an NPC-source flag (byte 60; a strict
  boolean, reserved bytes 61-63 stay zero), and capture accepts any profiled
  in-sector soldier as the other party when it is not a player merc.
- Any player may close such a scene, and only close it: the client sends the
  leave with one of its own mercs as the actor; the server accepts only
  approach 0 for an NPC-source panel; `AuthoritativeConverseCommand` now names
  the panel's source profile, and the executor refuses anything but a leave
  when that source is not the commanding merc and not a player merc.

Installed evidence: after the letter the probe closes every idle panel; the
last one (Miguel to Fatima: "Find him and tell him no more than you need
to...") is flagged as a scene and is closed by the other client, after which
the basement is quiet.

## Phase 2.4d: recruiting Ira

With the basement quiet, a player walks up to Ira, presses `K` and answers `4`
(recruit). The stock records accept ("All right. I could be of help...") and
`RecruitRPC` moves her onto the player team. Stock does that by creating a new
player-team soldier (a new actor identity) and removing the civilian one. The
server already handled this correctly: the new controllable actor changes the
assignment set, every peer gets a fresh baseline carrying the new assignments
together with the snapshot that first shows her, and the round-robin policy
gives her to one player.

The client did not. Its presentation checked the new assignment list against
the passive UI model of the previous revision, before synchronizing the new
snapshot, found no such actor and rejected the presentation ("renderer proxy
world does not match snapshot"). It now stores the assignments and leaves their
validation to the interface synchronization of the revision that introduces
them; the incremental check remains for assignment changes within an already
synchronized revision.

Whether Ira accepts is stock logic: it depends on the recruiting merc
(leadership, personality, her opinion) and town loyalty, so a refusal ("Sounds
interesting, but I'm not sure of you.") is a legitimate outcome. The probe
recruits like a player would: if she refuses, it closes her panel, selects the
next merc with `Tab` and tries again, first the acting player's mercs, then the
other player's. In the passing runs so far the first merc was accepted, so that
retry path is not yet exercised. `K` addresses the nearest visible NPC, and a
bystander (profile 114) sometimes stands nearer than Ira; the probe first moves
until Ira is the talk target.

Installed evidence: the dialogue probe ends with Ira on the player team on both
replicas and in exactly one player's assignments. The run before this fix, with
the same probe, failed at exactly that step with the presentation rejection.

## Phase 3.1a: merc assignments on the strategic map

The campaign action `SetAssignment` (kind 14) assigns one merc: the request's
decision packs the merc's identity (slot | incarnation << 16), `destinationX`
holds a co-op assignment code and `destinationY` its parameter, so the 56-byte
request layout is unchanged. Codes: 1 squad (parameter: squad number, 0 = any),
2 doctor, 3 patient, 4 repair (items), 5 train self (parameter: stat, 1-based
health .. medical), 7 rest, 8 wake up. Code 6 is militia training (Phase 3.1b,
below).

- Any ready player may assign any merc, as with shared travel, but only in the
  worldless strategic phase: the stock setters remove mercs from squads and
  rebuild movement groups, which must never happen under a live co-op world.
- `ApplyDedicatedCoopAssignment` runs only the stock gates (`CanCharacterSquad`,
  `CanCharacterDoctor`, `CanCharacterPatient`, `CanCharacterRepair`,
  `CanCharacterTrainStat`, `SetMercAsleep`'s own `CanCharacterSleep` check) and
  setters (`AddCharacterToSquad` / `AddCharacterToAnySquad`, `SetSoldierAssignment`,
  `SetMercAsleep` / `SetMercAwake` without warnings), then re-evaluates idle mercs
  as the map screen loop would. A gate's refusal is a native rejection with a
  reason code, never a failure.
- Client: on the strategic map `O` opens assignment mode for the selected
  group; Tab / `[` `]` pick the merc, Up/Down the assignment, Left/Right the stat
  to train, Enter submits, Esc leaves. The HUD shows the pending choice.

Installed evidence (`full_engine_coop_installed_assignments.py`): after the
seeded A9 victory and the shared return, client A presses `O`, Down x4,
Right x3, Enter: the merc trains strength (native assignment 47, its own
group) on both replicas; `O` + Enter puts it back on a squad; a doctor order for
a merc without a medical kit comes back as a stock refusal. Negative control:
with the native self-training call removed, the receipt is a rejection and the
probe fails at that step.

## Phase 3.1b: militia training and leaving the hideout

Stock asks the player to confirm and pay a per-session fee in a pop-up when a
merc starts training militia in an unpaid sector. In co-op the order itself is
the confirmation: `TrainMilitia` (code 6) checks `CanCharacterTrainMilitia`
first, then `PayForDedicatedCoopMilitiaTraining` charges exactly the stock price
for the merc's own surface sector (`iMilitiaTrainingCost` x the rebel-command
modifier x the stock green/regular/veteran multiplier) through the stock
`PayForTrainingInSector`, and only then sets `TRAIN_TOWN`; the paid sector
keeps the stock prompt from opening. A balance below the fee is a native
rejection (`InsufficientFunds`); if the assignment does not take, the fee is
refunded. Before Miguel reads the letter Omerta's loyalty is zero and the stock
gate refuses the order (the assignment probe checks the balance is unchanged).

Leaving Miguel's basement hit the same hazard as entering it: walking toward
the exit makes Miguel fire `NPC_ACTION_LEAVE_HIDEOUT`, which natively moves
every in-sector merc with `SetGroupSectorValue` and loads A10 directly, outside
the co-op return (the server's return checkpoint timed out). In dedicated co-op
the action now only flags a request; the runtime plans a scripted traversal to
the surface with the stock `BASEMENT_EXIT_n` grids for the largest in-sector
group (stock moves everyone; anyone in another group can still take the exit
grid) and leaves through the checkpointed return.

Where militia can train: the installed 1.13 data places the militia-training
facility ("Legacy Militia Training Facility", type 18) only in other towns; the
nearest is Drassen (B13-D13). Omerta (A9/A10) has none, so stock refuses
militia training there whatever its loyalty. The plan's assumption that Miguel's
letter unlocks militia training in Omerta is wrong for this data: the letter
unlocks Omerta's loyalty (the refusal reports loyalty satisfied), but the paid
path can first be exercised in Drassen. `JA2_COOP_INVENTORY_DIAGNOSTIC=1` makes
a refused militia order print each stock condition (volunteers, basic sector
check, loyalty, leadership against the minimum, trainer slots, elite cap).

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`, extended):
after recruiting Ira the merc walks toward the basement exit, Miguel's leave
becomes "leave-hideout traversal accepted to (10,1,0) with 5 mercs", the squad
enters A10 peacefully, the players return to the map, the non-leader orders
A10 -> A9 and the leader runs time; in A9 every merc's `O` militia order is a
stock refusal (no facility; two also lack leadership) and the shared balance is
unchanged. The assignment probe shows the same refusal before the letter
(loyalty zero). The paid path (fee charged, `TRAIN_TOWN` set) is proven in a
seeded Drassen; see "Phase 3.1b/3.2: paid militia training in Drassen" below.

Driver hardening found along the way (test-only): keys are retried when the
driver refuses them because the previous pair is still queued (only against a
view in which the key means the same); conversation answers are retried after a
stale (`NotBaselineReady`) refusal; the driver's per-process input budgets were
raised (campaign 128, inventory 32) and an exhausted budget now says so.

## Phase 3.3/3.4: the day-7 contracts

The starter AIM contracts end about a week in. Stock then runs a map-screen
renewal dialogue (`EVENT_MERC_ABOUT_TO_LEAVE`'s update box and
`EVENT_BEGIN_CONTRACT_RENEWAL_SEQUENCE`) that pause-locks the game until a
player answers in the contract menu. The dedicated server never runs that
screen, so the first expiry would have frozen the campaign clock for good.
Nothing in stock removes an AIM merc whose contract simply lapses.

In dedicated co-op:

- Both stock events are gated: no renewal quotes, no update box, no pause lock.
- An ended contract holds the clock instead. The campaign status carries
  `contractsDue` (byte 125: AIM mercs whose contract end lies at or before
  now), the time policy refuses time requests while it is nonzero, and the
  server stops compression the moment a contract ends. Clients show a banner.
- Two campaign actions decide them, for any ready player, on the map only:
  `ExtendContract` (kind 15; 1 day / 1 week / 2 weeks) runs the stock
  `MercContractHandling` after the stock `WillMercRenew` check and the shared
  balance; `DismissMerc` (kind 16) leaves the merc's whole inventory in its
  current sector (`HandleLeavingOfEquipmentInCurrentSector`, with an exact
  grid so the unloaded-sector drop never picks a random tile from render bounds
  that only a loaded world sets) and then removes it with `StrategicRemoveMerc`.
  A merc who will not renew (stock morale, hated or dismissed teammates, another
  contract) is a native rejection; the players then dismiss it.
- Client: on the strategic map `C` opened contract mode for the selected group;
  Tab picked the merc, Up/Down chose extend 1 day / 1 week / 2 weeks /
  dismiss, Enter extended; a dismissal needed a second Enter. Since S2b
  (below) stock's contract menu from the team list's contract column does
  this instead, and the `C` keys are gone.

Simplifications against stock, documented rather than hidden: life insurance is
not extended on renewal (the stock prompt is a modal box), the stock
reputation penalty for firing a merc within hours of a renewal is not applied,
and the contract menu does not yet tell the players in advance that a merc
will refuse; they learn it from the rejection.

Installed evidence (`full_engine_coop_installed_contracts.py`): after the
seeded A9 victory and the shared return, the time leader runs the clock (60
min/sec) until the server reports four ended contracts; the clock is then held
(world time unchanged on both replicas, run requests refused). Through Screen
`C` one merc is extended by a week (its contract end moves by seven days), one
is dismissed (it leaves both rosters), the other two are extended by a day,
$2,810 leaves the shared balance and the clock runs again. Negative control:
with no ended contract reported, the clock never holds and the probe fails.

## Phase 3.7: handing over the time controls

One player holds the campaign time controls (pause and the compression
rates). The first ready player is elected and an offline leader is kept, never
silently replaced, so until now a leader who stepped away left the other player
unable to run the clock.

`TransferTimeLead` (campaign action 17, no fields) moves the controls:

- The leader may hand them to the other ready player; with nobody else ready
  it is unavailable.
- Anyone else may take them only while the leader is not ready (offline or
  retired); a ready leader cannot be overruled (unauthorized).
- Every move is a new leadership and control revision, so a time request
  queued against the old leader goes stale, and the clock is paused for the
  new leader.
- It is allowed wherever time is (map or a loaded sector). It assigns no
  hiring, spending or tactical-command authority.
- Client: `T` on the strategic map arms the hand-over (or the take-over while
  the leader is offline) and Enter confirms; a second `T` or Esc disarms it.

Installed evidence (`full_engine_coop_installed_time_lead.py`): after the
seeded A9 victory and the shared return, the leader presses `T` then Enter;
both clients agree on the other player as leader (leadership revision 1 → 2)
and the new leader runs the clock (60 min/sec, applied). The take-over while
the leader is offline is covered by the policy unit tests only. Negative
control: with the ledger refusing the transfer, the hand-over is rejected and
the probe fails.

## Phase 3.5a: militia battles autoresolved by the server

When an army group reaches a sector that only militia defend, stock has no
player choice: it goes straight to the autoresolve screen and the player
watches and presses Done. The dedicated server has no such screen. Before this
slice the attack was queued as an ordinary battle decision that could never be
prepared (there is no merc to speak or fight), so the campaign clock stopped
for good the first time the queen attacked a militia-held sector.

In dedicated co-op:

- The arrival hook recognises the autoresolve-only case (an army group, a
  surface sector holding militia, no player group there) as a server-only
  militia battle; it shows no player decision.
- The server resolves it on its next frame with `RunHeadlessMilitiaAutoResolve`
  (`Strategic/Auto Resolve.cpp`): the stock battle code with the stock Finish
  settings (the whole battle in one call, one simulated second per pass,
  independent of real time) and the stock Done path for the results
  (casualties, militia promotions, loyalty, the enemy's strategic losses, the
  battle's game time). Only the window, faces, buttons, regions and sounds are
  skipped. As in stock, enemies in the surrounding sectors join the battle.
- Two headless-only guards: corpses dropped into the unloaded sector start
  their later sweet-spot search from the map centre (stock samples the render
  bounds of a loaded world, which the worldless server does not have, and
  would never return); a battle still running after six simulated hours is a
  named failure instead of the stock infinite loop.
- The result becomes a shared battle notice on the map (kinds 5 MilitiaHeld /
  6 MilitiaDefeated, with militia lost and enemies killed in status bytes 109
  and 110). It holds the clock (time requests refused, map actions wait) until
  either player acknowledges it with C then Enter, as in stock where the game
  waits for Done.

Not covered yet, each an explicit failure rather than a silent skip: creature,
bloodcat, zombie and bandit attacks on towns; and mobile militia groups attacking
enemies. (An attack on a sector whose only mercs are unconscious is covered since
2026-12-16: see "The army came where every merc was unconscious".)

Installed evidence (`full_engine_coop_installed_militia_battle.py`): after the
seeded A9 victory and the shared return, the test host makes B9 a player-held
wilderness sector defended only by militia and sends an army group from C9.
The time leader runs the clock; both clients then show the same notice and the
clock is held until the non-leader acknowledges it, after which it runs again.
`--outcome held` (12 elite militia): 0 of 12 militia lost, 10 of 10 enemies
killed (3 attackers plus 7 from a neighbouring garrison). `--outcome defeated`
(one green militia against 8 elites): 1 of 1 lost, 0 of 15 killed. Negative
control: with the attack classified as an ordinary battle decision again, the
decision stays pending forever and the probe fails.

## Phase 3.6: the militia reinforcement question

With reinforcements on (every real difficulty), a battle next to a sector
holding militia makes stock ask "militia in neighbouring sectors can help:
call them?" before the pre-battle screen; Yes moves them into the battle
sector. The headless preparation refused that context
(`ReinforcementsRequired`), so such a battle could never be prepared and the
campaign stopped there.

In dedicated co-op:

- The arrival shows stage `ReinforcementsRequired` to both clients. Either
  ready player answers: `AcceptReinforcements` (campaign action 18) or
  `DeclineReinforcements` (19), naming only the battle decision.
- The server records the answer on the decision and runs the exact-once native
  preparation with it. Accepting is the stock Yes path
  (`WANT_MILITIA_REINFORCEMENTS` and `DoMilitiaHelpFromAdjacentSectors`, at
  the point where the stock box is answered before the pre-battle screen);
  declining leaves the flag cleared. The battle is then prepared as usual
  (enter, retreat, deployment).
- Client: on the map, Y arms calling the militia in, N arms fighting without
  them, Enter confirms, Esc disarms.

Installed evidence (`full_engine_coop_installed_reinforcements.py`): after the
seeded A9 victory the test host puts six militia in A9 and an army garrison in
B9; the non-leader orders the squad from A9 into B9 and the leader runs the
clock. Both clients show the question; the non-leader answers through Screen
input; the battle is prepared and the squad enters it. `--answer call`: B9
militia 0 -> 6. `--answer decline`: 0 -> 0. Negative control: with the answer
not passed to the native preparation, the question is asked again and the
answer is never applied, so the probe fails.

## Phase 3.5b: battle results and lost sectors on the map

Stock autoresolve applies part of a battle's results while it *draws* the
finished battle, not when Done is pressed: merc morale, global loyalty, the
first-battle facts (which start the queen's first-battle Meanwhile scene), the
battle log, a tripled battle duration, and marking a lost sector for the
enemy, which the map screen then hands over. The first headless version
skipped the drawing and with it these results. They now live in one stock
function, `HandleAutoResolveBattleEnd`, called by the screen and the server
alike; the server then applies the pending change of control itself
(`ApplyHeadlessAutoResolveSectorLoss`, the map screen's follow-up), after
publishing the battle notice.

When the enemy takes a town, mine or SAM site, stock shows a map-screen box
("Enemy forces have just taken over A10: Omerta.") that nobody on a dedicated
server can answer. With no world loaded, every such box in
`NotifyPlayerWhenEnemyTakesControlOfImportantSector` now goes to
`DeferDedicatedCoopWorldlessSectorLoss`:

- a pending militia defeat at that sector absorbs it (`sectorControlLost`,
  under a new notice identity);
- otherwise it becomes a `SectorLost` notice (kind 7), which holds the clock
  until either player acknowledges it, like the stock box.

A wilderness sector raises no box, so its notice shows the defeat only. With a
loaded world the ordinary tactical paths stay in charge (a town lost elsewhere
while players fight is not covered yet).

Installed evidence (`full_engine_coop_installed_militia_battle.py`, four
cases, each run to a skipped first-battle scene and 20 s of further campaign
time): `held` (B9 stays player-held), `defeated` (B9 becomes enemy-held),
`town-defeated` (Omerta: one notice reports the defeat and the lost town,
Omerta becomes enemy-held), `town-taken` (undefended Omerta retaken through the
stock `SetThisSectorAsEnemyControlled` the strategic AI uses: a `SectorLost`
notice). No case opens a native box on the server. Negative control: with the
hook disabled, `town-taken` fails on the server's "Enemy forces have just taken
over A10: Omerta." box.

## Phase 0.4: an offline player cannot stall an interrupt

In turn-based combat one player can end the players' turn alone, but an
interrupt ends only when every eligible player merc has passed, and a merc
whose owner has disconnected cannot be commanded by anyone (its owner keeps
it: a transient disconnect never transfers mercs). One dropped connection at
the moment of an interrupt therefore froze the battle for good.

Now the server watches each live interrupt grant. When eligible, un-passed
mercs belong to offline owners, it waits 30 seconds on that grant
(`CoopOfflineInterruptGuard`; a new grant or the owner's return restarts the
wait), then passes for those mercs itself: the ordinary `PassInterruptCommand`
with source `System`, through the same command queue and journal as a
player's pass. The owner keeps the mercs and commands them again after
reconnecting. Everything else still needs the owner's own vote.

Evidence: unit tests for the guard's timing (grace, no early pass, retry after
a refused pass, restart on a new grant or reconnect), ratchet rules on the
guard, the server step and the System pass. Not yet qualified by an installed
probe: no fixture can force an interrupt on demand yet; the next combat-breadth
slices add one.

## Phase 4.7: locked doors (the stock door menu)

Co-op could only open and close unlocked doors; a locked door blocked the way
for good. Stock offers a menu on a locked door: kick, lockpick, key, crowbar,
explosive, untrap, examine, each enabled by its own rule (a locksmith kit, a
key, a crowbar, a lock bomb, enough points, not an escort).

- One shared function, `DoorMenuActionAvailable` (`Tactical/Interface.cpp`),
  now holds those button rules; the stock menu greys its buttons from it and
  co-op checks the same rules.
- `DoorAction` (tactical intent 18; door grid, structure and the stock
  `HANDLE_DOOR_*` code) becomes `AuthoritativeDoorActionCommand` (journal tag
  42) after the same exact actor, door and adjacency proofs as open/close, on a
  locked closed door with the button available.
- The server starts exactly the stock animated interaction for that button
  (`StartInteractiveObject`, then `BeginDedicatedCoopDoorAction`: the stock
  steps of `InteractWithOpenableStruct` for a locked door, including the trap
  notice that pre-empts the menu, then the button's `InteractWithClosedDoor`).
  The lockpick roll, points, traps, experience and sounds then run at the
  animation keyframe in the stock `HandleOpenableStruct`.
- Client: D enters door selection; on a closed door K kicks, L picks, U uses a
  key, C crowbars, X places a lock bomb, T untraps, E examines.

Installed evidence (`full_engine_coop_installed_door_actions.py`): after the
seeded A9 victory, with A9 loaded for peaceful play, the test host locks the
closed door nearest a player merc (the easiest ordinary lock in the data,
difficulty 30) and gives that merc a locksmith kit and mechanical 100. The owner
walks the merc to the door with an ordinary move and picks the lock through the
controller; the stock roll failed once and opened the lock on the second try.
Negative control: with locked doors refused as for open/close, the lock never
opens and the probe fails. Not yet qualified by a probe: kick, key, crowbar,
explosive, untrap and examine (same command and stock dispatch, different
button).

## Phase 4.1: fire modes (single, burst, auto)

Co-op fired single aimed shots only: there was no way to change a weapon's
fire mode, and every co-op "is this merc idle" check treated a non-zero burst
counter as a burst in progress. In stock the counter is 1 while burst or auto is
merely selected (it only climbs while rounds are fired, and is reset to 1
afterwards), so a merc switched to burst would have been locked out of firing,
reloading, doors and inventory.

- One helper, `FireSequenceIdle`, now decides idleness for every co-op check
  with stock's meaning of the counter.
- `CycleWeaponMode` (tactical intent 19, the mode its owner saw) becomes
  `AuthoritativeWeaponModeCommand` (journal tag 43) and runs the stock
  `ChangeWeaponMode` (single, burst, auto, barrel and attached-launcher modes,
  as the weapon allows) for an idle merc whose hand item and mode are still the
  ones its owner saw.
- The stock fire mode is part of the public actor snapshot (one byte; the
  actor record is now 149 bytes, and the derived wire maxima moved with it).
- The aimed attack goes through the stock fire path in whatever mode is set, so
  a burst or autofire uses the stock rounds, AP and recoil; an auto-only weapon
  may now fire outside single mode.
- Client: V cycles the selected merc's fire mode; the HUD shows it.

Installed evidence (`full_engine_coop_installed_weapon_mode.py`): after the
seeded A9 victory the test host puts a burst-capable gun from the game data in
one merc's hand; each owner cycles its mercs through the controller and both
clients agree on every stock mode: the seeded gun goes single -> burst ->
single, the starter guns (no burst) stay single. Negative control: with the old
single-shot idle rule the merc is stuck in burst and the probe fails. Not yet
qualified by a probe: firing a burst or autofire at an enemy (needs a
deterministic combat fixture).

## Phase 4.3: throwing (grenades and thrown items)

- `ThrowItem` (tactical intent 20: target grid and level) becomes
  `AuthoritativeThrowCommand` (journal tag 44) for an idle merc whose hand
  holds a grenade or thrown item with the toss cursor, the target is not its
  own tile, and the stock `MinAPsToAttack` is affordable. The server then runs
  the stock toss exactly as the toss cursor does: `HandleItem`, `UseThrown`,
  the throw animation and the physics object; the stock scatter, AP (at the
  launch keyframe), landing and explosions apply.
- A merc with a pending throw counts as busy until launch (the stock combat
  action count only covers the object once it flies).
- Stock bug fixed on the way: the pending throw copied the whole hand stack,
  and a throw halted before launch (a merc who spots an enemy while winding
  up) put that whole copy back into an inventory that had already lost the
  thrown item, so a stack of three grenades came back as five. The pending copy
  now holds exactly the thrown item.
- Client: H, then the target grid digits, then Enter.

Installed evidence (`full_engine_coop_installed_throw.py`): after the seeded A9
victory the test host puts a stack of three harmless thrown items from the
game data in a merc's hand and names a target four tiles away; the owner throws
one through the controller; both clients show two left and the item landed
two tiles from the target (stock scatter). Negative control: with thrown items
refused, the throw is rejected and the probe fails. Not yet qualified by a
probe: grenade explosions, throwing knives and launchers (knives go through the
stock gun path and are not admitted by this command yet).

## Phase 6.1: multi-leg travel (taken ahead of the rest of Phase 4)

The remaining Phase 4 items (melee, movement modes, climbing) are combat
conveniences; walking the map one sector per order was a far bigger obstacle to
a whole campaign, so this slice came first.

- A travel order may now name any other surface sector. The server already
  planned the native route (`QueryStrategicPathWithoutUi`, per-leg native
  travel times); the commit now lays out one waypoint per sector after the
  origin and each member's full strategic path, commits the first leg and its
  arrival event, and leaves every later leg to the native arrival processing,
  which walks the group toward its next waypoint with the usual encounter,
  battle and NPC checks at each sector. Routes are capped at 64 sectors.
- Client: on the map the arrow keys move the destination cursor from the last
  one (it never lands on the group's own sector); Enter orders the route.

Installed evidence (`full_engine_coop_installed_multi_leg_travel.py`): after
the seeded A9 victory the test host clears B9 and C9 of enemies; the non-leader
presses South twice and Enter; the leader runs the clock and the squad goes
A9 -> B9 -> C9 on its own. Negative control: with the commit limited to one
adjacent leg again, the order is rejected and the probe fails. Not yet
qualified by a probe: a route interrupted mid-way by a battle or an NPC (the
existing arrival decisions apply), and a route preview on the client.

## Phase 9.3: the campaign can be won

- Deidranna's death runs the stock death handling on the server: the kill
  quotes, `FACT_QUEEN_DEAD`, the strategic AI's queen-dead action. Where stock
  then starts the end cinematic (fades, the move to the victory sector, the
  credits), a dedicated co-op server stops instead and logs the end; the
  cinematic has no screen there.
- Status byte 126 (`campaignComplete`, a strict boolean) reports the stock fact,
  so it survives saves and restarts. Once it is set the campaign clock is held
  (time requests are refused as `NativeBlocked`, and the server keeps the clock
  stopped on the map) and map actions are `Unavailable`. Byte 127 stays
  reserved.
- Both clients show "Deidranna is dead. The campaign is won!" over the map and
  the tactical screen.

Installed evidence (`full_engine_coop_installed_campaign_complete.py`): after
the seeded A9 victory the test host marks Deidranna's profile dead and calls
the stock `BeginHandleDeidrannaDeath` for a merc in A9, exactly as the stock
NPC death handling does. Both clients report the campaign won; after the shared
return to the map the leader's run requests leave the clock stopped. Negative
control: without the clock hold, the leader's run moves the clock and the probe
fails. The finale itself (reaching and killing Deidranna in Meduna) is the
Phase 9.2 playthrough's job; the stock end cinematic and credits are not
played to clients.

## Phase 1.5: stopping the server in a secured sector

Before this slice a stop signal while the players stood in a secured sector
refused the final checkpoint ("tactical world is still active"): the process
exited as failed and everything since the last map checkpoint was lost.

- Now the first SIGTERM/SIGINT in a secured sector makes the server take the
  ordinary shared return to the map itself (as if a player had pressed
  W + Enter), commit the map checkpoint, and only then end the frame loop; the
  final checkpoint follows on the worldless map. The stock sector files keep
  the sector's own changes (items on the ground, opened doors, corpses).
- The same applies when a players' return is already under way. A second
  signal, hostiles coming back (the sector is no longer secured), a runtime
  failure, or 90 seconds without reaching the map stop at once with the last
  checkpoint, as before. The decision is `CoopSecuredSectorStop.h`
  (unit-tested in `coop_secured_sector_stop_tests`).
- After a resume the players are on the map; any player enters the sector
  again from there (E + Enter).

Installed evidence (`full_engine_coop_installed_secured_stop.py`): after the
seeded A9 victory the test host drops a first-aid kit at a merc's feet; the
server is stopped with both players connected, returns to the map, commits a
newer worldless checkpoint and exits 0. A resumed server (test host in
`plain-resume` mode: no seed changes) and both clients come back on the map; a
player enters A9 and the kit is still at its grid. Negative control: without
the deferral the stop refuses the final checkpoint and the probe fails.
Periodic checkpoints while players stay in a secured sector are still skipped
(only the stop and the players' own return save it).

## Phase 7 (first slice): mercs keep their owner

Before this slice the server dealt the mercs of each tactical world
round-robin over whoever was present, and dealt again whenever that set
changed. A merc counts only while it is conscious, in the sector and under
player control (`OK_CONTROLLABLE_MERC`), so one merc going down, getting up,
arriving or leaving re-dealt everyone after it: with A holding mercs 1 and 3
and B holding 2 and 4, merc 2 falling unconscious gave A 1 and 4 and B 3,
mid-battle.

- `CoopActorOwnershipLedger` (in `CoopActorAssignmentPolicy`) records each
  merc's owner the first time it is dealt and keeps it for the server run,
  whether or not the merc is present or its owner connected.
- A merc with no owner yet (a first deal, a newly hired merc) goes to the
  participant with the fewest present mercs (ties: identity order); a first
  deal is therefore exactly the old round-robin.
- A merc whose owner is not part of the current world is lent to one who is,
  for that world only; the owner gets it back in a later world.
- Not yet: ownership is kept for one server run only (a resume deals
  afresh), and there is no hand-over or claim (7.1); both are next.

Installed evidence (`full_engine_coop_installed_stable_ownership.py`): in the
starter battle the four mercs are dealt two each; the test host knocks one
unconscious through the stock damage path (blood loss); that merc leaves its
owner's control and the other three keep their owners on both clients.
Negative control: with the plain round-robin the two mercs after it change
hands and the probe fails. Unit tests cover a merc getting up again, a new
merc, an absent owner's lend, and transactional failure.

## Phase 7.1: handing a merc to a teammate

- Campaign action `HandOverMerc` (kind 20; `decision` packs the merc as for
  assignments) is valid in a loaded sector, in battle or at peace, while no
  surrender or end-of-battle decision is pending.
- The server checks that the requester controls that merc in the current
  world and gives it to the next participant (identity order, wrapping: the
  teammate with two players). An owned merc changes owner for good; a lent
  merc (its owner is away) moves its lend and keeps its owner. The change is
  dealt at the next assignment publish, behind the existing retained-command
  gate. Refusals are `NativeRejected` with detail 1 (no such merc in this
  world), 2 (not controlled by the requester) or 3 (nobody to give it to).
- Client: select one of your mercs, press Alt+J, then Enter (Esc cancels).
  (First shipped as plain J; J went back to its stock meaning, climbing, in
  4.6.)

Installed evidence (`full_engine_coop_installed_hand_over.py`): in the starter
battle a player selects a merc of theirs, presses Alt+J and Enter through the
Screen; both clients then show it under the teammate's control and the other
three where they were. Negative control: with the ledger change skipped the
merc never moves and the probe fails. Not yet: a claim by the receiving side.
Ownership across a resume (7.3) came later; see "Everybody gets their own mercs
back" at the end.

## Phase 4.1 evidence: a burst at a real enemy

Fire modes (4.1) were proven by cycling them, not by firing. Now: in the
untouched starter battle the test host gives every player merc a loaded
burst-capable gun from the game data and switches it to burst through the
stock `ChangeWeaponMode` (which also arms the burst counter; setting the mode
field alone fires a single shot). A merc's owner fires at a native enemy
through the shipping controller, with the same certification as the
single-shot probe. A burst spends a fixed number of rounds whether it hits or
not, so `full_engine_coop_installed_burst_fire.py` requires exactly the gun's
burst size spent on both clients (3 for the first burst-capable gun in the
installed data). Negative control: with the pre-4.1 idle check (any armed
burst counter counts as busy) the burst is refused and the probe fails.

## Phase 4.3 evidence: a grenade at a real enemy

The throw slice (4.3) was proven with a harmless thrown item. Now: in the
untouched starter battle the test host gives every player merc two
fragmentation grenades from the game data; a merc's owner throws one at a
native enemy's tile through the shipping controller (the stock toss), and the
server runs the stock flight and explosion. `full_engine_coop_installed_grenade.py`
requires the Applied receipt, the explosion of that grenade in the world (the
test host watches the stock explosion slots) and one grenade gone from the hand
on both clients. The enemy's health is recorded only: in the qualifying run
the grenade scattered about three tiles short (aimed 6611, exploded 6132) and
did not hurt the enemy, which is stock throwing, not a co-op fault. Negative
control: with the throw resolver accepting only non-explosive thrown items the
throw is refused and the probe fails.

## Phase 4.5 (first slice): running

- The move intent already carried the raw JA2 movement mode, and the server
  already checked it against the live merc (stock `isValidMovementMode`), but
  the client only ever sent walk, swat or crawl from the stance. Now the
  player's run toggle (Z on the Screen; stock uses R, which is reload here)
  makes every later move of a standing merc a `RUNNING` move, through the
  world click and the keyboard destination alike. Crouched and prone moves
  keep their stance's mode. The two client copies of the stance-to-mode rule
  are now one helper (`FullEngineCoopClientMovementMode.h`, unit-tested).
- Not yet: sneaking/stealth (stock Z; needs another key here) and the
  stealth flag itself (`SetStealthModeCommand`).

Installed evidence (`full_engine_coop_installed_running.py`): in the secured
A9 after the seeded victory, a player turns the toggle on and sends a standing
merc about six tiles through the world-click path; both clients show the merc
in the stock `RUNNING` animation (6) and it arrives. Negative control: with the
click path ignoring the toggle the merc walks and the probe fails.

## Phase 5.1 (first slice): campaign loot is ordinary inventory

Every co-op inventory action (swap, transfer, pickup, drop, and their
receipts) checks one whole-object fingerprint, `CaptureOrdinaryInventoryObject`,
and anything it refused was "complex": shown, but not movable. It refused any
object with something attached and every class but guns, ammo, blades,
throwing knives, armour, medical and tool kits, face items and misc. So a gun
with a scope, a dropped grenade, a key or a launcher could not be picked up,
dropped, swapped or passed on.

- Now attachments are fingerprinted recursively (two levels: a launcher with
  its grenade, an under-barrel launcher with its own grenade); each attachment
  must be ordinary itself, so the whole graph is the token.
- Launchers (checked like guns), thrown items, grenades, unarmed explosives,
  appliables and keys are ordinary; a key's ID (the union byte a gun uses for
  its ammo type) is part of its state. Armed bombs and traps stay refused.
  Load-bearing gear and money did too at first; both have their own sections
  below.
- The owner's slot summary accepts exactly the same classes (a class the
  fingerprint admits but the summary did not would fail the capture), and
  attachments are not summarized. First aid stays strict: a kit with anything
  attached is still refused.
- At that time not yet: attaching, detaching, merging, splitting and unloading
  (5.2), and a view of what is attached (5.1, the rest). See "Stacks, piles,
  attachments and the robot" at the end.

Installed evidence (`full_engine_coop_installed_complex_items.py`): after the
seeded A9 victory the test host gives a merc a gun from the game data with an
attachment fitted through the stock `AttachObject`, a key and a grenade, and
drops a second grenade at its feet; the owner's private view lists all three
as ordinary, and the owner picks the grenade up through the shipping
controller into the pocket the stock fit rule accepts. Negative control: with
the old rule the three show as complex and the probe fails. Native fixtures:
the inventory capture, swap, transfer, pickup and drop tests now use an
attachment that is not ordinary itself (a trapped object) as their opaque
object, and cover keys, grenades, a launcher with its grenade and appliables.

## Phase 5.2 (first slice): fitting attachments

- Tactical intent `AttachItem` (kind 21, 12-byte payload: source slot, target
  slot, the owner's displayed inventory revision) fits the ordinary object in
  one slot onto the ordinary object in another, as the stock item
  description box does: stock `ValidAttachment`, `AttachmentAPCost` and
  `EnoughPoints`, then `OBJECTTYPE::AttachObject` (no sound on the server) and
  `DeductPoints` for the AP the item box would charge. The stock skill check
  may fail and damage both objects; that is still the action (Applied). A
  refusal that changed nothing is discarded. Journal tag 45
  (`AuthoritativeAttachItem`) records both slots, both object fingerprints and
  the AP. Merges (stock `EvaluateValidMerge`) are not admitted yet.
- Client: in the open inventory, select an item and press A to fit it onto the
  item in hand (native `HANDPOS`, slot 5; slot 0 is the helmet).
- At that time not yet: detaching, merging, splitting, unloading, and a view of
  what is attached. See "Stacks, piles, attachments and the robot" at the end.

Installed evidence (`full_engine_coop_installed_attach.py`): after the seeded
A9 victory the test host puts a gun from the game data in a merc's hand and an
attachment it accepts in a pocket; the owner fits it through the shipping
controller; the receipt is Applied, the server's gun carries the attachment,
and the owner's private view shows the pocket empty. Negative control: with
the executor never calling the stock attach, the command is discarded and the
probe fails.

## Phase 4.5 (second slice): stealth

- The stock stealth (sneaking) flag is public actor state now. It rides in the
  top bit of the actor's existing fire-mode byte (`UnpackTacticalActorModeByte`:
  fire mode 0-9 in the low bits), so no wire size changed; an unknown fire
  mode is still rejected with or without the bit.
- Tactical intent `ToggleStealth` (kind 22, one byte: the flag the owner saw)
  and journal tag 46 (`AuthoritativeStealth`). The server checks the merc is
  the requester's, controllable and not a vehicle, and that its flag is still
  the one the owner saw, then sets what the stock `ToggleStealthMode` sets in
  the game (`movement().setStealth`); the stock function itself reads
  interface-panel state the server does not have, and its panel redraw and
  screen message are interface work.
- Client: Alt+Z toggles the selected merc's stealth (stock Z; plain Z is the
  run toggle here, stock R being reload). The HUD shows "sneaking".

Installed evidence (`full_engine_coop_installed_stealth.py`): in the secured
A9 after the seeded victory a player turns stealth on and then off for one of
their mercs through the shipping controller; both clients show each state.
Negative control: with the executor writing back the flag the owner saw, the
clients never show stealth and the probe fails. The codec carries the bit
(snapshot and delta), with round-trip and rejection tests.

## Phase 8.2: a live battle survives a native save and load (diagnostic)

Phase 8.1 (the client never loading a native world from a checkpoint) was
already in place: `FullEngineCoopClientCampaignScratch` prepares checkpoints
through `PreparePassiveDedicatedCampaignCheckpoint`. This slice is the
diagnostic the design asks for before any support claim: does the native saver
and loader keep a live battle intact?

`full_engine_coop_installed_battle_save_diagnostic.py` (test host,
`JA2_COOP_ENTRY_BATTLE_SAVE_DIAGNOSTIC=1`): at the first ordinary player turn
of the untouched starter battle (turn-based combat, no pending combat action,
no interrupt), the test host digests the native battle, saves it through
`SaveDedicatedCampaignGame`, loads it back through `LoadDedicatedCampaignGame`
and compares. The digest covers every in-sector actor (slot, profile, team,
grid, level, life, breath, AP, animation, direction), every carried object
(item, count, status, rounds), every ground item, the turn and combat state,
the campaign clock, and the campaign RNG state and draw count.

What it found, and fixed:

- A save of a loaded sector was refused (`SimulationRandomChanged`): the
  reachability marking it runs (`GlobalItemsReachableTest`, through
  `SaveCurrentSectorsInformationToTempItemFile`) drew 14279 values from the
  campaign stream, all for the pathfinder's skip-list levels. Those levels
  shape the open list, never which tiles are reached, so the marking now draws
  from a private stream, as the move-admission probe already did.
- The load was then refused (`RandomConsumed`): rebuilding the world (merc
  placement and roof reachability pathfinding, building generation, palettes,
  the load-screen hint) drew about 3700 campaign values before the restore.
  A dedicated campaign load now rebuilds on a private fixed stream
  (`ScopedReconstructionRandom`: only `Random()` is redirected, the canonical
  campaign source is untouched) between the runtime preflight and the runtime
  restore, which then restores the campaign stream from the save. Ordinary
  single-player loads are unchanged.

With both, the battle saves and loads with no differing digest line.
Not covered by the digest: doors, NPC schedules, interrupt records,
reinforcement state and AI state. Battle saves remain refused in production;
the eligibility class, the controlled tactical stop and the restored-battle
runtime phase (8.3-8.6) come next.

## Phase 8.3: when a battle may be checkpointed

- `EvaluateJa2TacticalBattleCheckpoint` (`Ja2/TacticalBattleCheckpointPolicy.h`)
  is the first decision over the existing native readiness evidence
  (`CaptureJa2TacticalCheckpointReadiness`). A battle checkpoint is supported
  only at an ordinary player turn of turn-based combat with nothing in
  flight: no pending combat action, tactical event or interrupt; every actor
  settled; no bullet, physics object, explosion, timed bomb, smoke or light
  effect or transient tile; no dialogue, timer, decision, traversal or other
  interface transition; no pending sight work. Each failure names one reason.
  Restrictions are observed, never produced by cancelling gameplay. The
  runtime's own drains (frame, commands, receipts, packages, transport) stay
  the stop path's job (8.5).
- The actor classifier's AI rule was too broad: on every real player turn
  every actor carried AI planning, so no moment ever qualified. Measured with
  the 8.2 digest, AI planning (action, next action, action in progress)
  survives the native save and load exactly, and the AI plan object is a
  stateless wrapper (`LegacyAIPlan`) the AI rebuilds on demand. Now an AI
  action in progress on the acting team, or on a player merc, is still work
  (`AiContinuation`); planning on an actor that is not executing is
  evidence-only (`DormantAiState`, not busy); the plan object is not state.
- The 8.2 diagnostic now waits for this policy. In the qualifying run it was
  met within the first player turns (an enemy briefly in a non-steady
  animation blocked a few frames), and the battle saved and loaded at that
  moment with no differing digest line (the digest now also covers each
  actor's AI planning).

Still refused in production: nothing calls the policy outside the diagnostic
until the controlled tactical stop (8.5).

## Phase 8.5/8.6: stopping and resuming a battle

- Stop (8.5): a stop signal during a turn-based battle no longer refuses the
  final checkpoint. The server keeps the battle running until the checkpoint's
  whole preflight passes at a quiet player turn (the 8.3 native policy plus
  the strategic hazards that still apply: commands, packages, dialogue, frame
  boundary, Lua randomness...), then ends the battle's replication to the
  already disconnected peers (never the native battle), and saves the loaded
  battle as the campaign checkpoint. Within the battle class the world, its
  items and combat are the state being saved, and the reinforcement counters
  and temporary schedules are saved exactly by the RINF and SCHD sections. A
  second signal, a failure or 120 seconds without a quiet player turn stops
  with the last checkpoint, as before.
- Resume (8.6): a loaded checkpoint holding a world is a battle. It must pass
  the same native policy right after the load (the load's own stock reset of
  the interface to idle, `I_CHANGE_TO_IDLE`, is not work), and is adopted as
  is: `GAME_SCREEN`, no sector entry, arrival or turn start, no strategic
  roster checkpoint; the host skips its own passive preflight (which rightly
  refuses a host with a world loaded) because the view, marked as a battle
  (world kind Tactical), is validated by every client. Once a peer is
  campaign-ready, the restored battle waits for its controllable actors and is
  playable.
- The save keeps recording the strategic resume screen: whether the world is
  restored depends on the save's world flag, and the stock `GAME_SCREEN` load
  path only initializes the interface panel and the selected merc.

Installed evidence (`full_engine_coop_installed_battle_resume.py`): two clients
join the untouched starter battle; once both show the player's turn of
turn-based combat, the server is stopped; it reaches a quiet player turn,
saves the battle (a newer checkpoint with the world loaded) and exits 0. A
resumed server and both clients (same identities) come back in the battle;
every actor is where it was, with the same life, on both clients, and a
player's move is applied. Negative controls: without the battle deferral the
stop refuses the checkpoint and exits 2; without the adoption the resumed
server never adopts the battle. Not yet qualified: battles saved after a
different number of turns, damage, ammunition use and doors (the 8.2 digest
covers the state classes), killed processes and interrupted publication
(8.7), and a real two-player GUI run.

## Phase 8.7: recovery from a killed server in a battle

A battle checkpoint is the durable fallback for a server that dies without a
clean stop. Nothing persists between checkpoints: the periodic checkpoint is
skipped while peers are connected and never runs with a world loaded, so a
killed session loses exactly what happened after the last save, and nothing
from it can leak into the store.

Installed evidence (`full_engine_coop_installed_battle_kill.py`): a battle is
saved by a clean stop and resumed, a player's move is applied, and both clients
show that merc off its saved tile. The server is then killed (SIGKILL). The
checkpoint generation is unchanged by the kill, and a second resumed server
brings back the saved battle exactly on both clients (the killed session's
move is gone); play continues and a move is applied again. Negative control:
with a clean stop in place of the kill, the stop saves the moved battle and
the probe fails.

A merc halted mid-stride is a quiet state. Stock halts a moving merc when it
sights an enemy or is interrupted (the no-AP-to-finish flag): it stays frozen on
one walking frame, often already at the centre of its destination, until its
next order clears the flag. The 8.3 policy counted that walking frame as an
animation in progress, so after any such halt a battle stop never reached a
quiet turn (found by this probe's negative control: a clean stop after a move
fell back to the old checkpoint). One shared predicate,
`TacticalActorRouteExecution::haltedMidStride` (moving animation, halt flag, no
route left), now makes it idle for the policy, and the load restores it exactly
through the saved-presentation path idle poses already use: rebuilding it as an
animation transition executed its next instruction and moved it one frame on
(the 8.2 digest, extended with each actor's frame, script cursor, world
position, halt flag and route, showed it). The diagnostic's `--after-halt` mode
saves and loads only once a player merc is halted: 0 differences.

Not covered by an installed run: a kill in the middle of writing a checkpoint.
That case rests on the campaign store's own tests: a checkpoint is written
only to the inactive slot, synced and probed before the manifest is published
last, and a failure at any of those stages leaves the active checkpoint
unchanged; the store lock is released by the operating system when a writer
crashes.

## Playtest fix: a player who joins a running battle gets mercs

The first two-player playtest (2026-11-28) found that the second player had
no mercs. The starter battle begins once the first player is ready (after a
10-second gather grace), so a second player who starts a minute later joined
a world whose four mercs were all dealt to the first; stable ownership never
re-deals, so the second player could only watch until the first handed mercs
over with J. A resumed battle has the same shape: it is adopted as soon as
one player is back.

- The ownership ledger now seats a player at their first deal with mercs
  present. A player seated in that deal who holds the fewest takes a fair
  share: the last mercs, in actor order, of whoever holds the most, until no
  one holds more than one merc above them. With four mercs the newcomer takes
  two; with one merc nothing moves (the next hire goes to them). An owned merc
  changes owner for good; a lent one (its owner away) moves its lend.
- A seated player is never re-dealt: a player who hands every merc away keeps
  none. A first deal is unchanged (it is already that balanced).
- New participants still enter only at a drained fresh-baseline boundary and
  the assignment publish still waits behind retained commands, so the share
  never lands under a command in flight. The server prints
  `[dedicated] a joining player took over N merc(s)`.

Installed evidence (`full_engine_coop_installed_late_join.py`): client A joins
alone and is dealt all four; client B then joins the running battle and both
clients show B with the last two mercs and A with the first two. Negative
control: with the share step skipped B owns nothing, the server never reports
a share and the probe fails; the unit tests (newcomer share, no re-deal after a
full hand-over, a lone merc, an empty world, a lend, two joiners at once) fail
the same way.

## Phase 4.6 (first slice): climbing and jumping (J, Shift+J)

- One stock choice, `TacticalActorTraversal::choosePlayerTraversal`, now
  serves the stock J / Shift+J keys and co-op. It lists what the merc can do
  where it stands, in the key's order (climb down, climb up, jump a fence,
  climb a wall; Shift+J: jump through a window), each behind the key's own
  checks (not a robot, able to crouch, no backpack, enough points). The stock
  key dispatches the options in order until one starts, as before; its
  messages (collapsed, backpack) are unchanged. The only difference: after a
  backpack refusal the key handler now finishes the frame's input instead of
  returning early.
- Tactical intent `Traverse` (kind 23, one byte: 0 = J, 1 = Shift+J) and
  journal tag 47 (`AuthoritativeTraverse`). The server prepares the command
  from the merc's tile, level and facing now; at execution the merc must be
  the requester's, controllable, not a vehicle, still on that tile, level and
  facing, settled (the inventory-swap pose gate) and, in turn-based combat,
  in the player team's turn with no combat action pending. It then runs the
  stock choice again and starts the first option that begins, through the
  same native begin functions the stock key reaches. Nothing to climb, too
  few points, a backpack or a busy merc is refused before the command enters
  the inbox.
- Client: J climbs a roof up or down, jumps a fence or climbs a wall (the
  server finds the obstacle; face it first with Q / E for fences, walls and
  windows); Shift+J jumps through a window. The hand-over (7.1) moves to
  Alt+J. Driver verb `TRAVERSE slot inc 0|1`.

Installed evidence (`full_engine_coop_installed_climb.py`): after the seeded
A9 victory the test host moves one of a player's mercs to the nearest tile
below a climbable roof (a seeded placement; the climb is the player's). J
through the shipping controller: both clients show the merc on the roof (one
tile over, level 1); J again: both show it back on the ground. Seven runs
passed, for both merc 0:1 and 1:2. Negative control: with the executor never
starting a traversal the server discards every J and the probe fails. The
first run also found that the test host's trigger fixtures treated merc slot 0
as "no merc" (knock-out and climb); fixed. Codec, journal, host and intent
goldens cover the new command and intent. Not yet: fences, walls and windows
are reached by the same command but have no installed run of their own.

## Phase 4.4 (first slice): knife and punch at an adjacent enemy

- Tactical intent `MeleeAttack` (kind 24, six bytes: the target) and journal
  tag 48 (`AuthoritativeMeleeAttack`). The hand item decides the attack as in
  stock: a blade stabs, a punching item or an empty hand punches (item 0,
  "nothing", is of the punch class).
- The server checks, when preparing and again at execution: the merc is the
  requester's, controllable, in the player turn and interrupt-eligible, fire
  sequence idle, holding that same hand item; the target is a hostile on the
  same level, on the tile the owner saw, and seen; the stock action-grid
  search (`FindAdjacentGridEx`) puts the attacker exactly where it already
  stands (no walk-up yet); the stock attack AP (`CalcTotalAPsToAttack`) is
  affordable. It then runs the stock `HandleItem`, which starts the stock
  stab or punch.
- The attack tracker (which holds the command's receipt until the native
  attack finishes) now accepts melee hands. A gun's attack counts as committed
  when a round is fired; a melee attack when the native dispatch resolves the
  strike (`FireWeapon` reports it before `UseBlade` / `UseHandToHand`). A hit
  stays a stock dice roll.
- Client: F with a knife, punching item or empty hand starts melee targeting:
  only hostiles on the eight neighbouring tiles of the merc's level are
  offered, there is no aim, and Enter strikes ("Melee target ..." on the HUD).
  The Screen decides melee from the static item table; the controller stays
  data-free. Driver verb `MELEE slot inc target-slot target-inc`.

Installed evidence (`full_engine_coop_installed_melee.py --mode fist|knife`):
in the untouched starter battle at the player's turn the test host empties a
merc's hand (or gives it a knife from the game data), puts it on a free tile
next to the nearest enemy, facing it, and lets it look (a seeded placement).
F + Enter through the shipping controller: the receipt is Applied and both
clients show the stock attack AP spent (punch 100 -> 83; knife 96 -> 72 or
100 -> 73). Outcomes seen: enemy life 50 -> 44 (punch), 50 -> 29/21/19 and a
miss 50 -> 50 (knife). Negative control: with the executor discarding, every
strike is refused and the probe fails. Codec, journal, host, intent and
controller tests cover the new command, intent and targeting. Not yet: walking
up to a distant target before striking (stock does it with a pending action;
done in Phase 4.4b below), stealing, and throwing knives (the throw slice
covers thrown items generally).

## Phase 5.5 (first slice): a merc bandages itself; halted mercs can act

- Self-aid: first aid's medic may be its own patient, as in stock (the kit
  used on the merc's own tile; the stock action-grid search returns that tile
  and the current facing, and the native `beginFirstAid` already handles a
  self patient). The command shape now allows medic == patient exactly when
  the two tiles are the same; prepare and execution accept it; the client
  offers the merc itself as a patient (on B, after every adjacent teammate, so
  B still starts on a teammate; a click on the merc's own tile with a kit
  treats it). Driver verb `AID slot inc slot inc` may name the same merc.
- Halted mercs: stock halts a merc with "no AP to finish the move" after a
  sighting or an interrupt and keeps that flag on it while it stands, clearing
  it when the next animation starts. The co-op settled-pose gates (first aid,
  and the inventory-swap gate that attach and climbing reuse) refused any merc
  with the flag, so a merc stopped by an interrupt could not bandage, swap,
  attach or climb until it moved again. Both gates now accept the flag on a
  settled merc; the settled-pose and empty-route checks still refuse a merc
  halted mid-stride (8.7).
- Treatment progress follows stock: in turn-based combat first aid applies its
  points at the end of the round (EndTurnEvents -> HandleTeamServices); in
  real time on the game clock, which since 2026-11-28 also runs in a won
  sector.

Installed evidence (`full_engine_coop_installed_self_aid.py`): in the starter
battle at the player's turn the test host wounds a merc through the stock
damage path (gunfire, bleeding 15) and hands it a game-data first-aid kit
(seeded). The owner uses the kit on the merc itself through the shipping
controller; both clients show it treating itself. The owner ends the turn
(the probe passes any player interrupt in the enemy turn); at the next round
both clients show the bleeding reduced: 15 -> 0 (kit 100 -> 85) and 15 -> 4
(kit 100 -> 89). The merc carried the stock halted flag in one run, which the
old gate refused. Negative control: with the old "medic is not the patient"
refusal the self-aid is refused and the probe fails. Climb and attach probes
still pass with the relaxed gate.

## Phase 4.2 (first slice): grenade launchers and mortars at a tile

- The throw command (intent `ThrowItem`, kind 20; journal tag 44) now also
  fires a trajectory launcher (stock `TRAJECTORYCURS`: grenade launcher,
  mortar) held with a launchable loaded (stock `EnoughAmmo`). Stock
  `HandleItem` has one branch for grenades, launchers and thrown items at a
  tile: the launcher goes through the stock raise-and-fire sequence (with its
  stock turning and raise costs) and `FireWeapon` launches the grenade; a
  mortar keeps its stock room check (`ITEM_HANDLE_NOROOM` discards). No wire
  change: the client's H already submits the hand item at a tile.
- Rocket launchers are aimed like a gun, at a target or a tile (see "Rocket
  launchers and throwing knives").

Installed evidence (`full_engine_coop_installed_grenade.py --launcher`): in the
untouched starter battle the test host loads a game-data grenade launcher with
a launchable fragmentation grenade (stock `AttachObject`) in each player
merc's hand. The owner fires at the nearest enemy's tile through the shipping
controller: Applied, and that grenade exploded at 7087 and 6292 (aimed 6611;
launched grenades scatter), the launcher still in hand on both clients; enemy
life 50 -> 44 in one run. Negative control: with the resolver refusing
launchers no shot is applied in 24 attempts. The plain grenade probe still
passes.

## Phase 5.5 (second slice): using an item on yourself (U)

- Tactical intent `UseItem` (kind 25, ten bytes: the inventory slot and the
  owner's displayed private inventory revision) and journal tag 49
  (`AuthoritativeUseItem`, with the object's state fingerprint). It is the
  stock use of a consumable on the merc itself, what dropping the object on
  the merc's own portrait does: `ApplyConsumable(merc, object, FALSE, TRUE)`
  drinks a canteen, applies camouflage, takes a drug or eats, with its stock
  AP cost and stock refusals (a merc who will not eat it, a non-smoker).
- The server admits it only at the owner's current private inventory
  revision, and checks the merc is the requester's, conscious, settled, in the
  player turn, and that the slot holds that exact object of a consumable kind.
  "Not enough points" changes nothing and discards; a stock refusal is the
  action's stock outcome.
- Client: open the inventory, select the item, press U. Driver verb
  `USE slot inc inventory-slot`.

Installed evidence (`full_engine_coop_installed_use_item.py`): after the
seeded A9 victory the test host tires a merc through the stock breath cost and
gives it a full game-data canteen (seeded). The owner uses it through the
shipping controller: Applied, and both clients show the breath restored (60
-> 80, 67 -> 87; four runs, both mercs). A merc still settling can be refused
before anything changes; the probe presses U again then, as a player would.
Negative control: with the executor never applying the item the use is
discarded and the probe fails.

## Phase 7.2: a dropped player's mercs are lent to the one who is here

Before this slice a player whose client crashed or lost the connection kept
their mercs for the whole world: nobody could move them mid-battle (0.4 only
passes their interrupts). Now:

- `CoopOfflineParticipantFilter` (in `CoopActorAssignmentPolicy`) leaves a
  world participant out of the deal once it has been offline for 45 seconds
  (`OfflineLendGrace`; a client relaunch or a short drop stays within it).
  The ownership ledger then lends that player's mercs to the players who are
  here, for the world; ownership is unchanged. When the player is online again
  it is dealt again, and owners come before lends, so exactly their own mercs
  return. With nobody online everybody stays dealt (nothing moves).
- The server prints `an offline player's mercs are lent to the players here`
  and `a returning player takes back their mercs`. The assignment publish
  still waits behind retained commands, so a lend never lands under a command
  in flight.

Installed evidence (`full_engine_coop_installed_offline_lend.py`): in the
starter battle the four mercs are dealt two each; client B's process is
killed; 45.1 s later the server lends B's two mercs and client A controls all
four. Client B is relaunched with its own state folder (its reconnect
credential: the same player) and both clients show exactly the original split
again. Negative control: with the deal ignoring the filter, A never gets B's
mercs and the probe fails. Unit tests cover the grace, a return, a new drop,
nobody online, and the lend and return through the ledger. The late-join,
hand-over and stable-ownership probes still pass.

## Phase 4.2 (second slice): firing a gun at a tile

- Tactical intent `FireAtTile` (kind 26, six bytes: tile, level, aim) and
  journal tag 50 (`AuthoritativeFireAtTile`). The server checks what it checks
  for an aimed shot, without a target actor: the merc's own gun in hand, fire
  sequence idle, the stock semi-auto, working-weapon and ammunition gates, the
  aim within the stock allowed levels for that tile, and the stock attack AP.
  Stock `HandleItem` then fires at the location (the shot hits whatever it
  meets); the attack tracker holds the receipt until the round is fired.
- Client: F starts fire targeting even when no enemy is in sight; clicking an
  empty tile aims at it ("Fire at tile ..." on the HUD), +/- sets the aim and
  Enter fires. A tile someone stands on is never a tile target, and clicking
  an enemy targets it again. Driver verb `FIRE_TILE slot inc tile aim`.

Installed evidence (`full_engine_coop_installed_fire_tile.py`): in the starter
battle at the player's turn a merc's owner fires the merc's own gun at an
empty tile beside the nearest enemy through the shipping controller: Applied,
and both clients show the round spent (6 -> 5). Negative control: with the
executor discarding the shot is refused and the probe fails. Codec, journal,
host, intent and click-dispatch tests.

## The clock runs in a won sector, as in single player (2026-11-28)

The first playtest asked for it: in a won sector the server used to pause the
campaign clock every frame (1.1), so wounds never bled, bandages never took,
breath never returned and NPC schedules never moved there. Now:

- In `PeacefulTactical` the clock runs at the stock tactical rate (on the game
  screen stock forces compression to 1x; `RunDedicatedCoopTacticalClock`
  unpauses it and never overrides a native pause lock).
- It holds for any pending campaign decision or notice (arrival, surrender,
  battle notice, Meanwhile), an ended contract, the end of the campaign, and
  while an accepted return to the map waits for quiet.
- A decision only the map can make (an arrival or an attack elsewhere, an
  ended contract: contract, assignment and autoresolve actions require a
  worldless map) can now come due while a sector is loaded. It holds the clock
  and starts the shared return to the map by itself ("a campaign decision needs
  the map; returning to the strategic map"); the frame loop lets that return
  proceed past the pending-decision hold, and the existing map flow decides.
  A Meanwhile is skipped in place (its notice records the loaded world).

Installed evidence (`full_engine_coop_installed_peaceful_clock.py`): after the
seeded A9 victory both clients' clocks advance 111610 -> 111620 in ten real
seconds; a merc wounded through the stock damage path treats itself and its
bleeding falls 15 -> 9 with no turn; a second AIM merc's contract end is moved
one game minute ahead (seeded) and, when it ends, the server takes both
clients back to the map, commits the strategic checkpoint and holds the clock
with the ended contract reported. Negative controls: with the old pause the
clock never moves; without the automatic return the players stay in the sector
with the decision unreachable. The peaceful-sector, exit-grid, NPC dialogue
(the whole Omerta chain), contracts, secured-stop, assignments, climbing and
item-use probes all pass with the clock running.

## Phase 5.2 (second slice): unloading a gun (E)

- Tactical intent `UnloadGun` (kind 27, ten bytes: the slot and the owner's
  displayed private inventory revision) and journal tag 51
  (`AuthoritativeUnloadGun`, with the gun's state fingerprint): the stock
  item box's ammo button. The server admits it only at the owner's current
  inventory revision and checks the merc is the requester's, settled, not
  reloading, in the player turn, that the slot holds that exact single loaded
  gun, and the box's reload-AP check (which stock does not deduct). Stock
  `EmptyWeaponMagazine` empties it; with no cursor on the server the magazine
  takes the box's busy-cursor placement: stock `AutoPlaceObject` into the
  merc's inventory (stacking onto a matching magazine), else at its feet.
- Client: open the inventory, select the gun, press E. Driver verb
  `UNLOAD slot inc inventory-slot`.

Installed evidence (`full_engine_coop_installed_unload.py`): after the seeded A9
victory a merc's owner unloads the merc's hand gun through the shipping
controller: Applied, 6 rounds -> 0 on both clients, and the owner's view shows
pocket 25 grow from two magazines of that ammo to three. Negative control:
with the executor discarding, the unload is refused and the probe fails.

## Phase 3.1b/3.2: paid militia training in Drassen

- The paid militia order runs end to end on the stock rules: the fee leaves the
  shared balance, the merc goes on `TRAIN_TOWN`, the clock runs and the stock
  hourly training (`TownMilitiaTrainingCompleted`) puts militia in the town.
- A finished session no longer stops the campaign. In single player the stock
  `HandleContinueOfTownTraining` queues a "continue training?" event that opens
  a map-screen YES/NO box with the next price. The server never draws or
  answers that box, and the queued dialogue event kept the dialogue queue from
  draining, so every later checkpoint (periodic and on stop) failed with
  "dialogue queue not drained". In dedicated co-op a finished session now
  takes the stock "no" answer: the sector's trainers stand down
  (`ResetAssignmentOfMercsThatWereTrainingMilitiaInThisSector`, what
  `MilitiaTrainingRejected` does for a continuation) and the list is cleared.
  The players' order is the confirmation and payment for one session; ordering
  training again pays for the next. The server logs
  "militia training session finished in (x,y); its trainers stand down".
  Single player is unchanged.

Installed evidence (`full_engine_coop_installed_drassen_militia.py`, seeded):
after the A9 victory and the return to the map, the test host makes Drassen
player-held (stock liberation), with full loyalty and volunteers, moves the
squad to D13, gives its first merc enough leadership and seeds the session at
95% so that the first training hour finishes it (a full session leaves time
for patrols to retake Omerta, which the probe would have to fight). A player
orders the militia with Screen `O`: Applied, $750 leaves the shared balance
(19140 -> 18390) and both clients show `TRAIN_TOWN`. The time leader runs the
clock; within two game hours D13 holds 10 militia, both clients show the trainer back
on squad duty, and the server stops with a clean checkpoint. Negative control:
with the co-op branch disabled the stock continue prompt is queued, the
trainer stays on `TRAIN_TOWN` and the stop checkpoint fails ("dialogue queue
not drained"). Not proven: a full-length session from 0% (only the completion
step is), and promotion of existing militia (the first session only recruits).

## Stuck native dialogue is named (risk mitigation: native popups)

- A stock prompt that the server never answers can leave an item in the native
  dialogue queue with nobody talking. Time may still run, but every later
  checkpoint is refused ("dialogue queue not drained"), so the campaign is
  silently no longer saved. The Drassen militia prompt was such a case.
- The dedicated server now watches for it. When the queue holds an item and
  nobody is talking for 60 s, it logs once per stall:
  "[dedicated] native dialogue queued with nobody talking for 60 s (blocks
  checkpoints): items=…; front special=0x…; character=…; quote=…; ui=…;
  queue-paused=…; game-paused=…". The special-event flags name the stock
  event (`DIALOGUE_SPECIAL_EVENT_*` in `Tactical/Dialogue Control.h`), which is
  where a co-op answer belongs. The watch (`Multiplayer/CoopStallWatch.h`)
  re-arms only after the queue drains; `coop_stall_watch_tests` covers it.
- This is a diagnostic, not a fix: the run keeps going.

Installed evidence: with the Drassen session end disabled (the stock continue
prompt), the server logs "items=1; front special=0x00002000 data=239;
character=0; quote=0; ui=0; queue-paused=1; game-paused=1", i.e. the
continue-militia-training event for the trainer's profile, with the dialogue
queue paused. With the fix, the Drassen probe and the whole Omerta NPC dialogue
chain (`full_engine_coop_installed_npc_dialogue.py`) pass with no such line.

## Phase 10.1: a finished assignment no longer freezes the campaign

- The wall: when a doctor, patient, repair or militia-training assignment
  finishes, stock raises the "assignment finished" update box on the map
  (`AssignmentDone` → `AddDisplayBoxToWaitingQueue` → `ShowUpdateBox`). Drawing
  it pause-locks the game (`LockPauseState` 5 and 4) until a click. The
  dedicated server never clicks, so the clock stopped for good and every time
  request was refused (outcome 5). The Drassen militia probe's earlier pass had
  stopped the server before trying to run time again.
- In dedicated co-op `ShowUpdateBox` and `SetUpdateBoxFlag(TRUE)` no longer
  raise the box. The server logs "[dedicated] assignment update (reason R):
  names; time compression stopped, no pause lock", clears the box's list and
  keeps stock's interruption: time compression stops, and the time leader runs
  time again. The merc's quote and the done and nothing-to-do flags are set
  before this point and stay stock. `CreateDestroyTheUpdateBox` takes its
  empty-list exit as a backstop. Single player is unchanged.
- Checkpoints are refused while a native modal is open: any pause lock, an
  open message box, or the update-box flag. This is a new eligibility reason,
  "native modal open", in `DedicatedCheckpointEligibility`. Saving a lock
  without the panel that owns it would resume a campaign that can never run
  time again.
- A second stall watch logs once, after 60 s, "[dedicated] native pause lock
  held for 60 s (blocks time and checkpoints): reason=…; update-box=…;
  message-box=…; screen=…".
- The new refusal found a lock in the Omerta chain. The stock basement action
  ("We will go down") keeps its conversation engaged across the fade into
  Carlos's welcome. Co-op replaces that fade with a checkpointed traversal
  through the map, and its enter-hideout branch, unlike the leave-hideout
  branch, left the conversation engaged. Stock's dialogue code then re-took
  the UI lock (reason 16) every frame, on the map too. The traversal's
  required save had been saving that lock; a server restarted from that save
  would have been pause-locked. The enter-hideout branch now ends the
  conversation as the leave branch does (`ENGAGED_IN_CONV` cleared, NPC
  reference count reset). Stock's "conversation left" path releases the locks,
  and the runtime starts the welcome afresh in the basement.
- The required return-to-map save also waits on "native modal open", as it
  already waits on dialogue (`DedicatedCoopPostCombatCheckpointPolicy.h`): a
  conversation's lock may still be unwinding for a frame or two. A lock nobody
  releases still ends in the existing deadline failure; for the hideout before
  the fix, the stall watch named it ("reason=16").

Installed evidence:
- `full_engine_coop_installed_assignment_done.py` (new, seeded). The test
  host gives an A9 merc a toolkit, mechanical skill and a worn gun (85%). Its
  owner orders Repair with Screen `O`: Applied, both clients show REPAIR. The
  leader runs time until the server reports "assignment update (reason 2):
  Kaboom". Both clients then show no pause lock, time runs again (151211 →
  158531), the leader pauses, and the server stops with a clean checkpoint.
- `full_engine_coop_installed_drassen_militia.py` now also runs time after the
  session ends (118810 → 126130), then pauses before the stop. Without the
  pause, an enemy group reached Drassen, and its arrival decision rightly held
  the stop checkpoint.
- Negative control: with the gate off, both probes fail. Every time request
  is refused, the stall watch logs "reason=4; update-box=1", and the stop
  checkpoint refuses with "native modal open" instead of saving the lock.
- A short lock while a merc's stock quote plays (it pauses time while it
  talks) is normal. The first time request after the militia session was
  refused, and the next was applied.

## Phase 10.2: native message boxes on the server get an answer or a name

- Every stock modal box goes through `DoMessageBox`. On the dedicated server
  nobody can click it, and a box left open stopped the campaign: the clock
  only runs on the game and map screens. Until now the server only logged
  "native dialog requires handling" and waited forever.
- `Ja2/DedicatedCoopNativePrompt.cpp` holds an explicit table of stock
  callbacks. At the end of `DoMessageBox` the server sets the box's handled
  value to the table's answer, exactly as the stock buttons do. The next frame
  closes the box through `ExitMsgBox`, which runs the callback and restores
  the screen; the callback is never called directly. Answers:
  - OK for informational boxes (no callback; e.g. SAM landing zone moved, POW
    notice, sector lost while a world is loaded) and for
    `MapScreenDefaultOkBoxCallback` (e.g. "militia promoted", whose callback
    only redraws);
  - YES for "place a blue flag?" when a move spots a mine (what the stock
    automatic-flag option does);
  - NO for NPC requestors a player can bring up again by talking once more:
    the hospital, RPC salary, escort, Angel's vest, Dave's vehicle, Waldo,
    boxing. This is a stopgap until the conversation carries yes/no answers
    (10.9). Until then the hospital cannot be used in co-op, but it no longer
    stalls the campaign.
- Since 2026-12-25 no box stops the server any more. One that is not in the
  table (and the queen's "yes, no or lie") gets the answer that agrees to
  nothing: NO, stock's Escape for a menu of buttons, OK for a notice. Both
  players read its words with "Not possible in co-op yet", and the log says
  "native dialog requires handling: no co-op answer of its own; flags=...", so
  that it can get a proper one; the installed checks fail on that line. Only a box that comes back 100 times while the
  campaign's clock stands still fails the run by name (`campaign.native-prompt
  ... keeps coming back`). A box dropped because another is open is also named.
- Stock screens only a person could leave do not open on the server
  (`RefuseDedicatedCoopScreen`): a dealer's shop ("Trading is not possible in
  co-op yet."), the brothel's scene (its time passes), a script's picture, the
  options and the save screen. Before, a talk that ended in the shop left the
  server there for good.
- Answered boxes log "[dedicated] native prompt answered OK|YES|NO (kind):
  text", so a playtest log shows every decision the server took.

Installed evidence (`full_engine_coop_installed_militia_battle.py --outcome
promoted`, a new fixture mode): 12 green militia hold B9 against the
attackers (10/10 killed, 9 militia lost). The stock "3 green militia have
been promoted to regular militia." box opens on the server's map and is
answered OK; the fixture sees it open and close. Both clients show the
battle notice, and the clock runs again after the acknowledgement. Negative
control: without the table entry for map notices, the box logs "requires
handling" and the run fails with `campaign.native-prompt`.

## Phase 10.3: the turn banner and an end-turn button (client)

- The client's real tactical view now shows whose turn it is, as stock does
  with its turn bar. The banner is centred at the top of the screen:
  - "Your team's turn" (green) with an "End turn (T)" button;
  - "Enemy turn" (red) / "Militia turn" (blue) / creature and civilian turns;
  - "Interrupt: your merc may act" with a "Pass (T)" button when one of the
    player's own mercs may use the interrupt, or "Interrupt: another
    player's merc acts" when only a teammate's merc may;
  - "Resolving..." while an interrupt resolves in the players' turn;
  - nothing in real time.
- The state comes from the replicated turn (`turnBased`, `activeTeam`,
  `interruptPhase`, `commandsBlocked`) and the player's own roster
  (`interruptActionEligible`). It is a pure function
  (`BuildFullEngineCoopClientPassiveTurnBanner`) with unit tests. Another
  team's turn is named even while the server resolves its moves. While a
  player action resolves it stays "Your team's turn" with the button hidden,
  so the banner does not flicker.
- (The banner made way for stock's own bar and button, see "stock's own team panel, merc panel and turn bar" of 2026-12-25.)
  The banner geometry was fixed (340×16, button 96 wide), header-only and
  shared by drawing, click resolution and diagnostics. A click on the offered
  button resolves before the roster, radar and terrain to a new click kind,
  `EndTurn`. The Screen submits the same `Controller.endTurn` as the T key:
  ending the players' turn, or passing this player's interrupt.
- Driver verbs (test-only): `TURN_UI` (banner state, team, button rect) and
  `END_TURN_CLICK` (one physical left click queued at the button's centre).

Installed evidence (`full_engine_coop_installed_turn_banner.py`): in the
untouched starter battle both banners show "Your team's turn" with the button
at the same place. Client A clicks it; the click becomes client A's applied
command 1 with no merc moved, and the turn serial goes 1 → 2 on both clients,
whose banners show "Enemy turn". Negative control: with the button's hit test
off, the same click falls through to the terrain, a merc walks one tile, and
the probe fails ("a merc moved: the click was not an end turn"). Not verified:
painted pixels (the probe reads the drawn model's state).

## Phase 10.4 (first slice): the arrow keys scroll the map (client)

- As in stock, the arrow keys now scroll the client's tactical view. Before,
  they moved the selected merc one tile, which left no way to look around the
  map. Each press re-centres the camera three tiles away in the arrow's
  screen direction, clamped to the map, through the presentation's own
  centring (`ScrollFullEngineCoopClientPresentationCamera`, which reuses
  `centerCameraAtGrid`). The camera then stops following the selected merc
  until Home recentres it. Moving stays a click, or M with a grid. The help
  line reads "Arrows scroll   click move". The controller keeps its
  relative-move request; no key is bound to it any more.
- Driver verbs (test-only): `CAMERA` (the render centre) and `TACTICAL_KEY
  UP|DOWN|LEFT|RIGHT|HOME` (one key press queued for the tactical Screen).

Installed evidence (`full_engine_coop_installed_camera.py`): after the seeded
A9 victory, client A's right arrow moves its render centre from (785,405) to
(815,375) (screen right: world x up, y down). No merc moves and no command is
sent; Home brings the view back to (785,405). Negative control: with the
scroll disabled, the centre never moves and the probe fails. Not yet: the
roof view toggle (stock's change-level), which also needs roof-level clicks.

## Phase 10.5 (first slice): the stock cursor for each action (client)

- The client's cursor was always the plain arrow. It is now the stock cursor
  for what a click would do: walk or run over the map (following Z), the
  target cursor while aiming a gun (F), the knife or punch cursor for a blade
  or an empty hand, the throw cursor (H), the grab hand while picking a door
  (D), the first-aid cross while picking a patient (B). It is the plain arrow
  over the panels, with the inventory open, while typing a grid (M) or with
  nobody selected.
- The choice is a pure policy (`Ja2/FullEngineCoopClientCursorPolicy.h`,
  `full_engine_coop_client_cursor_policy_tests`) over the controller's
  modes. The Screen maps it to stock cursor IDs. A cursor that cannot be drawn
  falls back to the plain arrow; only a failing plain arrow still stops the
  client, as before.
- Driver verbs (test-only): `CURSOR` (the chosen cursor, screen size, map
  view bottom) and `MOUSE_AT x y` (sets the mouse position); `TACTICAL_KEY`
  also takes F, Z and ESC.
- Fixed along the way (a bug from 4.2, fire at a tile): pressing F with a
  gun when no enemy is in view, or picking a tile, made the client drop its
  tactical view on every frame and flip to the fallback screen. The control
  feedback required an actor target twice: in its text plan and in the
  target-marker refresh. Aiming with nothing picked now reads "Fire: Tab
  picks a seen enemy, click picks a tile | Esc cancel", aiming at a tile
  reads "Fire at grid N | aim A | Enter fire, Esc cancel", and neither marks
  an actor (unit tests in the control-feedback and passive-UI suites). The
  fire-at-tile probe had used the driver's FIRE_TILE verb, so it never drew
  this state.

Installed evidence (`full_engine_coop_installed_cursor.py`): after the seeded
A9 victory, with the mouse over client A's map the cursor is walk; Z gives
run, and Z again walk; F (aiming the gun) gives target; Esc returns to walk;
over the TEAM panel (below y=648 on a 1366×768 screen) it is the plain
arrow. The probe also fails if the client logs any tactical-interface
failure; before the aiming fix it failed there, after F. Negative control:
with the policy bypassed, the cursor stays the plain arrow and the probe
fails. Not yet: name and health when hovering an actor (10.5b).

## Phase 10.7: battles elsewhere while players are in a loaded sector

- Since won sectors run the clock (2026-11-28), enemy groups move on while the
  players are in a loaded sector. A battle arriving elsewhere (an army group
  reaching a militia-held sector, an enemy at a player-held town) then went
  through the stock flow for a world-loaded game: invasion and
  reinforcement boxes, the pre-battle quote with its pause lock, the
  pre-battle screen. The co-op arrival deferral only works on a ready map.
- Now such an arrival is postponed one game minute, before the group moves,
  as stock postpones one during a battle. The postponement uses no random
  draw. It marks that it wants the map (`PostponeDedicatedCoopArrivalForMap`
  in `Ja2/DedicatedCoopArrival.cpp`, called from `GroupArrivedAtSector`).
  The runtime's existing automatic return then brings both players back to
  the map with the clock held (it saves there as usual). Once time runs, the
  arrival happens on the map and the existing deferral, militia autoresolve
  and battle notices take over.
- Only arrivals that would start a battle are postponed (stock's own
  would-fight test, and only an arrival that checks for battle: the groups
  stock adds alongside a battle without a check are never postponed), and
  only during peaceful play: a world loaded on the tactical screen, no
  combat and no enemy in the loaded sector. Until 2026-12-15 an arrival in the
  loaded sector itself was left to stock; that was wall 3/3n (its own section
  below), and it is now postponed too. Players cannot stall an attack by
  staying in a sector, because the postponement forces the return.
- First approach, dropped: deferring the decision while the world is loaded.
  The return's required save refused while an arrival decision was pending
  (such decisions are only saved since 2026-12-16, see "Stopping the server
  while a decision is open"), and clients reload the campaign from that save,
  so the return deadlocked.

Installed evidence (`full_engine_coop_installed_militia_battle.py --outcome
held-loaded`, a new fixture mode): the players stay in the won A9; the test
host sends an army group at militia-held B9, arriving two game minutes later.
The server logs "a campaign decision needs the map; returning to the
strategic map", commits the return checkpoint, and once time runs it
autoresolves the battle (12 militia held, 16/16 attackers killed). Both
clients show the notice, and the clock runs again after the acknowledgement.

Negative control (the postponement removed): the server logs "Enemy forces
have just been spotted in B9.", leaves the tactical screen for the stock
autoresolve screen (`game-screen=0 autoresolve=1/0`) and never returns to the
map. The probe fails waiting for the return marker, and the stop then waits
forever in "secured-sector return waiting".

Regression: the peaceful-clock, NPC-dialogue and contracts probes pass with
the change.

## Phase 10.6 (first slice): the stock message log on both clients

- Stock prints what happens in a fight and around it into its message
  history: interrupts, special hits and stat loss ("is hit in the legs and
  loses 3 points of agility"), drinks and bandaging, finished repairs,
  arrivals, battle cries. On the dedicated server those lines only reached
  its stdout; the clients saw none of them.
- Now the server keeps them. `MapScreenMessage` (`Utils/message.cpp`, the
  funnel for every line stock keeps) calls an observer after stock's own
  filters and colour change, so debug, beta and test lines and the
  immediate feedback popups never reach it, exactly as in a release build.
  The dedicated runtime binds the observer to a revisioned ledger
  (`Multiplayer/CoopMessageLog.h`, `Ja2/DedicatedCoopMessageLog.cpp`) and
  publishes the newest eight lines, with consecutive sequence numbers, to
  every campaign-ready peer each frame (`coop.message.log`, a fixed
  3904-byte message; lines are cut at 240 UTF-16 units).
- Each client merges those windows by sequence into its own history (32
  lines, kept across reconnects within one server session, no repeats; a
  burst larger than the window under backpressure is counted as missed,
  never reordered). Its tactical view draws them the way stock's tactical
  scroll does: the lines received in the last ten seconds, at most six,
  wrapped at word boundaries to stock's line width (screen width - 320),
  newest lowest, 30 pixels above the TEAM panel, in stock's colour for each
  line (the font palette entry), with a shadow.
- Not yet: damage numbers over the target and misses, which stock shows as
  floating text and tracers rather than as messages (a client-side
  follow-up), and the strategic map screen's message list.

Unit tests: `coop_message_log` (codec, ledger window, history merge with
repeats, gaps, late joiners and a new session, the ten-second view) and the
click-resolver test (the message area sits where stock puts it).

Installed evidence (`full_engine_coop_installed_use_item.py`, extended):
after the merc drinks from its canteen, the server prints stock's "Kaboom
drank Canteen"; both clients received it as line #8 with stock's light
yellow (colour 144) and their tactical views showed it.

Negative control (the observer left unbound): the drink is applied and both
breath values rise, but both clients' message histories stay empty and the
probe fails waiting for the line.

## Phase 10.5b: the name and life of the actor under the mouse

- Stock labels the soldier under the cursor (`DrawSelectedUIAboveGuy`): its
  name centred above it and, with health bars on heads, how much life it has
  left. The co-op client showed nothing, so a player could not tell which
  merc was which or how hurt an enemy was without the TEAM panel.
- Now the tactical view does the same for every actor it draws: the team's
  mercs, militia, civilians and the enemies the team sees (the replicated
  snapshot holds only those). The name is drawn centred above the body,
  hostiles in red, with a 30-pixel life bar under it; a bar that would leave
  the view is left out rather than clipped.
- Stock picks the soldier whose sprite is under the cursor. The client keeps
  no sprite boxes, so a pure policy (`Ja2/FullEngineCoopClientHoverPolicy.h`)
  places a stance-sized body box over each drawn actor's feet exactly where
  the stock renderer places the soldier (its world position, raised by the
  terrain height and by its own height adjustment, which holds the roof) and
  takes the frontmost body. It reads only the replicated snapshot and is
  recomputed every frame, since the mouse and the camera move without any
  tactical revision.

Unit tests (presentation interaction): the body under the mouse is labelled
with name and life; where two bodies overlap the frontmost wins; nothing
outside the view, over open ground or for an undrawn actor; terrain height
and a roof's height adjustment raise the body; prone bodies are low and wide.

Installed evidence (`full_engine_coop_installed_hover.py`): on each client the
mouse is put where that client says one merc's body is drawn, clear of the
others. Both tactical views labelled it "Kaboom" with life 71 of 71, matching
the replicated state, and labelled nothing over the TEAM panel.

Negative control (the label never handed to the overlay): the probe fails at
once, the view labelling nothing where Kaboom stands.

## Phase 10.6b: damage numbers over hurt actors

- Stock does not report hits as messages. It floats the damage beside the
  hurt soldier (`TacticalActorDamageFeedback.cpp`, `Interface Control.cpp`):
  "-N" in the tiny font, for eight steps of 250 ms (`DAMAGE_DISPLAY_DELAY`),
  drifting a pixel right and up per step. A hit while it shows adds to the
  number and restarts it, and bleeding ticks show too. The co-op client
  showed nothing, so a player could not tell a hit from a miss.
- The client learns of damage only as a lower life in the replicated
  snapshot. A pure tracker (`Ja2/FullEngineCoopClientDamagePolicy.h`)
  compares each actor's life with the previous snapshot of the same world
  and keeps stock's rules: a new number per hurt actor, adding and
  restarting while it shows, gone two seconds after the latest hit,
  forgotten with a new world, nothing for regained life. It keeps the
  actor's last pose, so a killing hit still floats where the soldier was
  last seen. The tactical view places each number beside the actor's body
  (the hover policy's projection) and draws it in white with a shadow,
  over the view only.

Unit tests (presentation interaction): no number on a world's first
snapshot, a hit floats its life loss, a second hit adds and keeps drifting,
expiry after eight steps, healing floats nothing, a killing hit keeps the
last pose, a new world forgets.

Installed evidence (`full_engine_coop_installed_self_aid.py`, extended): when
the test host wounds a merc in the starter battle, both clients float "-15"
over it, exactly the life the wound took (73 -> 58 on the server); the merc
then bandages itself as before.

Negative control (the tracker never observing): the wound lands on both
clients' replicated state, but no number floats on either and the probe
fails.

## Phase 10.8 (first slice): an aimed shot's chance and cost before firing

- Stock's targeting cursor shows, before a shot, what it will cost in action
  points at the chosen aim and its chance to hit. A co-op client has neither
  the shooter's stats nor the rules, so its aim line showed only the target
  and the aim.
- Now the client asks the server (`coop.tactical.preview.request`, 48
  bytes; answer `coop.tactical.preview.result`, 64 bytes; see
  `Multiplayer/CoopTacticalPreview.h`). The request names the world, the
  shooter, the target and the aim. The answer says Ready (the shot can be
  fired now), Refused (its own checks refuse it now, with the numbers when
  they could be computed), Stale (another world), NotYours (another
  player's merc: no numbers) or Unavailable.
- The server computes stock's numbers with the shot's own code
  (`PreviewAimedFirearmAttack` in `Tactical/Simulation Commands.cpp`): the
  shot's checks (`PrepareAimedFirearmAttackCommand`) decide Ready or
  Refused, the cost is `CalcTotalAPsToAttack` as those checks compute it,
  and the chance is stock's own readout (`DisplayCover.cpp`): the weapon
  actually used and the target's level set, `CalcChanceToHitGun`, and
  `ChanceToHitApproximation` when `INACCURATE_CTH_READOUT` is on (it is in
  the shipped 1.13 options, so a player sees the rounded chance, as in
  stock). Everything runs inside the private random stream
  (`ScopedReconstructionRandom`) and the touched soldier fields are
  restored, so a preview changes nothing; it never fires or spends points.
- Requests travel the campaign inbox and are answered at once to the asking
  peer only, at most one per peer per frame. The client keeps one request
  in flight for exactly the shot being aimed (shooter, target, aim, the
  shooter's points and the target's tile) and asks again when one of those
  changes or an answer is overdue; only the answer to its latest request is
  kept. The aim line then reads, for example, "aim 1 of 1 | hit 0% | AP 35
  of 100 | Enter fire, Esc cancel", or "can't fire now" when refused.
- Not yet: previews for bursts, melee and throws (10.11), and
  the reason a shot is refused.

Unit tests: `coop_tactical_preview` (both codecs, widths, strict fields,
numbers only for Ready and Refused), the control-feedback test (the line
with an answered, a refused and no preview), and `game_random_private_scope`
(Random() inside the private scope never moves the campaign stream, a nested
scope does not take over, and the campaign stream continues exactly where
it was).

Installed evidence (`full_engine_coop_installed_fire_preview.py`): in the
untouched starter battle, client A's Screen aims the selected merc's gun
(F picks the first seen enemy, Tab the next one; a gun's aim starts at 1).
The feedback line showed the server's numbers, "aim 1 of 1 | hit 0% | AP 33
of 96". One aim click down asked again and showed "aim 0 of 1 | hit 0% | AP
29 of 96". Enter fired at aim 0 and both clients show the merc's points 96 ->
67, exactly the previewed 29. The 0% is honest: the target stood 21 tiles
away against the gun's 10.5-tile range, and the shipped options set the
minimum chance to 0.

The stepped aim found a real bug first: the Screen matched the answer against
the aim as it was when the frame began, so for the rest of a frame in which
a key changed the aim, the line showed the old aim's numbers under the new
aim (aim 0 with aim 1's 35 points). The Screen now matches answers against
the controller's live aim and shows nothing until the answer for it arrives.

Negative control (the server reporting one point more than the shot's
cost): the probe fails with "the shot cost 31 points, the preview said 32".

## Phase 10.10: a move's cost on the move cursor (turn-based)

- In turn-based combat stock's move cursor shows what a move to the tile
  under the mouse would cost (`DrawUIMovementPath` in `Handle UI.cpp`:
  `UIPlotPath`, then `PlotPath` with the merc's movement mode, shown as
  `gsCurrentActionPoints`). The co-op client showed nothing.
- The preview message from 10.8 gains a second kind, Move
  (`CoopTacticalPreviewKind::Move`). The request names the merc, the tile
  (bytes 44-47, which a shot leaves zero) and the movement mode a click would
  use (in the aim byte), and carries the empty target. The widths and the wire
  version stay the same.
- The server prices the move with stock's own `PlotPath`, copying no route
  and plotting nothing (`PreviewPlotPathCost` in `Tactical/PATHAI.cpp`). It
  runs inside the probe scope the move admission already used, now shared as
  `PathProbeScope`, and inside the private random stream
  (`PreviewTacticalMove` in `Tactical/Simulation Commands.cpp`). The answer
  is Ready when the merc has the points now, or Refused with the price when
  he doesn't. The merc's own tile, an unknown movement mode and a tile with
  no path get no price.
- The client asks through the one preview slot it already keeps, only in
  turn-based combat with the move cursor up and nothing open, for the
  selected merc and the tile under the mouse. It asks again when the tile,
  the merc, his points or the movement mode change. The line then reads
  "Move to grid 5193 | AP 38 of 96", or adds "too few points"; a bleeding
  merc's bleeding follows. The first-aid hints come back when the mouse
  leaves the map.
- Unlike stock, no footsteps are drawn (only the number), and the line names
  the grid.
- Stock's own gap is kept. Stock's cursor prices every walk as a plain walk:
  `PlotPath` leaves the raised-weapon modifier out (`if ( 0 && ...)`). But
  1.13 walks a merc whose rifle is raised with it raised
  (`ALLOW_WALKING_WITH_WEAPON_RAISED`) and charges `AP_MODIFIER_WEAPON_READY`
  per tile. Such a walk costs more than the cursor says, in stock as here;
  the native fixture pins the gap.
- Stale hints fixed on the way: the aid lines said Space stops aid (Space
  selects the next merc since 11.1; Esc stops aid), the kit hint now says
  "Right-click, then click an adjacent wounded merc", and the fallback HUD's
  key list reads B fire mode, R run, Z stealth.

Unit tests: `coop_tactical_preview` (the move kind's layout and round trip,
one encoding for the empty target, no tile for a shot, no negative tile, only
known kinds, a refused move keeps its price); the control-feedback test (the
line, too few points, another tile, the bleeding kept, an off-map tile,
negative points and a move preview outside the move cursor refused, nothing
until the answer arrives); `native_coop_move_preflight` (the price refuses
other threads, restores the poisoned path globals, the actor and the campaign
stream, and has no price without a path; with both pathfinders a plain
five-tile walk debits exactly the 20 previewed points, and the raised walk
debits 25, stock's 20 plus one per tile).

Installed evidence (`full_engine_coop_installed_move_preview.py`): in the
untouched starter battle client A's merc stood on grid 4710 with 96 AP, his
weapon lowered. With the mouse on free tiles three steps away the line showed
the server's price: grid 5193 at 38 AP of 96, grid 4230 at 30 AP. Two other
tiles got no price, as tiles without a path do. Back on grid 5193 a
left-click walked there, and both clients show 96 -> 58 points, exactly the
38 previewed. The driver gained `MOVE_PREVIEW`.

Negative control (the server reporting one point more than the price): the
probe fails with "the move cost 33 points, the preview said 34" (that run
picked another tile), and the native fixture fails its price checks.

## Phase 11.1: stock's mouse aims, fires, strikes, throws and treats (client)

The client had grown its own keys for actions (F to aim, Tab and the arrows
to pick a target, + and - for aim, Enter to fire, H and a typed grid to
throw, a move click with a kit in hand for first aid). Players know JA2, so
the client now uses stock 1.13's mouse model (`Turn Based Input.cpp`,
`Real Time Input.cpp`, `Handle UI.cpp`, `UI Cursors.cpp`):

- A right-click turns the move cursor into the action cursor for the
  selected merc's hand item, and back. A gun gives the fire cursor, a blade
  or a fist the melee cursor, a grenade, thrown weapon or launcher the throw
  cursor, and a medical kit the first-aid cursor. Esc also ends it, and a
  click on a portrait selects and returns to the move cursor, as in stock.
- Pointing at a seen enemy turns the move cursor into the action cursor by
  itself, and moving off the enemy turns it back (stock's mouse-over switch,
  `gUIActionModeChangeDueToMouseOver`); a medical kit's cursor does not
  appear that way. The enemy is found when the input is handled, from the
  body under the mouse, or else a hostile standing on the tile under it
  (stock's `FindSoldierFromMouse`).
- Fire cursor in turn-based combat: it locks onto the enemy under it at the
  first aim level (stock's automatic confirm, `A_CHANGE_TO_CONFIM_ACTION`).
  Each right-click on a lock adds one aim level up to the shot's limit (from
  the server's preview, 10.8) and then starts over, and a left-click fires.
  With nothing locked, the first left-click on a tile locks it and the
  second fires at it (4.2); a right-click with nothing locked ends the
  cursor. Out of combat one left-click fires at the first aim level, as
  stock's `HandleLeftClickCursor` shoots directly.
- Melee cursor in turn-based combat: the first left-click locks the target,
  the second strikes (stock's confirm mode for knives and fists). Throw
  cursor: one left-click throws at the tile. First-aid cursor: one left-click
  treats the merc clicked (an ambiguous shared tile picks no one). A
  move-cursor click on a teammate now only selects him, kit or not.
- The aim line follows: "Fire: point at an enemy or click a tile |
  right-click cancels", and on a lock "... | click to fire, right-click aim"
  (turn-based) or "... | click to fire, right-click cancels" (real time).
- The old keys are gone from the tactical Screen; the ratchet forbids the
  key-driven targeting calls there. Run, reload, stance, doors, talking and
  the other hotkeys follow in 11.2 and 11.3.

Unit tests: the controller test (the action cursor starts unlocked, locks a
hostile at aim 0, steps the aim and wraps, keeps the aim when the same target
is locked again, never locks a teammate, keeps the cursor when the lock ends,
and every cancel ends the throw and aid cursors too), the control-feedback
test (the new hints in turn-based and real time, the throw and aid lines),
and the interaction test (a move click never starts first aid).

Installed evidence: `full_engine_coop_installed_cursor.py` right-clicks the
map and sees the target cursor, then Esc gives the walk cursor back.
`full_engine_coop_installed_fire_preview.py` puts the camera on a seen enemy
and the mouse on its body. With no click, the cursor became the target cursor
and locked the enemy; on an empty spot it became the walk cursor again, and
back on the enemy it locked again. The line showed the server's numbers
("aim 0 of 1 | hit 0% | AP 29 of 96 | click to fire, right-click aim"). A
right-click added an aim level ("aim 1 of 1", 33 AP), and a left-click
fired. Both clients show the merc's points 96 -> 63, exactly the preview. The driver gained `CLICK x y LEFT|RIGHT` (a
queued press and release) and `CENTER grid` (the camera, as a player
scrolls).

The probe found a real bug first: the lock flickered. Every server update
rebuilds the drawn overlay, which blanks its hover label until the next
render, and the Screen read that label before the render. So on those frames
the lock ended, the aim went back to 0, and a right-click there ended the
cursor. The Screen now asks for the actor under the mouse when it handles
input (`ResolveFullEngineCoopClientPresentationHover`), as stock does, and a
frame whose view can't tell keeps the lock.

Negative controls: with the right-click left unhandled the cursor probe
fails with "the tactical view showed cursor 1, not 3"; with the mouse-over
switch off the fire-preview probe fails the same way when the mouse is on
the enemy.

## Phase 11.2: doors by click and stock's door menu (client and server)

The client opened doors with its own mode (D, then Tab or the arrows to pick an
adjacent door, Enter to open or close, and K/L/U/C/X/T/E for the locked-door
actions). Stock opens doors with the mouse (`Handle Doors.cpp`,
`Interface.cpp`), and so does the client now:

- With the move cursor on a door the selected merc stands at, the cursor is
  stock's door cursor. A click opens the door, or closes it when open. A
  soldier under the mouse comes first, as in stock: a click on a body
  selects, so a door the merc stands in is clicked beside him.
- When the door is locked, the server answers the open with a new receipt
  reason, `DoorLocked` (22). It gives that answer only when one of stock's
  locked-door menu actions can be prepared there, which proves the door is
  closed, locked and seen and that the merc stands at it. Otherwise the answer
  stays a plain refusal, and a refused close is never a lock.
- On `DoorLocked` the client opens stock's door menu beside the click, with
  stock's own localized button texts (`pTacticalPopupButtonStrings`) in
  stock's order: Unlock, Use Crowbar, Lockpick, Use Door Explosive, Examine
  for Traps, Force Open, Untrap, Cancel. A click on a row sends that
  `HANDLE_DOOR_*` action, the existing co-op door action. A click off the
  menu, a right-click or Esc closes it. The cursor is the plain arrow over
  the open menu.
- Drawing and clicks share one pure geometry
  (`Ja2/FullEngineCoopClientDoorMenuPolicy.h`), and the Screen hit-tests it
  from the controller's own state. A world update that rebuilds the overlay
  can't lose a click on the menu.
- Not yet:
  - stock greys out the buttons the merc can't use (no key, kit, crowbar,
    explosive or points); the client offers every row and the server refuses
    the impossible ones;
  - stock's trap check when the menu opens (`DoTrapCheckOnStartingMenu`);
  - walking up to a far door first (11.2b): a click on a far door is still an
    ordinary move.

The `DoorLocked` receipt exposed an older client bug. The command line under
the view knew only the receipt reasons up to 20, and a cancelled receipt
could only be a session end. So a locked door, or an interrupted native
attack (reason 21, cancelled), failed the whole tactical view, which then
rebuilt itself every frame. The line now knows every reason the protocol
sends and follows the protocol's status rules.

Unit tests:
- protocol: `DoorLocked` is a known rejection with its exact byte and never
  accompanies an applied command;
- host: an open refused at a locked door names the lock, a close never does,
  and a plain refusal tries every menu action first;
- controller: only a door the merc stands at is usable; a click asks to open
  or close; the menu opens only on a closed door the merc stands at, and its
  row names the exact door and stock code;
- door-menu geometry and hit testing; the cursor policy; the command line's
  two new reasons.

Installed evidence (`full_engine_coop_installed_door_actions.py`, seeded locked
door): with the mouse on the door the cursor was the door cursor. A click came
back `DoorLocked` and stock's menu opened with its eight labelled rows. A click
on the Lockpick row ran the stock animated lockpick, retried the same way
until the lock opened. Out of combat stock's successful lockpick also opens
the door (`Handle Doors.cpp`), and both clients showed it open. A last click
closed it on both clients. A click while the merc is still finishing an
animation is refused, as stock ignores clicks then, and so is one while the
state is catching up ("retry"); the probe clicks again, as a player would. The
driver gained `GRID_POINT grid` (a screen point that a click resolves to that
tile, beside any soldier standing there) and `DOOR_MENU`; STATE now lists the
doors.

Negative control (the server never answering `DoorLocked`): the probe fails
with "the click on the locked door was not answered as locked" (reason 12, a
plain refusal).

## Phase 11.3 (first slice): stock's tactical keys (client)

The client's own tactical keys give way to stock 1.13's
(`Turn Based Input.cpp`, checked in this tree):

| Action | Was | Now (stock) |
| --- | --- | --- |
| Next merc | Tab or `]` (`[` previous) | Space |
| Centre on the merc | Home | `/` |
| Turn | Q / E | W (toward the mouse) |
| Stance | 1 / 2 / 3 | S / C / P, PgUp / PgDn |
| Run | Z | R |
| Reload | R | Alt+R |
| Stealth | Alt+Z | Z |
| End turn, pass interrupt | T | D |
| Back to the map | W, then Enter | M, then Enter |
| Leave the session | L | Alt+X (stock's exit) |
| Stop the merc | Space | Esc, with nothing open |
| Typed move grid | M | gone (moves are clicks) |

- Stock's Esc closes what is open: the action cursor, the door menu and the
  inventory as before. With nothing open it stops the merc's move or
  treatment, as stock's Esc stops a merc who is not standing still (Turn
  Based Input.cpp, "If soldier is not stationary, stop"); stopping treatment
  that way is co-op's.
- B for stock's weapon mode followed in 11.3b. Not yet: L for stock's look
  cursor, talking through stock's talk cursor (K now), the exit grid by click
  (U now), and stock's mouse wheel for the next and previous merc.

Installed evidence:
- the camera probe brings the view back with `/`;
- the cursor probe shows the run cursor with R;
- the battle-return and peaceful-sector probes arm the return to the map
  with M;
- the fire-preview and door probes still pass.

The driver's `TACTICAL_KEY` takes the stock key names, and its
`RETURN_MAP_INPUT` presses M.

This also fixes a regression from 11.2. STATE gained a `doors` list, and the
defensive probes' exact field check refused every observation. That check
is shared by the peaceful-sector, defensive-battle and battle-return probes;
CI runs only their helper tests, whose sample state had no doors either. The
field is now part of the check, and a not-ready STATE carries an empty list.

Negative control (the centre key bound to Home instead of `/`): the camera
probe fails with "/ did not bring the view back to the selected merc".

## Phase 11.3b: B is stock's fire-mode key (client)

- B cycles the selected merc's gun through single, burst and auto (stock
  `SetBurstMode`). The client's V for this is gone.
- B used to open the client's own first-aid picker (Tab or the arrows to pick
  a patient, Enter to start). No key opens it now: first aid is stock's action
  cursor with a medical kit in hand (11.1). A click on a wounded teammate
  treats him, and a click on the merc himself bandages him, as in stock.

Unit tests: the queued medical input test opens the picker through the
controller, and B passes through the medical router untouched.

Installed evidence (`full_engine_coop_installed_weapon_mode.py`): after the
controller cycles, the owner clicks the burst-capable merc on the map, which
selects him as a click on a soldier does in stock. Then B moves his fire mode
on both clients. The driver's CURSOR reply now names the Screen's selected
merc. The first B press of the run was refused with "state catching up; retry"
(`NotBaselineReady`), and the probe pressed again, as a player would.

Negative control (the Screen ignoring B): the probe fails with "stock's B was
refused" (no command at all).

Finding to fix next: in steady real-time play a command whose base revision
the server has not yet seen acknowledged is refused with `NotBaselineReady`
(`FullEngineCoopTacticalServer.cpp`, `unacknowledgedEquivalentRevision`).
The door and weapon-mode probes both met it.

## Phase 11.4: talking through stock's talk cursor (client)

- Stock talks with the mouse (`Turn Based Input.cpp`, `T_CHANGE_TO_TALKING`).
  With the move cursor on an NPC the merc can talk to now, the cursor turns
  into stock's talk cursor (`CURSOR_TALK`), and a click opens the
  conversation through the existing talk intent. The client's K for this is
  gone. An NPC qualifies when he is a named, friendly, conscious actor of
  another team on the merc's level within four tiles, the rules K used.
- Answering stayed as before (1 to 5 choose an approach, Esc leaves) until
  11.27a moved it onto stock's talk panel.
- Not yet: stock walks the merc over to a far NPC first; here the merc must
  be within four tiles (11.8 adds the walk-up). Giving an item still uses the inventory's K;
  stock's drag onto the NPC comes with the inventory slice.

Unit test: the cursor policy shows the talk cursor over such an NPC, running
or not, and the plain arrow while the inventory is open.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`): client A
walks its merc next to Fatima, puts the mouse on her (talk cursor) and clicks.
The talk panel opens on both clients and the conversation runs as before. The
driver's `CONVERSATION_INPUT` no longer opens a conversation; it only answers
one (11.27a removed it: the probes click the panel).

Negative control (the click on the NPC not talking, the talk cursor still
shown): the probe fails with "the command neither completed nor was refused".

## The client sends a command again when it was only behind (client)

In real time the server publishes a delta almost every frame. After each
command or gameplay delta it raised a command floor
(`FullEngineCoopTacticalServer.cpp`, `invalidateCommandWindow`; now only for a
new turn, interrupt or world, see "Orders got lost while another merc walked"),
and it refuses a command with `NotBaselineReady` until the client has
acknowledged that floor. So a command that crossed a delta still in flight was refused with
"state catching up; retry", although nothing was wrong. The door and
weapon-mode probes met it about once a run, and a player would have to click
again.

The client core now does the retry. When a final receipt says
`NotBaselineReady`, the client sends the same command again as its next
command. It does so as soon as its view holds the refusal's revision, which
is right away, since a receipt never runs ahead of the deltas before it,
and the acks for those deltas are already sent. It retries at most three
times per command and keeps the one-command lock meanwhile. The server
re-checks everything, so a retry can only be refused, never applied to the
wrong thing. Any other refusal stands. A world change or resync ends a
pending retry, and the refusal stands.

Unit test (client): three retries go out as consecutive commands with the
same actor and payload, the fourth refusal stands and unlocks, and a plain
refusal is never retried.

Installed evidence: in the weapon-mode probe the B press went out as command 5.
The next reading showed command 6 applied and nothing outstanding; the probe
had sent one B, so the client had sent command 5 again itself. The door probe
no longer met a refusal to click through (before, about one per run). The
probes now wait for the last receipt of such a chain (nothing outstanding)
before they judge it. The fire-preview and cursor probes still pass.

Negative control (no retries allowed): the client unit test fails with "a
refusal that only says the view was behind sends the same command again".

## Phase 11.5: exit grids by stock's exit arrows (client)

- Stock takes an exit grid (stairs, a basement hatch) with the mouse
  (`Handle UI.cpp`, `gfUIShowExitExitGrid`). Over an exit tile the cursor is
  the exit cursor. The first click arms the exit (stock's confirm arrows),
  and the second takes it for the squad.
- The client now does the same. It reads the exit tiles from the loaded
  map's own exit-grid table
  (`FullEngineCoopClientPresentationMapPlan::exitGridAt`, 12-byte records
  since map version 7, 7 before; a map smaller than the world is centred as
  stock's map translation does).
- Over an exit tile, for a selected merc on the ground floor, the cursor is
  stock's exit cursor (`CURSOR_EXIT_GRID`). The first click arms the exit for
  the selected merc's squad, and he walks onto the clicked tile if he doesn't
  stand on one. The second click takes the exit. That is the existing
  `TakeExitGrid` campaign action, and the server still checks that a squad
  member stands on an exit tile. Esc cancels the armed exit.
- U was the client's key for this. It is stock's action-cursor key again
  (`M_CHANGE_TO_ACTION`).

Unit tests: the map test reads the exit tile from the map's table and no tile
from a record that points off the map; the cursor policy shows the exit
cursor, and the action cursor wins over it.

Installed evidence, and what it doesn't cover:
- In Miguel's basement the dialogue probe puts the mouse on the exit tile up
  to A10 before the merc walks there, and the client shows stock's exit
  cursor. So it reads that map's exit table.
- The probe then clicks the exit as soon as the merc stands on it. In each
  run so far Miguel sent the squad up himself first (stock's
  `NPC_ACTION_LEAVE_HIDEOUT` fires as the merc nears the exit). So the
  installed runs have not yet taken an exit grid by the two clicks. The
  clicks feed the same exit input and server action that U and Enter used,
  which earlier runs proved through the same basement exit.
- Stock A10 has no surface exit grid (the basement is entered through
  Fatima's NPC action), so the exit-grid probe still records that it couldn't
  take one there.
- The driver's `RETURN_MAP_INPUT` no longer has a U.

## Phase 11.6: stock's mouse wheel (client)

- Stock's wheel (`Turn Based Input.cpp`, `HandleMouseTBWheel`): in the move
  cursor, wheel up selects the previous merc and wheel down the next, and the
  camera centres on him. With Alt held the wheel steps the stance down or up.
- On a locked turn-based shot (`HandleWheelAdjustCursorWOAB`), wheel down adds
  an aim level and wheel up takes one. It stops at the first level and at the
  shot's limit, unlike the right-click, which starts over.
- The Screen now reads SGP's `MOUSE_WHEEL_UP` and `MOUSE_WHEEL_DOWN` events,
  which it used to drop.

Unit test (controller): the wheel steps no aim without a lock or with a blade,
adds aim up to the limit without starting over, and takes one level a step.

Installed evidence: the cursor probe's wheel down selected client A's other
merc and wheel up the first again. The fire-preview probe stepped the locked
aim from 1 to 0 and back to 1 with the wheel, each step answered by the
server's preview, before firing at aim 1. The driver gained
`WHEEL x y UP|DOWN [ALT]`, and its CURSOR reply names the selected merc.

## Phase 11.7: stock's look cursor (client)

- Stock's L raises the look cursor (`LOOKCURSOR_MODE`, `CURSOR_LOOK`). A click
  turns the selected merc toward the clicked tile (`LC_LOOK`), and a
  right-click or Esc puts the cursor away.
- The client does the same through its existing face intent, with stock's
  eight directions from the merc to the tile. The cursor belongs to the merc
  it was raised for; it ends when the selection changes or another cursor
  takes over. W still turns the merc toward the mouse at once, as stock's W
  does.

Unit test: the cursor policy shows the look cursor while L is up, ahead of an
exit tile.

Installed evidence: the cursor probe presses L over a tile three steps
opposite client A's merc's facing and clicks it. Both clients show the merc
turned toward that tile. The driver's `TACTICAL_KEY` takes L.

Negative control (L ignored): the cursor probe fails with "the tactical view
showed cursor 1, not 11".

## Phase 11.8: stock's talk walk-up (client and server)

- Stock's talk cursor shows on any NPC the merc can talk to, near or far
  (`Real Time Input.cpp`, `IsValidTalkableNPC`). A click within the talk
  radius (four tiles, `NPC_TALK_RADIUS`) talks at once. Beyond it, in real
  time, the merc walks up first and talks on arrival (`HandleTalkInit`: the
  sweet spot within three tiles of the NPC, then a pending `MERC_TALK`).
- The co-op client showed the talk cursor only within four tiles, and the
  server refused a talk from farther.
- Now the client shows the talk cursor on a talkable NPC at any distance. K
  (give to the nearest NPC) keeps the radius and the server's adjacency.
- The server's talk preflight (`PrepareDedicatedCoopTalk`) either talks now
  or prepares stock's walk-up (`ApproachConversationCommand`). Its spot comes
  from `FindTalkApproachGrid` in `Tactical/PATHAI.cpp`, which runs stock's
  steps: the NPC's adjacent tile must be reachable, then the sweet spot,
  searched with the circular distance limit. It runs inside the path probe
  scope from 10.10, so finding the spot draws nothing from the campaign's
  random stream and leaves no path global changed.
- On arrival stock's own pending-talk completion opens the panel. The player
  who clicked is its initiator, as for a talk on the spot.
- The host accepts only these two commands from a talk preflight.
- As in stock there is no walk-up in turn-based combat; co-op still refuses
  talk in combat altogether.

Unit tests: the host test (a far talk enters the inbox as the walk-up with
the exact pair and the authority's spot; a preflight that yields any other
command is refused) and the dialogue probe's helper test (`ring_tiles`: free
tiles just beyond the talk radius, back toward a given tile).

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`): in A9 a
merc sees Fatima only from close by (from seven tiles five steps north of
her, none kept her in sight), and stock's talk cursor needs her drawn. So the
probe uses the shared team view: client A's merc stands next to her, and
client B's merc, 46 tiles away on grid 4710, clicks her under the talk
cursor. The server walked B's merc to grid 10809, three tiles from her.
The panel ("Why are you here?") opened on both clients for B's merc,
answerable by B only, and B left it. The rest of the run passed unchanged:
A's talk, the letter, the lead across A9 and A10, Miguel's basement, Miguel
reading the letter, Ira recruited, and the basement exit.

Negative control (the server refusing talks beyond the radius, as before):
the probe fails with "the authority rejected the command" (status 2, reason
12) on client B's far click.

## Phase 11.9: stock's door click from afar (client and server)

- In stock a click on a door the merc does not stand at walks him to the
  door's action tile and then opens it, or brings up the door menu when it is
  locked (`Handle UI.cpp`: `ApproachWorldObjectCommand` with the door
  pending). The co-op client only used doors the merc already stood at.
- Now the client shows the door cursor on, and clicks, any door the team
  sees on the merc's level.
- The server answers a door the merc does not stand at with a walk to its
  action tile, as an ordinary move through the move admission. The tile is
  stock's (`FindAdjacentGridEx` with the door flag), found inside the path
  probe scope from 10.10 (`FindDoorActionGrid`). This happens only for a door
  not yet as wanted, and after the locked-door menu answer.
- Once the merc that walked has stood still at the door for half a second,
  the client sends the click again, once. A send the client core refuses is
  tried again, at most three times.
- The wait ends on another command, another selection, or the door already
  as wanted. A stop short of the door gives up after ten seconds. The
  locked-door answer (11.2) then opens stock's menu as before.
- Unlike stock, the open (or the menu) follows on arrival as a second
  command, not as part of the walk. And only doors the team sees can be
  clicked, because the client is only told about doors in sight.
- Found on the way: a door click's first answer is Queued, and the client
  took it as the final answer and dropped the pending click. When the Queued
  and Applied answers arrived in the same frame it worked, which made the walk-up
  flaky. The client now waits for the final answer.

Unit tests: the host test (a far door enters the inbox as the walk to the
authority's action tile in the merc's mode, after the move admission; a
refused walk is refused plainly; a merc at a locked door still gets the
menu), the controller test (a far door is clicked too) and the door probe's
helpers (`door_seen`, `near_door_tiles`).

Installed evidence (`full_engine_coop_installed_door_actions.py`): the test
host locks the closed door nearest a player merc, 105 steps away at grid
21061. The team sees only doors in sight, so the owner first walks the merc
(ordinary move) to grid 20258, five steps out, where the door shows. There
the mouse on the door shows stock's door cursor, and a click was applied as
the walk. Both clients showed him on 20258, 20419, 20580, 20901 and then the
door tile 21061. The client clicked again on its own, the server answered
"locked", and stock's door menu opened. Its Lockpick row opened the lock on
the third try (each failed try retried by click, "locked", menu), stock
opened the door on both clients, and a last click closed it.

Negative control (a server that never walks to a door): the probe fails with
"the click on the far door did not walk the merc to it" (status 2, reason 12).

## Phase 11.10: stock's panel controls (client)

- Stock shows the selected merc's own panel, with his inventory, in two ways.
  `` ` `` switches between the TEAM panel and that panel
  (`ToggleTacticalPanels`), and a right-click on a merc's face in the TEAM
  panel opens his panel (`Interface Panels.cpp`, `gbNewPanel = SM_PANEL`).
  Stock's plain I does nothing.
- The client opened its inventory with its own I. Now `` ` `` opens and
  closes it, and a right-click on a portrait selects that merc and opens his
  inventory. I is gone.
- Still the client's own: the inventory opens as a modal panel (stock's
  merc panel leaves the map clickable), and its keys for giving, attaching,
  unloading, picking up and dropping remain. Stock's item cursor replaces
  them in the next slices.

Tests: the probe helpers (the inventory certification now opens the panel by
the portrait right-click, and the mocked probes learned `PORTRAIT_POINT` and
the right-click). The driver gained `PORTRAIT_POINT`, and `INVENTORY_INPUT`'s
open and the drop input's open now send `` ` ``.

Installed evidence: the process smoke's inventory certification opened client
A's inventory with a right-click on the merc's face in the TEAM panel, made two
click-driven swaps and three inspections and closed it with Esc. Its
drop-input step, and the dialogue probe's letter step, opened the inventory
with `` ` ``.

Negative control (the portrait right-click ignored): the smoke fails with
"shipping inventory input did not reach its requested visible state".

## Phase 11.11: stock's item cursor drops (client)

- Stock picks an item up onto the cursor with a click on its pocket and
  drops it with a click on the merc's own tile or one beside him
  (`Interface Items.cpp`, `HandleItemPointerClick`). A click back on a pocket
  places it there instead, with no confirmation either way.
- The client held the item the same way (a click on its pocket, a click on
  another pocket swaps), but dropped it only through its own X key, armed and
  then confirmed by a second X after a physical release.
- Now, with an item held and the inventory open, a click on the merc's tile
  or one of the eight around him drops it (`dropHeldItem`). A click on the
  held pocket puts it back. The X key, its arm-and-confirm gate and the drop
  modal are gone from the controller, the Screen and the panel. The panel
  says "Click a pocket: place | click beside the merc: drop | G give | click
  it again: put back" while an item is held.
- The checks that made sense for one click stay: an ordinary pocket stack, a
  current private token and view, and a merc ready to act. The ones that
  guarded the gap between arming and confirming went with it: the merc's tile,
  facing and pose.
- Unlike stock: the item lands at the merc's feet even when the click was on
  the tile beside him (the co-op drop places it there), the held item does not
  replace the mouse cursor yet (the presentation cursor refuses the extern item
  cursor; a small SGP addition is needed), and a far click does not throw the
  item.

Tests: the controller test (only a held ordinary pocket stack drops, as one
command naming the pocket and its token, the object leaves the cursor, a click
back puts it back, closing puts it back; a stale token, view or readiness
refuses, the merc's pose or tile does not), the panel test (the held-item
instructions, no confirmation), the interaction test, and the drop-input
probe's helper tests (eight steps).

Installed evidence (process smoke, `--verify-drop-input`): the merc's owner
opens the inventory with `` ` ``, clicks a pocket stack (held), clicks it again
(put back, no command), clicks it again (held) and clicks a tile beside the
merc: the server drops the whole stack at his feet. P and a click on the
original pocket pick it up again, and Esc closes the panel; the original pocket
and the ground are restored exactly. The driver's `DROP_INPUT` has the eight
steps, and `GRID_POINT`'s search is shared to find a tile beside the merc
above the open panel.

Found on the way (not fixed here): the smoke's inventory step picks a pair of
adjacent pockets on the same gear without knowing pocket sizes. It passed once
today and then failed four runs in a row at that pocket move; the one run with
the diagnostic on showed the server refusing 21->22 at its placement check.

Negative control (a client that never drops on a map click): the drop-input
step fails with "drop/pickup 2 did not settle; Applied=False".

## Phase 11.12: stock's item cursor gives to an NPC (client)

- With an item on stock's cursor, a click on a person gives it to him
  (`HandleItemPointerClick`: an NPC takes it through `SoldierGiveItem`).
- The client gave the selected item to the nearest NPC in reach with its own
  K key. Now, with an item held and the inventory open, a click on an NPC the
  merc can talk to (the talk cursor's target, 11.8) gives it to him in one
  command (`giveHeldItem`, the existing give intent), and the item leaves the
  cursor. The authority still checks that the NPC stands beside the merc and
  takes the item. K is gone.
- Unlike stock: the merc does not walk up to a far NPC first (the give needs
  him adjacent), and giving to a teammate still uses G (next slice: stock's
  click on the teammate with the authority placing the item as stock's
  `AutoPlaceObject` does).

Tests: the controller test (only a held hand or pocket object is given, as one
command naming that NPC, the pocket and its token; nobody or the merc himself
is no recipient; the object leaves the cursor and cannot be given twice) and
the panel's instructions ("Click a pocket: place | beside the merc: drop | an
NPC: give | G give | again: put back").

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`): after the
talk, client A opens the inventory with `` ` ``, holds Enrico's letter and,
with the camera on Fatima, clicks her: she takes the letter and answers. The
driver's `GIVE_INPUT` now clicks a free point on the NPC's body above the open
panel instead of sending K.

Negative control (the click on the NPC ignored): the dialogue probe fails at
the letter with "the command neither completed nor was refused".

## Phase 11.13: stock's item cursor fits an attachment (client)

- With an item on stock's cursor, a click on an item it fits onto attaches it
  (`HandleItemPointerClick` over an inventory slot: `ValidAttachment` /
  `ValidLaunchable`, then the stock attach). A scope or silencer goes onto a
  gun, a grenade into a launcher.
- The client fitted the selected item onto the hand item with its own A key.
  Now a click on any pocket whose item the held one fits onto sends the
  existing attach intent for exactly those two pockets, and the held item
  leaves the cursor. The fit is a public preflight from item numbers only
  (`FullEngineCoopClientItemFitsOnto`, the native attachment and launcher
  tables); the authority repeats the full native check on the real objects.
  A click on a pocket the item doesn't fit onto still places or swaps it.
  A is gone.
- Unlike stock: no attach onto an item lying on the ground or in another
  merc's inventory, and a failed attach shows no stock message yet (the
  receipt reason only).

Tests: the controller test (the attach names the held pocket and the clicked
one and empties the cursor; a complex target, the item itself or an empty
pocket is refused with the item still held; fitting a pocket that is not held
leaves the held item alone), the panel's instructions and ratchet rules (the
Screen fits through the native tables; no A key).

Installed evidence (`full_engine_coop_installed_attach.py`): the owner's
Screen selects the seeded merc with Tab, opens the inventory with `` ` ``,
holds the attachment with a click on its pocket and clicks the gun in the
hand with it (the driver's new `ATTACH_INPUT` clicks the rendered hand slot
only when the native tables say the held item fits). The attach receipt is
Applied, the server's gun carries the attachment, and the owner's view shows
the pocket empty.

Negative control (the fit check off, so the click on the gun is an ordinary
place/swap): the attach probe fails with "the attach was not applied"; the
same click became a swap of the gun into the attachment's small pocket, which
the authority rejects (status 2, reason 12).

## Phase 11.14: stock's Space passes a held item to a teammate (client)

- In stock, selecting another merc with his panel up keeps the panel and
  shows that merc (`InternalSelectSoldier` -> `SetCurrentTacticalPanelCurrentMerc`;
  Space is stock's next merc). With an item on the cursor the item keeps its
  owner, the panel shows the other merc (greyed out unless he is within 3
  tiles and in sight, `CheckForDisabledForGiveItem`), and a click on his
  pocket passes the item.
- The client had its own give mode: G, then Tab/[/] through the recipients.
  And with the panel up, Tab/[/] selected the next merc but closed the panel.
  Now Space with the panel up does what stock does (`cycleInventoryPanel`):
  - nothing held: the next merc is selected and his panel stays up;
  - an item held: the next teammate in reach shows (the holder stays
    selected); past the last one the holder's own panel shows again, the item
    still held. A click on the shown teammate's empty pocket sends the
    existing transfer.
  G, and Tab/[/] in the merc panel, are gone. (Tab/[/] still step through the
  ground list of the P pickup, which a later slice replaces.)
- Unlike stock: teammates out of reach are skipped rather than shown greyed
  out; only an empty pocket takes the item (no stack or swap); armour and
  other equipment slots don't pass; and if the shown teammate's inventory
  changes meanwhile, the pass is cancelled with a notice and the item leaves
  the cursor (the client's existing staleness rule; stock keeps it held).
- Also fixed: the driver's `INVENTORY_SELECT_NEXT` still sent Tab, which has
  not selected a merc since 11.3a (Space does); it sends Space now.

Tests: the controller test (Space with the panel down does nothing; nothing
held selects the next merc with the panel up; an item held shows the
teammate in reach, then the holder's own panel with the item still held,
then the teammate again; his empty pocket takes the item; held armour does not
pass; a teammate panel that changes meanwhile cancels the pass with a
notice), the panel's instructions, ratchet rules (no G, no Tab/[/] merc
cycling in the panel), and the probe helpers (Space names the merc selected
at that moment; a Space that changes nothing fails; the submitted command is
the outstanding one or a newer receipt).

Installed evidence (`full_engine_coop_installed_transfer.py`, process smoke
`--verify-transfer`): the giver is selected with Space and his panel opened
with `` ` ``; a click on his pocket holds the ammo stack; Space shows the
receiver's panel (driver `PANEL_NEXT_INPUT`); a click on the receiver's empty
pocket passes it (`PASS_INPUT`). The return: Space with nothing held brings
the receiver's panel up, and the same hold, Space and click send it back.
Both owner inventories change exactly and are restored; in combat each merc
pays 2 AP. The probe used to call the controller directly (`TRANSFER`).

Negative control (Space ignored in the merc panel): the transfer smoke fails
with "the inventory never showed Space change the shown panel".

## Phase 11.15: stock's item cursor uses an item on the merc's body (client)

- In stock, the merc panel shows the merc's body; an item put on it is used
  on him (`SMInvClickCamoCallback` -> `ApplyConsumable`: camouflage, a
  canteen, food, a drug). The region is `SM_BODYINV_X/Y`, 75 x 75
  (`CAMO_REGION_WIDTH/HEIGHT`): new inventory at 141 (640 family) or 151, 68;
  old inventory at 244, 6.
- The client used the selected item on the merc with its own U key. Now the
  panel layout has stock's body region; with an item held, a click there
  sends the existing use intent for that slot (`useHeldItem`) and the item
  leaves the cursor. Stock overlaps the body square with the head pockets; a
  pocket wins there. U in the panel is gone (U stays stock's action key
  outside it).
- Unlike stock: over a teammate's panel (Space while holding, 11.14) the body
  is his, and the client does not yet use the holder's item on another merc.

Tests: the panel geometry (stock's square for each inventory and width
family; its centre is the body; a pocket is never a body click, even where
they overlap; an incoherent model offers no body click), the controller test
(one use of exactly the held slot; the item leaves the cursor and cannot be
used twice; no use over a teammate's panel) and ratchet rules (stock's square,
behind the pockets; the use from the body click; no U in the panel).

Installed evidence (`full_engine_coop_installed_use_item.py`): the owner's
Screen selects the tired merc with Space, opens his panel with `` ` ``, holds
the canteen with a click on the hand and clicks the merc's body (driver
`USE_INPUT`, which checks the native hit resolver returns the body region).
The merc drinks, both clients show his breath restored and stock's "drank"
line. The old controller-direct `USE` driver verb is gone.

Negative control (the body click ignored): the use probe fails with "the click
on the merc's body sent no use: no receipt within 30 s".

## Phase 11.16: stock's hand picks up the items at the merc's feet (server + client)

- In stock, the move cursor turns into a hand over a visible item pool
  (`UIHandleInteractiveTilesAndItemsOnTerrain`: the normal hand in real time,
  the OK hand in turn-based combat; items are checked before doors). A click
  walks there and picks the item up: one item goes through `AutoPlaceObject`
  into the inventory (`SoldierGetItemFromWorld`), the AP is charged only when
  it is taken whole, and if nothing fits it lands on the cursor.
- The co-op pickup needed the client to name an exact empty pocket (P, then a
  pocket), which the client cannot choose as stock does: it doesn't know the
  pocket sizes or stock's placement order (stack first, guns to the hands,
  armour to the body...).
- Now the wire's pickup takes pocket 255 for "stock's auto placement"
  (`PickupWorldItemAutoPlaceSlot`; same 18-byte payload). The authority
  prepares the same retained pickup command with pocket 255 and the whole
  inventory pinned (`CaptureAutoPlaceInventoryState`) instead of one pocket.
  At execution it runs stock's `AutoPlaceObject` on the ground object itself
  (`ExecuteAutoPlacedGroundPickup`):
  - taken whole: it leaves the pool and the merc pays stock's AP;
  - partly placed (a stack that only partly fits): the rest stays on the
    ground and nothing is charged, as in stock;
  - nothing fits: refused, nothing changed (stock puts it on the cursor; the
    client has no native cursor for it yet).
  The exact-pocket pickup is unchanged and keeps its ratchet guard against
  any implicit placement; the auto placement lives in its own function with
  its own guard (no cursor, no stock UI pickup, no pool insertion).
- Client: with the merc selected, the cursor shows stock's hand over his own
  tile when items lie there (not over his body); a click picks the top item
  up with pocket 255, with the panel down or up (with an item held the same
  click is the drop, 11.11).
- Unlike stock: only the merc's own tile (the walk-up to a pool further away
  came in 11.23),
  the top item per click (no multi-item pickup menu), and the P list stays
  for picking into a chosen pocket until the cursor fallback exists.

Tests: the native ground pickup fixture (an auto placement is prepared with
the whole inventory pinned and journals as the same tag-38 command with pocket
255; an inventory changed after preparation refuses; taken whole: the item
leaves the pool and stock's 4 AP are charged once, and a replay cannot take it
twice; no room: nothing moves and nothing is charged; a partly placed stack
leaves the rest on the ground free), the intent codec (pocket 255 round
trips), the controller test (the hand only on the merc's own tile with items;
the top item with pocket 255; with the panel up too; not with an item held,
an outstanding command or no items), the cursor policy (the hand, the OK hand
in turn-based combat, before doors, after the action cursor, the arrow with
the panel up) and ratchet rules.

Installed evidence (`full_engine_coop_installed_complex_items.py`): the test
host drops a grenade at the merc's feet; Space selects the merc and clicks on
his own tile (driver `FEET_CLICK`, a point no body covers) pick up the top
item until the grenade is taken; the merc's grenades grow by one wherever
stock's placement put it. The probe used the controller-direct `PICKUP` into a
seeded pocket before.

Negative control (the authority refuses pocket 255): the complex-items probe
fails with "the pickup was refused" (status 2, reason 12).

## Phase 11.17: no P ground list; stock's hand picks up (client)

- Stock's `p` makes the merc go prone (and `P` transforms a gun's stock); the
  co-op panel used P for its own ground list (P, then Tab/[/] through the
  items at the feet and a click on an empty pocket). Stock picks up with the
  hand at the feet, which 11.16 added, so the panel's P mode is gone: its
  key, the list's Tab/[/] keys and the "P ground pickup" instructions.
- What remains of it: the controller's pickup-into-a-pocket API and the
  panel's ground-list drawing are no longer reachable from the Screen; the
  driver's controller-direct `PICKUP` verb still uses the API for the
  controller drop certificate. Stock's multi-item pickup menu would be the
  place to reuse the ground list later.
- The smoke's Screen drop certificate (`--verify-drop-input`) now has 7
  queued steps: open with `` ` ``, hold, put back, hold, a click beside the
  merc drops, a click on the merc's own tile picks the stack up again, Esc.
  The pickup goes through stock's auto placement, so the certificate no
  longer demands the original pocket: the ground entry is retired, other
  owners are untouched, and the whole stack arrived in pockets that were
  empty (holding exactly the stack when it took it whole) or held the same
  item (first object kept), with count and resources conserved
  (`_auto_place_matches`).

Tests: the probe helpers (7 steps; a partial, foreign or altered placement,
a rejected pickup, an old ground entry or an extra AP cost fails without a
replay) and the matcher's own cases; ratchet rule (no P, no pickup-list keys
in the Screen).

Installed evidence (smoke `--verify-drop-input`): the stack dropped from
pocket 21 (12 AP) and a click at the merc's feet with the panel up picked it
up; stock's placement put it back in pocket 21 for the same 12 AP. Negative
control (the feet click with the panel up ignored): the certificate fails
with "drop/pickup 3 did not settle; Applied=False".

## Phase 11.18: stock's Shift+right-click unloads a gun (client)

- Stock's merc panel unloads a gun with Shift+right-click when nothing is on
  the cursor and the gun has rounds (`SMInvClickCallback`:
  `EmptyWeaponMagazine`; a plain right-click opens the item description box,
  whose ammo button does the same).
- The client unloaded the selected gun with its own E key. Now, with the
  panel up and nothing held, a Shift+right-click on a pocket whose item is a
  gun (stock's `IC_GUN`, from the item data) sends the existing unload for
  that pocket; the authority checks the rest. E is gone.
- Unlike stock: the magazine goes into the pockets (stock's auto placement)
  or to the merc's feet, not onto the cursor; and a plain right-click does
  not open the description box yet.

Tests: ratchet rules (the Shift+right-click unload with nothing held and a gun
only; no E in the panel) and the panel's instructions.

Installed evidence (`full_engine_coop_installed_unload.py`): the owner's
Screen selects the merc with Space, opens his panel with `` ` `` and
Shift+right-clicks the loaded gun in his hand (driver `UNLOAD_INPUT`, which
queues the right press and release with Shift held); both clients show the
gun empty and the magazine in a pocket or at his feet. The controller-direct
`UNLOAD` driver verb is gone.

Run: the merc's gun went from 6 rounds to 0 on both clients and the magazine
went to pocket 25. Negative control (the Shift+right-click ignored): the
unload probe fails with "the Shift+right-click on the gun sent no unload: no
receipt within 30 s".

## Phase 11.19: stock's item cursor shows the held item (client + SGP)

- In stock the item on the cursor is drawn as the cursor itself: the item's
  interface picture through `EXTERN_CURSOR` (`guiExternVo`,
  `gusExternVoSubIndex`; Interface Items.cpp). The co-op client's held item
  (11.11 to 11.15) was only marked in the panel; the cursor stayed the arrow,
  because the presentation cursor refuses `EXTERN_CURSOR`.
- New SGP `SetPresentationItemCursor`: the given picture through
  `EXTERN_CURSOR` without the legacy blit decorations, inside the same cursor
  clip scope as the database cursors (now shared at file scope); the previous
  external picture is kept if this one cannot be drawn.
- Client: with the panel up and an item held (also the passed item over a
  teammate's panel, 11.14), the cursor is that item's picture everywhere,
  the same picture and frame the panel draws
  (`FullEngineCoopClientItemCursorGraphic`); the cursor policy's new
  `HeldItem` choice comes first once the tactical view is shown.
- Unlike stock: no throw or drop indicator on the item cursor over the map.

Tests: the cursor policy (the held item's cursor over the map and the panel,
whatever else is armed; not without the tactical view or with the panel
down), the probe's cursor numbering, the probe helper (the cursor must be the
held item's own picture) and ratchet rules (the SGP item cursor; the policy
order; the Screen drawing the panel's picture).

Installed evidence (`full_engine_coop_installed_attach.py`): after the click
that holds the attachment, the driver's `CURSOR` reports the held-item cursor,
the attachment as the held item, and the external picture the cursor draws
equal to the attachment's own picture.

Run: the held attachment (item 207) drew its picture (video object 8, frame
52) as the cursor. Negative control (the item cursor not drawn): the attach
probe fails with "the cursor never showed the held item's picture" (the
choice was the held item, but the drawn picture stayed 0, 0).

## Phase 11.17 follow-up: the loot marker at the merc's feet picks up too

- 11.17 said the old ground list was unreachable from the Screen, but the
  click dispatcher still opened it when a click hit the loot marker drawn at
  the merc's own feet (the marker may lie over a neighbouring tile's screen
  area, so the Screen's feet click of 11.16 does not always see it). That
  click is now stock's hand as well: the top item with stock's auto
  placement (`pickUpAtFeet`), ignored while a command is outstanding; the
  open panel still swallows marker clicks. A ratchet rule keeps the marker
  away from the ground list.
- Evidence: the click-dispatch unit test (busy: nothing; idle: the top item
  with pocket 255 and no list; the panel up: no move and no pickup). No
  installed probe clicks a loot marker; the feet click it mirrors is the
  11.16/11.17 installed evidence.

## Phase 11.20: stock's turn-based move takes two clicks (client)

- In stock turn-based combat the first click on a destination only enters the
  confirm mode (Turn Based Input.cpp: `C_WAIT_FOR_CONFIRM`, the path drawn);
  the next click moves the merc to the tile under the mouse then
  (`C_MOVE_MERC`). A right-click in the confirm mode goes back to the move
  mode (`A_CHANGE_TO_MOVE`). Real time moves on the first click.
- The client moved on the first click everywhere. Now, in turn-based combat
  (turn based and in combat), a move click first only arms
  (`confirmMove`; the click dispatch answers `MoveArmed`); the next move
  click sends the move to the tile clicked then. The confirm mode belongs to
  one merc, world and turn; another merc, a new turn, a right-click (which
  then does not toggle the action cursor), Esc or any sent command ends it.
  The move line tells "click again to move" after stock's price (or alone
  when no tile is priced).
- Unlike stock: stock's confirm cursor is a walk/run marker snapped onto the
  tile (`GOODWALK1`/`GOODRUN1` as a world UI element), which the client
  doesn't draw; the line says it instead.

Tests: the click dispatch (real time at once; in combat arm, then move to the
tile clicked then; disarm, another merc and a new turn end it; existing
combat tests click twice), the feedback line (the armed hint with and without
a price) and ratchet rules.

Installed evidence (`full_engine_coop_installed_move_preview.py`, the starter
battle in turn-based combat): the first left-click on the priced tile sends
nothing for 1.5 s and the line shows "| click again to move" after the price;
the second click walks there and both clients show exactly the previewed AP
spent.

Run: the first click on grid 5353 showed "Move to grid 5353 | AP 33 of 100 |
click again to move" and sent nothing; the second walked there, 100 -> 67
points on both clients. Negative control (no confirm mode): the probe fails
with "the first click never armed the move" (the first click moved at once).

## Phase 11.21: stock's item cursor passes to a teammate in the world (server + client)

- In stock, with an item on the cursor, a click on a teammate within 3 tiles
  passes it (Interface Items.cpp, `HandleItemPointerClick`): the teammate
  must see the giver (`SoldierTo3DLocationLineOfSightTest`), both need and
  pay 3 AP, and the item goes through `AutoPlaceObject` into him (stock then
  turns both to face each other and plays `PASS_OBJECT`).
- Wire: the transfer intent takes slot 255 for this pass
  (`TransferInventoryItemAutoPlaceSlot`; same payload). Server: the same
  retained transfer command with slot 255 pins the teammate's whole
  inventory instead of one empty slot and costs stock's 3 AP; its execution
  is its own function (`ExecuteWorldClickPass`, so the exact transfer keeps
  its guard against any implicit placement): `AutoPlaceObject` into the
  teammate, whole or in part (the rest stays in the giver's slot, as stock
  leaves it on the cursor), then both pay 3 AP. Nothing placed: refused,
  nothing changed (stock spends the AP and says there is no room).
- Shared hand continuation: the exact transfer's equipment continuation for a
  changed hand is now a function (`CompleteCoopHandEquipmentChange`), and the
  auto placements follow it for any hand they change: the pass (a gun lands
  in the teammate's empty hand, as stock's `AutoPlaceObject` prefers; the
  giver's hand empties) and the 11.16 pickup (a picked-up gun into an empty
  hand), so worn bonuses and the palette follow as for an exact transfer.
- Client: with the panel up and an item held, a click on one of the player's
  own mercs in the world (`passTarget`; his inventory is known to this
  client) passes it with slot 255; the item leaves the cursor. Teammates come
  before NPCs (give) and the drop, as stock checks the soldier under the
  mouse first.
- Unlike stock: no turn-to-face or pass animation; the other player's mercs
  are not pass targets yet (5.3: needs consent); no "no room" message.

Tests: the native transfer fixture (a pass is prepared at 3 AP with the
teammate's whole inventory pinned and journals as the same command; the whole
stack goes where `AutoPlaceObject` puts it and both pay 3 AP; a replay cannot
pass twice; a teammate inventory changed after preparation refuses; no room
moves and charges nothing; a gun passed into the teammate's empty hand
carries its worn camo across, 3 AP each), the intent codec (slot 255), the
controller (only the player's own other mercs; exactly the held pocket; the
cursor empties; held armour does not pass) and ratchet rules (the 11.12 and
11.16 rules follow the new code shape).

Installed evidence (smoke `--verify-transfer`): after the Space give and
return, the giver holds the stack again and a click on the receiver's body
(driver `PASS_CLICK`, a point no other body covers, above the panel) passes
it; the receiver's inventory gains the whole stack where stock's placement
puts it (`_auto_place_matches`) and, in combat, both pay 3 AP.

Run: a click on the receiver's body passed the stack; stock's placement put
it in his slot 25; in combat each paid 3 AP (92 -> 89, 84 -> 81). Negative
control (the authority refuses slot 255): after the Space give and return
pass, the smoke fails with "the world-click pass was refused" (status 2,
reason 12).

## Phase 11.22: stock's door menu greys what the merc cannot try (protocol + server + client)

- Stock's locked-door menu (Interface.cpp, `InitDoorOpenMenu`) disables each
  button the merc cannot use now (`DoorMenuActionAvailable`: a key for
  Unlock, a usable crowbar, a locksmith kit, a lock bomb, and the points for
  each; nothing for an EPC); a disabled button does nothing. The client's
  menu (11.2) offered every row, and the authority refused the impossible ones
  after the click.
- Protocol: a third preview kind, `DoorMenu`: the door tile, no target or
  aim; the answer's `chance` byte holds one bit per `HANDLE_DOOR_*` code,
  bit (code - EXAMINE) for EXAMINE (2) to CROWBAR (9), and `availablePoints`
  the merc's points. Server: `PreviewTacticalDoorMenu` is stock's
  `DoorMenuActionAvailable` for each code, read-only.
- Client: while the menu is open it asks for exactly that merc, door and
  points (the one preview slot: a shot first, then the door menu, then the
  move price); once answered the unavailable rows draw muted and ignore a
  click (the menu stays), as stock's disabled buttons. Until the answer
  arrives every row shows as before.

Tests: the preview codec (the door-menu request and its byte of bits; no
price or aim in the answer), the native preview (exactly
`DoorMenuActionAvailable` per code, no side effects; no merc or door, no
menu), the row rule (only Lockpick and Cancel live with just a kit; the
crowbar is the top bit; Cancel never greys) and ratchet rules (two 10.10
rules follow the shared door/move encoding).

Installed evidence (`full_engine_coop_installed_door_actions.py`): when the
"locked" answer opens the menu, the authority's availability shows: the
Lockpick row is live (the seeded locksmith kit) and, the merc carrying no
key, the key row is greyed; a click on it sends nothing for 1.5 s and the
menu stays; then the Lockpick row picks the lock as before.

Run: with only the seeded locksmith kit the authority greyed the key,
crowbar and explosive rows (6, 9, 7); a click on the greyed key row sent
nothing and the menu stayed; the Lockpick row then picked the lock. Negative
control (the authority answers no row available): the probe fails with "the
Lockpick row is greyed although the merc carries a kit" (every row greyed).
The check runs on the first menu, which the client's own click on arrival
(11.9) usually opens.

## Phase 1.3: stock's map-edge exit (protocol + server + client)

- Stock leaves a sector across a map edge with its exit arrows. When the view
  cannot scroll further and the mouse sits on that screen edge, Handle UI.cpp
  shows `OKForSectorExit`'s verdict in the move mode: the exit arrow or the
  no-exit arrow. A click opens the sector-exit dialog (`InitSectorExitMenu`);
  its OK walks the squad off the edge (`JumpIntoAdjacentSector`), and
  `AllMercsHaveWalkedOffSector` then either warps five minutes and loads the
  adjacent sector (a crossing of five minutes or less, between town sectors)
  or sends the squad, travelling, to the map screen.
- Client: on a screen edge the view cannot scroll past (stock's
  `ApplyScrolling` limit test, read-only:
  `FullEngineCoopClientPresentationCameraAtEdge`), in the move mode, the
  cursor is stock's exit arrow for that edge (`CURSOR_EXIT_*`), its no-exit
  arrow (`CURSOR_NOEXIT_*`), or once armed its confirm arrow
  (`CURSOR_CONEXIT_*`). The bottom edge is the screen's last row, over the
  panel, as in stock.
  - The exit arrow needs every member of the selected merc's squad in stock's
    band near that edge. The band is stock's own code, moved into
    `GridNoNearSectorExitEdge`, which `SoldierOKForSectorExit` now calls; the
    client applies it to the replicated positions. The edge of the world and
    a barrier show the no-exit arrow (the static `SectorInfo` traversability
    every process loads at start, read as `GetSectorMvtTimeForGroup` does).
  - The first click on the exit arrow arms leaving that way. The hint reads
    "Leave east to A10 with this squad? Click again or Enter: confirm  Esc:
    cancel". A second click (or Enter) sends the new campaign action
    `ExitSector` (kind 21: the secured sector, the squad's group and the
    sector across the edge); Esc cancels. A click on the no-exit arrow sends
    nothing and answers as stock does (since 10.6c: a line in the message
    lane and stock's UI message box): "You can't leave the sector from this
    side.", "%s is too far away." or, for co-op's whole squad, the exit
    menu's "All of your mercs must be in the vicinity in order to allow the
    squad to traverse."
- Server (`PlanDedicatedCoopEdgeTraversal`): the whole squad must pass stock's
  `SoldierOKForSectorExit`, and the crossing comes from
  `GetSectorMvtTimeForGroup` (the edge of the world or a barrier is refused).
  The squad leaves through the same shared return as an exit grid (drain,
  unload, checkpoint), re-planned first; a merc who walked away abandons it.
  Then:
  - a crossing of five minutes or less into a hostile-free sector (stock's
    town crossing): the squad moves with stock's own
    `SetInsertionDataFromAdjacentMoveDirection` (the opposite edge's insertion
    code), the clock warps as stock's does (to the whole minute five minutes
    later), and the sector loads with the squad in it;
  - any other crossing (a longer one, or into a hostile sector):
    `StartDedicatedCoopTravel` sends the squad on the map, the time leader
    runs the time, and a hostile arrival asks the usual battle decision.
- The secured-sector hint no longer names the old W and U keys: "Sector
  secured. M: map   Leave: an exit, or the map's edge".

Not like stock (yet):
- Only the whole squad leaves; stock's dialog also offers the selected merc
  alone.
- No exit dialog and no walk-off: the second click stands in for the
  dialog's OK with its default (a town crossing loads the sector, others go
  to the map). Mercs enter the next sector at its standard entry point for
  that edge, not mirrored from where each one left (stock's edgepoint
  classes).
- A hostile town neighbour is reached by travel and its battle decision;
  stock loads it at once and skips the pre-battle dialog.
- Underground edges are crossed as well since 2026-12-25 (the only way to a
  creature lair, and so to an infested mine): the arrow is allowed where the
  map has an entry point on that side, and the next sector loads at once,
  creatures or not. A battle underground still cannot be left over an edge.
- The view scrolls with the arrow keys only; stock also scrolls while the
  mouse rests on a screen edge.

Tests: the action codec (kind 21; a group, a sector token and a valid
destination are required) and its policy (only the sector across one edge of
the group's own; vehicle groups are unsupported, underground a retreat); the
client's arming (a sector two edges away, a diagonal one or an unknown group
does not arm; exit grid, map return and edge replace each other; Esc and a
new group observation disarm); the cursor policy (an arrow per edge, the
confirm and no-exit arrows, the south arrow over the panel, none while aiming
or with the panel up); the native planner on a loaded fixture (stock's band
and the all-squad rule, a roof, adjacency, a town crossing in five minutes, a
hostile neighbour by travel, a barrier, a long crossing, the re-plan, and the
relocation's opposite-edge insertion code); ratchet rules.

Installed evidence (`full_engine_coop_installed_map_edge.py`): after the
seeded A9 victory, on client A the arrow keys bring the view to each limit
and the mouse rests on that screen edge. A9's north edge (the edge of the
world) shows the no-exit arrow and a click sends nothing; the east edge shows
the no-exit arrow while the squad stands away. Each client walks its own
mercs into stock's band (tiles the test host reports from
`GridNoNearSectorExitEdge`), the arrow becomes the exit arrow, one click arms
(the confirm arrow; nothing reaches the server for 1.5 s) and a second
leaves. A9 to A10 is a town crossing: with A10 peaceful the squad is entered
at once and both clients' clocks read at least five whole minutes later;
with A10 hostile it travels and the A10 battle is entered and won (seeded).
The second crossing takes the other path (A10 south to B10 by travel, or
A10 west back to A9 at once), so each run proves both.

Fix found by this probe: a merc could be refused every move for good. Stock
pauses a walking merc on a moving animation's do-not-move frame (Soldier
Ani.cpp, code 402) and lifts the pause on its next moving frame (Overhead.cpp);
a merc whose route ended on such a frame keeps the pause while standing, which
stock ignores because the next walk lifts it before its first step. The co-op
move admission, and the inventory and first-aid pose checks, refused any
paused merc ("movement-paused"), so after some walks one merc never moved
again. Now only a pause with route left to walk (an unconsumed path or an
unreached final tile) holds him (`movementPausedEnRoute`). Native test: a
stale pause on a finished route, standing or in the movement pose, is
admitted; a pause on a tile wait or with path left is not. Negative control
(any pause holds): those three checks fail.

Run: A9's north edge showed the no-exit arrow and a click there sent nothing;
the east edge showed it while the squad stood away. The squad walked into the
band (2006, 1845, 2167, 2489), the exit arrow showed, the first click armed
and the second left: "(10,1) across edge 2, 5 minute(s), 4 mercs, enter", A10
loaded with the squad, the clock 111809 -> 112082 s. From A10's south edge
(the bottom row, over the panel): "(10,2) across edge 4, 104 minute(s), 4
mercs, travel", the squad on the map travelling to B10 (104 minutes).
Negative controls: without the server's warp the probe fails with "the
crossing did not take stock's five minutes: 111658 -> 111662 seconds"; with
the client's first click also confirming, it fails with "the first click left
the sector; stock's arrow opens the exit first".

## Phase 10.4 (second slice): stock's mouse scrolling (client)

- Stock scrolls the tactical view while the mouse rests on a screen edge
  (renderworld.cpp, `ScrollWorld`): the first or last row or column of the
  screen, the bottom row over the panel, a corner both ways. It waits its
  start timer first (STARTSCROLL, 200 ms), keeps scrolling while the mouse
  stays, and at the map's limit shows the exit arrows instead (1.3). It
  ignores the mouse with Alt or Ctrl down, under its popups
  (`gfIgnoreScrolling`: the door menu, the talk panel) and when
  `DISABLE_MOUSE_SCROLLING` is set in Ja2.ini.
- The client now does the same: after 200 ms on an edge the view takes the
  arrow keys' step (10.4) every 80 ms until stock's scroll limit
  (`FullEngineCoopClientPresentationCameraAtEdge`), where stock's exit or
  no-exit arrow takes over; each edge of a corner scrolls on its own, so a
  view at one limit still slides along it. Blocked as stock blocks it. The
  timing is a pure policy (`FullEngineCoopClientEdgeScroll`).
- The port confines the mouse to the window while it has focus and ignores
  mouse input without focus, so a windowed player scrolls as stock does in
  full screen.

Unit tests: the screen's edges (outermost rows and columns only, a corner is
two), the start wait, one step per interval while the mouse stays, leaving
and coming back waits again, a block stops it, a corner waits once.

Installed evidence (`full_engine_coop_installed_camera.py`): after the arrow
and / checks, the mouse rests on the bottom row: the view scrolled down by
itself from (795,395) to (1215,815) in 10 steps, stopped at the map's limit
where the bottom edge showed stock's no-exit arrow (the squad stands away from
that edge), and with the mouse back in the middle it stayed put, no merc moved
and no command was sent. (A9 at 1366x768 is only one step wider than the view
around the merc, so the probe uses its height.) Negative control (scrolling
always blocked): "the mouse on the bottom edge did not scroll the view". The
map-edge probe now parks the mouse mid-screen before it scrolls with the
arrow keys.

## Phase 5.6: stock auto-bandage, Alt+A (protocol + server + client)

- Stock bandages everyone in a cleared sector with Alt+A (Turn Based
  Input.cpp, `BeginAutoBandage`). Its checks answer with a box when it cannot
  start: "The sector isn't cleared", "No one needs first aid.", no medical kit,
  "Can't autobandage right now". Otherwise it asks "Apply first aid
  automatically?". Yes runs `AutoBandage(TRUE)`: the clock pauses and, every
  frame, `HandleAutoBandage` runs the strategic turn, the team's services, the
  overhead (the AI walks each medic to a patient) and the game events, while
  a panel shows the faces. It ends when `CanAutoBandage` finds nobody left
  (Done), or earlier on Esc or the Stop button. `AutoBandage(FALSE)` stands
  everyone up, gives back borrowed kits, unpauses and warps the clock by the
  time it charged (5 seconds a frame, at most 125).
- Stock code: `BeginAutoBandage`'s checks are now `AutoBandageStartRefusal`
  (the same order and the same result, without the boxes); `BeginAutoBandage`
  shows the same boxes from it. `BeginHeadlessAutoBandage` and
  `EndHeadlessAutoBandage` enter and leave through stock's own `AutoBandage`
  with only its drawing skipped (panel, popup, mouse mask, UI lock, keys and
  boxes); the per-frame simulation in `HandleAutoBandage` is unchanged. A
  headless run that could not bandage everyone says so in a message line
  (the replicated message log) instead of stock's box.
- Protocol: campaign actions `AutoBandage` (kind 22) and `StopAutoBandage`
  (kind 23) name only the secured sector. The campaign status carries
  `autoBandage` in byte 127 (a strict flag, only in a secured sector, part of
  the time-control state). Policy: any ready player may start it in the exact
  secured sector while it is not running, and stop it while it runs.
- Server: a start passes the runtime's own gates (peaceful play in the exact
  secured sector, no return to the map pending, not already running), then
  stock's checks; a refusal returns the check's code as the native detail.
  It ends at stock's completion, at a player's stop, after 120 s of real time
  (a stall), or when the sector stops being secured, always through stock's
  exit. While it runs the clock holds (stock's pause), every tactical command
  waits (`commandsBlocked`, as stock masks all input), and shared decisions
  hold. Log: "[dedicated] auto-bandage started at N seconds" and
  "[dedicated] auto-bandage ended (complete|stopped|stalled|unsecured|gone) at
  N seconds".
- Client: Alt+A in a secured sector raises stock's question in the hint
  ("Apply first aid automatically?   Enter: yes  Esc: no") and sends nothing;
  Enter sends `AutoBandage`, Esc answers no, and M, an exit grid or a map
  edge replaces it. A refusal shows stock's own box text in the hint for four
  seconds. While it runs every client shows "Applying first aid
  automatically...   Esc: stop"; Esc sends `StopAutoBandage`, and nothing
  else arms. The secured-sector hint now reads "Sector secured. M: map
  Alt+A: first aid   Leave: an exit or the map's edge". The letter A is used
  only with Alt; stock binds no attach key to it.

Not like stock (yet):
- No question after a won battle: stock asks by itself when someone bleeds
  (`ShouldBeginAutoBandage`); co-op still suppresses that, so a player
  presses Alt+A.
- No panel with the medics' and patients' faces, and no Done click: a run
  ends at stock's completion by itself.
- It is shared: either player starts it for the whole team and either player
  stops it.

Tests: native (`native_integrated_first_aid_auto_bandage`): stock's checks in
combat (not cleared), out of combat (may start), with nobody bleeding, without
a kit and without medical skill; the headless start enters stock's mode with
the clock paused and the headless end leaves it and unpauses. Action codec and
policy (kinds 22 and 23 carry only the sector token; start when idle, stop
while running, an older sector is stale), status byte 127 (round trip, strict
flag, only in a secured sector, part of the time state), the client's arming
(Alt+A, Enter, Esc, M replacing it, nothing to stop before it runs, only the
stop while it runs); ratchet rules.

Installed evidence (`full_engine_coop_installed_auto_bandage.py`; the server
runs at JA2_MAX_FPS=10 so that a run of a few frames leaves time for the
checks while it runs): after the seeded A9 victory, with nobody bleeding, Alt+A
on client A raised the question (on A only) and sent nothing; Enter got
"refused, detail 2" and A showed "No one needs first aid.". The test host
wounded one of client B's mercs (bleeding 15, a first-aid kit in hand; its
wound trigger may now fire more than once). On B, Alt+A then Esc sent
nothing. Alt+A then Enter: both clients showed it running with the clock held
at 111608 s, both showed commands blocked and a move from client A was not
sent; it ran to stock's completion (bleeding 15 -> 0 on both clients), the
clock charged 65 s (13 frames) and then ran again (111674). A second wound on
one of A's mercs, Alt+A, Enter on A and Esc while it ran: "ended (stopped)"
after 5 s charged, the merc still bleeding 15, the clock running again.
Negative controls: without the server's clock hold, "the clock did not move
by stock's auto-bandage charge: 111608 -> 111674"; with stock's first aid
skipped in the headless run, it ends "stalled" after the 120 s limit (stock's
cap of 125 s charged) and the probe fails with "did not run to stock's
completion".

## Phase 4.4b: stock's melee walk-up (server + client)

- Stock: the knife or fist cursor shows on any hostile on the merc's level.
  A click from afar walks the merc to the tile stock's `HandleItem` picks
  (`FindAdjacentGridEx`: the four straight neighbours for a punch, all eight
  for a blade), with a pending `MERC_KNIFEATTACK` / `MERC_PUNCH`. The strike
  starts on arrival, in the pending-action block of `Overhead.cpp`. The
  cursor's AP is the walk plus the strike (`CalcTotalAPsToAttack` plots the
  path).
- Before: the co-op client offered only hostiles on the eight neighbouring
  tiles. The server refused unless the merc already stood on the action tile.
  It also used the four-direction search for knives, so it refused a diagonal
  stab that stock allows.
- Server: `ResolveAuthoritativeMeleeAttack` asks `FindMeleeActionGrid`
  (`Tactical/PATHAI.cpp`). That runs stock's `HandleItem` search per weapon
  class, requires a path to the tile and computes stock's cursor AP. It runs
  inside the path probe scope from 10.10: its own random, and every path
  global plus the merc's melee path cache come back. The AP must be
  affordable. A walk-up must also pass the co-op move admission
  (`canBeginMoveToGrid`), as any walk does.
- The executor runs stock's `HandleItem`. For a walk-up it then checks that
  `HandleItem` gave the merc exactly the planned pending strike and a route
  to the planned tile. If a route started against the plan, the run fails
  closed (world integrity). If no route started, stock's previous pending
  action is put back and the command is discarded.
- Attack tracker: a walk-up binds the attack as "approaching". While the merc
  walks, no native attack chain is its own, so one ending meanwhile (an
  enemy's interrupt shot) is someone else's. A strike before arrival fails
  the run. On arrival both stock branches (punch and blade) report to the
  tracker (`NoteDedicatedCoopMeleeArrival`). From then on it follows the
  native chain as for an adjacent strike, or ends as interrupted if stock's
  begin refused.
- Each committed frame the runtime checks the walk
  (`UpdateDedicatedCoopMeleeApproach`). The attack ends as interrupted when
  the merc is gone or down, when stock's pending strike was replaced
  (cancelled), when the walk halted (stopped: stock's halt for a sighting or
  an interrupt), or after 3000 frames (stalled). Stock's leftover pending
  strike is cleared. The receipt is Cancelled with `NativeAttackInterrupted`,
  and the server logs "[dedicated] melee walk-up ended (why)".
- Client: melee targeting offers every hostile on the merc's level. In
  turn-based combat the first click locks the target and the second strikes,
  as before (11.1).

Not like stock:
- Every player's orders wait during the walk (`commandsBlocked`: an attack is
  pending). Stock locks its own interface during a walk-up too (`SetUIBusy`).
- A walk halted short drops the strike, and the owner clicks again. Stock
  keeps the pending strike until the next order replaces it.

Tests: native `native_coop_melee_approach` (the attack fixture's
`--melee-approach` mode):
- an unbound tracker tracks nothing; a walk-up stays pending while the merc
  walks, owns no native chain and refuses a second attack; walking counts a
  moving pose, a queued move and a delayed step; an unrelated attack ending
  meanwhile is not claimed;
- stock's sighting halt ends it "stopped" (stock's pending strike cleared);
  a stop ends it "cancelled", as does another pending action, which it leaves
  untouched; a merc below OKLIFE ends it "merc down"; 3000 frames end it
  "stalled"; an abandoned walk-up resets;
- another merc's arrival is ignored; the arrival hands over the native
  chain, which completes the attack at the strike; an arrival whose begin
  refused ends it interrupted;
- for a knife, a pending punch does not match, and a strike before arrival
  fails closed.

Also: the controller test (`TestMeleeTargetingOffersHostilesOnTheMercsLevel`:
a hostile two tiles away is offered and locked, one on a roof is not), the
probe's helper tests, and ratchet rules (the resolve and executor, the
probe, both arrival branches, the tracker, the runtime poll and the client's
candidate rule).

Negative controls (native): without the leftover-strike clear the fixture
fails three checks; without the owner guard during the walk, two.

Installed evidence (`full_engine_coop_installed_melee.py --walk-up
--mode knife|fist`). In the untouched starter battle at the player's turn,
the test host arms the merc (a knife from the game data, or an empty hand),
puts it two or three tiles from an enemy the team sees, facing it, and logs
stock's action tile and cursor cost. Client A then uses stock's mouse: a
click on the merc's TEAM face selects it, the mouse on the enemy shows
stock's knife or fist cursor, one click locks the target and a second
strikes. The probe requires that:
- both clients showed every order waiting during the walk;
- both clients showed the merc moving from its tile onto stock's action
  tile, next to the enemy;
- the receipt was Applied after the strike;
- both clients showed the AP spent.

Runs:
- knife: 6133 -> 6292 -> 6451 with one click, AP 100 -> 54 (46 spent;
  stock's cursor shows 49 for this strike), enemy life 50 -> 16;
- knife: 6294 -> 6293 -> 6292 -> 6451, AP 96 -> 45 (51 spent, as the cursor
  shows), and the stab killed the enemy;
- fist: 6294 -> 6293 -> 6292 -> 6451, AP 96 -> 49 (47 spent, as the cursor
  shows), enemy life 50 -> 44.

None of the walks was halted, so the halt path is proven only by the native
fixture. The probe clicks again after a halted attempt, at most three times.

The adjacent modes still pass: knife AP 96 -> 76 (enemy life 50 -> 23),
fist AP 96 -> 80 (a miss). Negative control (the server refusing a strike
unless the merc already stands on the action tile, the old rule): the
walk-up probe fails with "the knife walk-up was refused" (status 2,
reason 12).

Fixed along the way in the test host: its placement turned the merc away
from the enemy. Stock's `GetDirectionToGridNoFromGridNo(a, b)` points from
`a` to `b`, despite its name; the host now uses stock's
`GetDirectionFromGridNo`. The placement also leaves the merc at rest
(direction and desired direction equal): a half-finished turn holds every
co-op move.

## Phase 11.23: stock's hand walks to items farther away (client)

- Stock: in the move mode, the mouse resting on a visible item pool for more
  than 1.5 s switches to the hand mode (`UIHandleMOnTerrain`:
  `M_CHANGE_TO_HANDMODE`), and leaving the pool switches back
  (`UIHandleHCOnTerrain`). Over the pool the hand mode shows the OK hand, in
  real time too. Its click (`HandleHandCursorClick`) needs no turn-based
  confirm: `SoldierPickupItem` walks the merc to the pool with a pending
  `MERC_PICKUPITEM` and picks the item up on arrival. Before the hand shows,
  a click there is an ordinary move.
- Before: the co-op hand worked only on the merc's own tile (11.16). A click
  on a pool farther away just moved him there.
- Now the client copies stock's hand mode over a pool the merc's private view
  marks (the nearby-loot markers: on his level, within 12 tiles, not his own
  tile). After the 1.5 s rest the cursor is stock's OK hand, which wins over
  an exit tile as in stock's hand mode. The hand click sends an ordinary move
  to the pool's tile, in turn-based combat too, without the confirm click.
- Once the move is applied and the merc has stood still on the pool for half
  a second with items at his feet, the client sends stock's hand click there,
  once. That picks up the top item, which the authority places as stock's
  `AutoPlaceObject` does (11.16). A send the client core refuses is tried
  again, at most three times.
- As with the walk to a door (11.9), the wait ends on another command,
  another selection, another world, a refused walk, or a stop short of the
  pool (after ten seconds).
- No server change: the walk goes through the ordinary move admission, and
  the pickup is the 11.16 pickup.

Not like stock:
- The pickup follows on arrival as a second command, not as stock's pending
  action. So in turn-based combat the click is not refused up front when the
  walk plus the pickup costs more than the merc has (stock's
  `UIOkForItemPickup`). He walks, and the pickup is refused if his points
  ran out.
- A pool the merc cannot stand on (on a table or another structure) gets the
  hand, but the walk there is refused. Stock walks him beside it
  (`AdjustGridNoForItemPlacement`); that is the adjacent pickup of 5.4.
- Only pools within the private view's 12-tile markers.
- The top item per click, with no multi-item pickup menu (as in 11.16).
- Selecting another merc ends the wait; stock keeps the pending pickup.

Tests:
- The helper test (`FullEngineCoopClientItemWalk.h`, in the cursor policy
  executable):
  - the 1.5 s rest; another pool, another world or no pool restarts it;
  - the walk waits for the applied move, then for the merc standing still
    on the pool with items at his feet, and sends the pickup once;
  - a refused send is retried, at most three times;
  - the wait ends on another command, another selection, another world, the
    merc gone, a refused walk, or ten seconds short of the pool.
- The cursor policy: the OK hand over a pool farther away, after the feet's
  hand and the action cursor, before a door, and not with the panel up.
- The controller test (`TestItemsNearbyAreThePoolsTheMercsViewMarks`): only a
  marked pool on the merc's level, not his own tile, not from a stale view,
  not with a command outstanding or an item held.
- The probe's helper tests and the ratchet rules.

Installed evidence (`full_engine_coop_installed_complex_items.py --walk`):
- After the seeded A9 victory, the test host lays the grenade on an empty
  tile three to six steps from the merc. The tile is one he can walk to and
  stand on, with no exit grid; here 4387, three steps from 4870.
- On client A, Tab selects the merc and the view centres on the grenade's
  tile. With the mouse there, the cursor was first the walk cursor and showed
  stock's OK hand 1.62 s later.
- One click: both clients showed the merc on 4870, 4709, 4548 and then 4387.
  Client A's two commands, the walk and then the pickup it sent on its own,
  were both Applied. The merc's grenades went from 1 to 2, with stock's
  placement putting the new one in slot 25, and the marker was gone.

Negative control (a client that never sends the pickup on arrival): the probe
fails with "the merc never picked the grenade up after the hand click". The
walk was Applied, and both clients showed the merc on the grenade's tile.

## Saving while connected: autosave on the time leader's pause (server)

- Before: any save disconnects every client (about a second to reconnect,
  plus a checkpoint download). So while players were connected, the optional
  timer never saved, and the campaign was saved only at map returns and at
  shutdown. A crash during long map or sector play lost that time.
- The user's choice (2026-12-08): save on the map when the time leader
  pauses, at most every ten minutes, accepting the short reconnect.
- When the time leader's pause is applied on the worldless map (the stock
  time keys; only the ready leader's request is applied), the server asks for
  an autosave. It saves through the same drain a map return uses: admission
  stops, every client disconnects, the checkpoint is committed and
  superseded, and admission reopens. Both clients reconnect to the paused map.
- The pure policy (`EvaluateDedicatedCoopPauseAutosave`):
  - drop the request when time runs again or the map is no longer worldless;
  - "not due" within `--checkpoint-autosave-seconds` of the last save (a new
    server option: default 600 s, ten minutes; 60 to 86400; any save counts,
    a map return too);
  - wait while the pause's own result is still on its way to the leader;
  - else save.
- A save that is not eligible at that moment (a decision or a command in
  flight) is skipped with its reason and waits for the next pause. The server
  logs "pause autosave not due", "committed at world minute N" or
  "skipped: reason".
- Other optional checkpoints still never disconnect players. Saving in a
  loaded sector stays as before (at the map return and at shutdown).
- The installed probes' shared guard (`qualification_guard`) counts each
  "pause autosave committed" as a planned reconnect, so a long probe whose
  leader pauses on the map keeps qualifying.

Tests:
- the policy test (`TestPauseAutosaveFollowsTheLeadersPause`);
- the option tests (`--checkpoint-autosave-seconds`: the ten-minute default,
  both bounds, given once, co-op only);
- the probe's helper tests;
- ratchet rules:
  - only the leader's applied pause asks for the autosave;
  - only the autosave passes the connected-players guard;
  - the autosave follows the policy and saves through the drain;
  - the policy keeps its order.

Installed evidence (`full_engine_coop_installed_pause_autosave.py`). The probe
starts the server with `--checkpoint-autosave-seconds=60`. The other probes keep
the ten-minute default, so their pauses stay clear of autosave reconnects:
- After the seeded A9 victory, the clients return to the map, which saves the
  campaign.
- The time leader uses the stock time keys: five minutes a second, then pause.
  The pause came 4 s after that save, so the server logged "not due" and did
  not save.
- After the 60 s the leader ran the clock and paused again. The server saved
  the campaign at world minute 1870, the minute the clients showed paused.
- Both clients reconnected to the map, still paused at world second 112210,
  with the same time leader.

Negative control (the old rule: no optional checkpoint while clients are
connected): the probe fails with "the pause autosave was skipped: [dedicated]
pause autosave skipped: network queue not drained".

## Phase 9.1: Omerta to Drassen, the first real leg (installed qualification)

`full_engine_coop_installed_drassen_leg.py` plays the campaign's first trip
the way two players would, through stock Screen input only:
- Two clients win the starter battle at A9 (seeded) and return to the map.
- One player orders the squad to Drassen's airport (D13) with the map's
  arrow keys and Enter. The time leader runs the clock.
- No fixture moves the squad or clears its route. Every battle on the way,
  and the airport's garrison, is entered from its arrival decision and won
  with a seeded victory, as the starter battle is.
- After each win the squad returns to the map, which saves the campaign, and
  the player orders it on again. That is stock behaviour: entering a battle
  clears the route of every player group in it
  (`ClearMovementForAllInvolvedPlayerGroups`, `Strategic/PreBattle
  Interface.cpp`). A run that waited instead saw the squad stay put after each
  battle (B11, B13, C13), as in stock.
  Meanwhile scenes are skipped and campaign notices acknowledged, as players
  would.
- The leg ends with the airport taken, the squad on the map at D13, and the
  server stopping with a clean checkpoint.

Not qualified here: the battles themselves (seeded victories, not fought),
and physical input or painted pixels. The NPC chain in Omerta (Fatima,
Miguel, Ira) is proven separately by `full_engine_coop_installed_npc_dialogue.py`,
and paid militia in Drassen by `full_engine_coop_installed_drassen_militia.py`;
chaining all three into one campaign driver is the next step (0.3).

Tests: the probe's helper tests (the route keys from Omerta, and a re-order
from where a battle left the squad). This slice is test-only, so it adds no
ratchet rules. The probe fails if a squad on its way sits in one sector for an
hour of running time (a route lost without a battle).

Installed evidence:
- The squad went A9, A10, B10, B11, B12, B13, C13, D13. The route was
  ordered four times: from A9, then after the battles at B11, B13 and C13.
- It won four battles on the way: B11, then Drassen's three sectors B13, C13
  and the airport D13 (world seconds 123480 to 134760, about three game hours
  from B11 to the airport). One Meanwhile scene was skipped.
- The squad was on the map at D13 at world second 134767, and the server
  stopped with a clean checkpoint.
- Five runs: four passed. One early run failed when the probe seeded the C13
  victory while the enemy still had the turn on entering the town; the
  fixture refuses that and stops. The probe now waits until both clients
  agree on an idle player boundary (no interrupt, the players' turn if in
  combat, nothing outstanding) on two reads a second apart. The fixture now
  also names the refused condition ("starter victory refused: ..."). Two
  runs in a row passed after that change.

Negative control (`--trust-route`: the squad is not ordered on after a
battle): the probe fails with "the squad sat in [11, 2] for an hour of running
time: its route to D13 was lost".

### The queen's counterattack (`--counterattack`)

With this option the trip goes on. The queen's scene for Drassen's liberation
starts, a player skips it, and stock sends her army: four groups. The squad waits
at the airport on the running clock. An attack on it must come within five game
days, is entered from its arrival decision and won (seeded, as above), and a full
day without another attack must follow. Boxes for sectors the army takes elsewhere
are acknowledged as they come.

`ja2-coop-drassen-leg-op74va16`: the squad won B11, B13, C13 and D13, skipped two
scenes, was attacked at D13 at world second 294120 (about 44 hours after it took
the airport), won, and held the town for the next 24 hours while the army took C13.
The server then stopped with a clean checkpoint. `--fight-battles N` fights the
first N battles for real instead. `ja2-coop-drassen-leg-16od7jg0` passed that way
with one battle won by fighting.

A squad that stops on the way for an hour without a battle has either lost its route
(the probe fails) or somebody fell asleep: stock halts the whole group, clears its
route and stops the clock when one merc is too tired to go on
(`AnyMercInGroupCantContinueMoving`). The probe then looks in the team list, lets the
squad rest until everybody is awake, and orders it on.

## Phase 0.3: the campaign driver, Omerta to Drassen in one campaign (installed qualification)

`full_engine_coop_installed_campaign_driver.py` chains the qualified legs in
one two-player campaign, each starting from the state the last one left,
through stock Screen input only:
1. The starter battle at A9 (a seeded victory), held for peaceful play.
2. Omerta's story, the steps of `full_engine_coop_installed_npc_dialogue.py`:
   Fatima, Enrico's letter, Miguel's basement, Ira joins, back on the map at
   A9, where militia orders are a stock refusal (no facility in Omerta).
3. The trip to Drassen, the leg of `full_engine_coop_installed_drassen_leg.py`
   (9.1): A9 to the airport D13, every battle on the way entered and won.
4. Militia orders in the real Drassen (not the seeded one): every squad member
   gets an order, which is applied (the stock fee leaves the shared balance) or
   refused by a stock rule. As in stock, an applied training assignment takes
   the merc off the squad, so the probe reads the squad again before each
   order.
5. The server stops with a clean checkpoint.

The legs are shared code: the driver calls the dialogue probe's steps and the
leg probe's `Leg`/`drassen_leg`. `Leg.adopt` takes over the counts another leg
left: the map-return saves, the planned reconnects and the seeded victories.

`--counterattack` goes on after that: the queen's army comes for Drassen, is beaten,
and a day passes without another attack (see the Drassen leg above). If training took
the squad's mercs away, the campaign waits for the attack from D13 as it is.
`--fight-battles N` has the two players win the first N battles after Omerta by
fighting. The starter battle stays seeded: the squad has no medical kit then, and in
`ja2-coop-campaign-driver-wnyta611` (won by fighting in 49 turns, nobody down) the
merc who carried Enrico's letter bled until they lost consciousness on the way to
Fatima, where the story stops.

Not qualified here: the militia session finishing (proven by
`full_engine_coop_installed_drassen_militia.py`), and resuming the campaign from its
save.

Tests: the driver's helper tests (the legs run in campaign order, and the
Drassen leg takes over Omerta's planned reconnects). Test-only, no ratchet
rules.

Installed evidence:
- One campaign: the starter battle, Omerta's story (the letter given, Miguel
  read it, Ira joined), back at A9 with militia refused, then A9 to D13 with
  four battles won (B11, B13, C13, D13; world seconds 124260 to 135540).
- In D13, the order for one of the four starting mercs was applied. The stock
  fee of $750 left the shared balance (19140 to 18390), and the trainer left
  the squad. Stock rules refused the other three starting mercs and Ira.
- The server stopped with a clean checkpoint.
- A first run read the squad only once. After the trainer left, the fifth
  order wrapped back to the first merc, and Ira never got one. The probe now
  reads the squad before each order and requires every member to be ordered
  once.

- `--counterattack` with seeded victories: passed (`ja2-coop-campaign-driver-fun0m5fr`).

## Phase 9.2: a tour of the towns (installed, finds faults)

`full_engine_coop_installed_tour.py` takes one two-player campaign beyond Drassen:
by default the SAM sites, Alma, Cambria, Estoni, San Mona, Chitzena, Grumm, Orta,
Balime and the first streets of Meduna (`--route` for another list, `--from-omerta`
to start at A9). Each stretch is one order on stock's map. Battles are entered from
their decision and won with a seeded victory, or by fighting with `--fight-battles
N`; scenes are skipped, notices acknowledged, and contracts that end are renewed. With
`--doctor` the test host treats the wounded after every battle, so that four mercs last for
the whole route. With `--hire N` a player first hires N AIM mercs, who join the squad. A
stop that asks for anything else fails by name.

The test host also reports how many people each loaded sector has and how many slots
they take. The probe fails when a sector uses a dozen slots more than the fullest one so
far had people. A few more is normal: loading C5 takes up to four of its people away again.

What it found so far:
- The server counted for ever in the twelfth crowded sector
  (`ja2-coop-tour-2_bersld`, I13): people who were removed kept their slot. Fixed,
  see "The server froze after about a dozen sectors".
- A squad that stopped for good at H13 was too tired to go on, as in stock; see the
  resting squad under the Drassen leg. `ja2-coop-tour-7p76v1u3` names the sleepers,
  rests and goes on.
- The same run ended at G12: the battle opened on the enemy's turn and a merc got an
  interrupt, which the probe waited out instead of passing. It passes interrupts now.
- At E13 three bloodcats stood beside the soldiers (`ja2-coop-tour-xk7xsgv5`). The
  test host's seeded victory only knocked out soldiers, so the battle went on, as in
  stock. It takes every hostile now.
- `ja2-coop-tour-_1xsgbmb` ended at I13 because stock refuses to send a squad that is too
  tired. The probe puts the tired mercs to sleep first, as a player would.
- `ja2-coop-tour-r1axwkwo` won 21 battles and reached H13, I13, I8, G9, G8, F8, F9 and I6,
  so Alma and Cambria too. It ended at G5, whose map no client could show. Fixed, see "14
  sectors could not be shown".
- `ja2-coop-tour-99q8x90d` won in C7 and C8 and passed E6, which could not be shown before.
- In `ja2-coop-tour-stgp71pz` three mercs bled to death on the road after a battle that was
  won with a seeded victory. Stock does that too. The probe bandages after every win now.
- `ja2-coop-tour-8tylp2z9` went through C7, C8, E6, G5, J4, K5, I12, H13 and G12. There an
  enemy group came the other way and the next order was refused. Fixed, see "A squad could
  not leave while an enemy group came the other way".
- `ja2-coop-tour-hikdzole` reached G12, I8, I13 and D2, and ended in San Mona, which stopped
  the server. Fixed.
- `ja2-coop-tour-cm1wp62p` waited at G12 for the end of a battle into which a second group had
  come. The probe wins every wave now. `ja2-coop-tour-rk5cr0mi` did, and ended at G11, where
  the click on the map took a patient. Fixed, see "A click on the map plotted the patient's
  route".
- `ja2-coop-tour-7d9lwzaz` reached Balime and could not leave. Fixed, see "A squad that
  entered Balime could never travel on".
- `ja2-coop-tour-17ay3ces` ended in B9: a merc got an interrupt at the moment the test host
  was told to win the battle, and the host stopped. It now says that the win came too late,
  and the probe asks again in the next quiet moment.
- `ja2-coop-tour-f31dq0_o` reached C5, C6 and D5 in San Mona, won in D4 and ended at D2. One
  merc bled to death on the road, and the last one most likely arrived unconscious (the logs
  do not show that merc's health). The server could not prepare a battle for a squad in which
  nobody can stand: no player could answer it, the clock stood still, and stopping the server
  could not save. Fixed, see "A squad that reached the enemy with nobody conscious".
- `ja2-coop-tour-jsh39woo` (`--doctor`) won 12 battles and could not leave H12, where dead
  soldiers were still counted. Fixed, see "The dead kept a squad in the sector it had won".
- `ja2-coop-tour-2smfxurv` (`--doctor`) won 49 battles in 8 days and reached every stop of the
  default route up to Balime. It ended one sector before Meduna, in N6, on a mistake in the
  probe: it wanted to renew the contract of a merc who had died. The server doesn't ask that.
- `ja2-coop-tour-k34mhxy8` (`--hire 2 --doctor`) won 46 battles in 8 days, with two hired mercs in
  the squad, and reached every stop up to Balime. On the way to N5 a contract ended, and nobody
  could be let go on the road. Fixed, see "A contract that ended on the road stopped the campaign".
- `ja2-coop-tour-pp4ek16w` (the same options) won 18 battles and reached its eighth stop, G8, in 3.6 days.
  It ended in F8, on a scene in the minute of a battle. Fixed, see "A scene in the same minute as a battle stopped the server".
- `ja2-coop-tour-2eno2tcf` (the same options) passed San Mona, D2 and Chitzena and ended in D3 after 5.7 days:
  eight reinforcements came in the turn of the seeded victory, and the probe waited for a later turn. It wins
  them at once now.
- `ja2-coop-tour-tcoxkhnu` (the same options) could not leave G14: a merc had been shot dead while ducking, and
  had never finished dying. Fixed, see "A merc shot dead while ducking lived on at zero health".
- `ja2-coop-tour-jjwua9i9` (`--from-omerta`, the same options) **passed**: from Omerta through San Mona, the SAM
  site at D2, Chitzena, Grumm, Orta and Balime to the first streets of Meduna (C5 C6 D2 B2 A2 G1 G2 H2 H1 H3
  K4 L11 L12 N5 N4 N3) in one campaign of 6.1 days with 33 battles.
- `ja2-coop-tour-71l_c8ws` (`--hire 2 --doctor`, the default route) took D15, Alma (H13 H14 I14 I13), I8 and all of
  Cambria (G9 G8 F8 F9) and reached I6 after 3.7 days. It ended on a mistake in the probe: a scene came up while the squad slept, and
  the probe waited for the team list behind it. It skips the scene first now.
- **`ja2-coop-tour-fjb3bn6k`, the same options again, walked the whole default route in one campaign and passed**
  (2026-12-17): Drassen, D15, Alma, Cambria, I6, San Mona, D2, Chitzena, Grumm, Orta, Balime and the first streets
  of Meduna (N5 N4 N3), 28 sectors beyond Drassen in 9.0 days, with 55 battles, two contracts decided and a clean
  save at the end. The battles were won by the test host, not fought out.

Shorter routes from Omerta have passed, each with a clean checkpoint at the end: Grumm and Orta
(G1 H3 K4, `ja2-coop-tour-33f_j4tb`), Balime and Meduna (L12 N5 N4 N3, `-l9679on7`), Balime
and back (L11 L12 L11 I8, `-kldyh6kd`), and San Mona and Chitzena (C5 C6 D5 D2 B2 A2,
`-d6296p3m`; D2 B2 A2, `-s1skuc4n`). Every town has been reached by now. The default route has
not been walked to its end in one campaign: the four starters wear out on the way.

## Strategic map S1: stock's map and route plotting on the client (client)

On the map, the co-op client used to show only a text screen, with travel
ordered by arrow keys and Enter. It now draws the stock strategic map on the
right, where stock puts it, and orders travel the stock way, with the mouse.
The status text keeps to the column left of the map and wraps there: at
640x480, 800x600 and 1024x768 that column is only about 235 px wide, and its
lines used to be cut off mid-sentence, along with their Enter and Esc hints.

What the client draws, from the replicated groups only (the client still never
loads the campaign or runs the native map screen):
- Stock's map picture, frame, sector labels and hover highlight, loaded with
  stock's file names for each screen resolution (`b_map*.pcx`, `MBS*.sti`,
  `mapcursr.sti`, `boxes*.sti`, `merc_between_sector_icons_*.sti`).
- One small yellow box per merc in each squad's sector (stock's
  `DrawMapBoxIcon` layout), and the between-sectors arrow for squads on the
  move.
- Stock's route arrows (`TracePathRoute`) for squads on the move and for the
  route being plotted. Routes come from stock's UI-free path search
  (`QueryStrategicPathWithoutUi`), the one the server's travel order uses. On
  the client it runs for a squad without members, so the drawn route is an
  estimate: the server plans with the real squad, whose encumbrance (above
  100%) and travel traits scale the non-town edges but not the town ones, so
  for a heavily loaded squad the server can pick a different route. The
  client loads the static sector-edge costs (`TableData` movement costs) for
  it, as a new campaign does.
- Everything goes into the frame buffer. The client never touches the save
  buffer its tactical view restores from.

Plotting (`Ja2/FullEngineCoopClientMapPlot.h`, pure and unit-tested), as in
stock's map screen:
1. A left click on a sector with a squad that can travel starts its plot. The
   squad must be on the surface, standing, on foot, and without a route.
2. While plotting, the route to the sector under the mouse is drawn, with
   stock's foot cursor.
3. A left click on another sector plots the route there and asks for a second
   click (stock's checkmark cursor over that sector, and a prompt; since S3
   the prompt is stock's popup box in the map). A click on a different sector
   moves the destination instead.
4. A second left click on the destination sends the campaign's existing
   travel order. The server plans and applies the route, as before.
5. A right click or Esc cancels. The plot also ends when the squad starts
   moving, leaves its sector, gets a route from the other player, or when the
   map stops taking orders (an arrival decision, a Meanwhile scene, a battle
   or map notice, a surrender offer, the finished campaign, a pending
   campaign request).
6. The plot and the text screen's keyboard prompts never run together, as in
   stock, where plotting closes the open menus: starting or moving a plot
   cancels any armed keyboard prompt (travel, enter, assign, contracts,
   dismiss, time lead), arming one cancels the plot, and Esc cancels both.

Differences from stock, for later slices:
- Stock adds waypoints when you click further sectors. This slice moves the
  destination instead, because the travel order takes one destination.
- Stock picks the squad from the team list. Here it is the first squad that
  can travel in the clicked sector. The team list, the time buttons and the
  move box are still the text screen and its keys, which keep working.
- No route times (stock's ETA box) yet.

Tests: plot state machine and route-index checks in
`full_engine_coop_client_campaign_action_input_tests`; cursor checks in
`full_engine_coop_client_cursor_policy_tests`; ratchet rules (the plot sends
only on the second click; the map draws from replicated state into the frame
buffer, with no native map screen, route or save); the probe's helper tests.
The test client's `MAP x y` verb reports whether the map is shown, the plot's
state, a sector's centre on the screen, the cursor, the route the plot asks
for, and what the renderer last drew (how many frames drew the map, and the
plot's route as drawn). CLICK now also works on the map, which the client
draws in its INIT shell. Word-wrap and prompt-exclusivity checks are in the
same unit test.

Installed evidence (`full_engine_coop_installed_map_travel.py`):
- Both clients drew the map after the starter victory at A9 (1366x768
  layout: A9's centre at (848, 62), D13's at (1020, 167)); the renderer's
  frame count shows it was drawn, not only enabled.
- A click on A9 started the plot for the squad (group 30:31). Hovering B10
  drew the route there under stock's foot cursor (the renderer's drawn route
  must equal the route the plot asks for); a right click cancelled.
- After a new start, a click on D13 plotted A9, A10, B10, B11, B12, B13, C13,
  D13 with stock's checkmark over D13 and the prompt under the map. Nothing
  went to the server on that click.
- The second click sent the travel order. The server applied it (Travel, group
  30:31, destination D13), and the squad left for A10: the route's first step.
  The plot ended, the drawn route went away and the cursor went back to the
  arrow (all three asserted).
- Both clients and the server stopped cleanly.
- A screenshot of that moment (the probe's `--screenshot`, through the test
  client's new `SCREENSHOT` verb, which calls the engine's own `PrintScreen`)
  shows the stock map, frame and labels, the squad's four boxes at A9, and
  stock's orange route arrows ending in its red X at D13. The status text sits
  in the column left of the map. The frame's filter buttons under the map are
  empty slots for now.
- Negative control (`--no-confirm-click`): the same plot without the second
  click fails with "no travel order reached the server after the plot".
- The same run with the clients at 1024x768 (`--client-resolution 5`) passes
  too. Its screenshot shows every status line wrapped inside the 235 px
  column, including "Arrow keys + Enter: order travel   E: enter this sector
  O: assign   C: contracts", and the prompt under the map in full.

## Strategic map S3: stock's bottom panel, clock and time controls (client)

Under the map the co-op client now draws stock's map-screen bottom panel, and
time is worked there the stock way. Before, time had its own keys (P, 1, 2,
3) and the clock was a line of text.

What the panel shows (`Ja2/FullEngineCoopClientMapPanel.cpp`), from the
replicated status and economy only; the client still never runs the native
map screen, its clock or its compression functions:
- Stock's panel picture for the screen resolution (`map_screen_bottom*.sti`)
  at stock's place (`InitMapScreenInterfaceBottomCoords`; its layout structs
  moved into `Map Screen Interface Bottom.h` so the client can read them).
- The clock, "Day N, HH:MM", from the server's world time, in stock's clock
  box and colours, with the day label stock's clock writes whenever time
  moves (`GameClockDay`; Italian differs from the plain "Day" word).
- Stock's two arrows (`map_screen_bottom_arrows.sti`, grayed, normal and
  pressed frames) with the speed text between them ("Paused", "5 min",
  "30 min", "60 min"; the paused text flashes white and green every 500 ms,
  as in stock).
- The balance under stock's "Current Balance" title. Income and expenses are
  not replicated, so their boxes stay empty.

Time controls (`Ja2/FullEngineCoopClientMapTime.h`, pure and unit-tested),
as stock's map screen:
- '>' starts stopped time at 5 minutes per second and otherwise steps 5, 30,
  60; it is grayed at 60 while time runs.
- '<' steps 60, 30, 5 and then stops time; it is grayed while time is stopped.
- A click on the speed text, or Space, stops running time and resumes stopped
  time at the kept speed. Stock keeps the speed when it stops; the server's
  pause forgets it, so the client remembers the last running speed it saw (a
  server stop that kept the level resumes there). A tactical visit forgets
  it, as in stock (tactical runs at X1 and the map entry stops it at X0), so
  after a battle time resumes at 5 minutes. The client notes this in every
  frame, the tactical view's included.
- '+' / '=' and '-' / '_' are '>' and '<'.
- An arrow or the speed text presses on button-down and acts on release over
  the same control, as stock's buttons.
- While a route is being plotted, a time control only cancels the plot
  (stock's `CommonTimeCompressionChecks`).
The co-op request is absolute (pause, 5, 30 or 60), so the client works out
the request from the latest replicated status; if that status is old the
server answers Stale and nothing changes. Only the ready time leader's
controls work. They are grayed, as stock grays them when time may not run,
whenever the server would refuse the request (an arrival decision, a
Meanwhile scene, contracts due, a notice, a surrender offer, the finished
campaign, or a native pause lock such as a merc's quote on the map, which
stock's `AllowedToTimeCompress` refuses too), while a campaign request is in
flight, while a keyboard prompt or
the hire screen is open, and while plotting. The other player sees the same
clock and speed with both arrows grayed. P, 1, 2 and 3 still work as before
(probes use them); the status column now names the stock controls instead.

Also:
- The prompt for the confirming click (S1) moved from under the map, where
  the panel now sits, to stock's map message: a merc popup box on a shaded
  backing (`RenderUIMessage`), centred in the map, 100 px below the middle
  for a destination in rows A-G and 100 px above it otherwise
  (`StartConfirmMapMoveMode`, `BeginMapUIMessage`). As in stock it keeps the
  place it appeared at, each new destination restarts it, and it goes after
  1000 ms plus 50 ms per character (`MonitorMapUIMessage`) while the route
  keeps waiting for its click under the checkmark.
- The status column stops above the panel.

Differences from stock, for later slices:
- No radar picture, and no laptop, tactical or options buttons. (The
  message list came in S3d, below.)
- No right click on '>' ("run 60 minutes until the next hour"): there is no
  co-op request for it.
- No income or expenses.

Tests: `MapTime` in `full_engine_coop_client_campaign_action_input_tests`
(stock's steps, enable rules, the kept speed, the allow rule against every
server refusal); ratchet rules (the policy's steps and refusals; the panel
draws stock's pictures into the frame buffer and uses no native panel,
clock, compression or save-buffer code; the Screen sends through the
existing time request, the plot taking a press first); the probe's helper
tests. The test client's `MAP` reply now carries what the panel and the
prompt last drew (clock, speed and balance texts, arrow frames, the
controls' rectangles), and a new `MAP_KEY` verb presses Space, + or -.

Installed evidence (`full_engine_coop_installed_map_time.py`):
- After the starter victory at A9 both clients drew the panel with the
  server's clock ("Day 1, 07:00") and balance ("$19,140"), time stopped
  ("Paused"). The time leader's '>' was working and '<' grayed; the other
  player's arrows were both grayed.
- The other player's click on '>' sent nothing: no time request, the time
  control revision unchanged, time still stopped.
- After every step both panels showed the new speed text, the leader's
  arrows working as stock enables them and the other player's grayed; at the
  end both clocks showed the stopped time.
- The leader's '>' ran time at 5 minutes per second ("5 min"), a second '>'
  at 30 ("30 min", shown on the other player's panel too).
- A click on the speed text stopped time; Space resumed it at the kept 30.
- '-' stepped back to 5; '<' at 5 stopped time. Each step was checked on the
  server's status, agreed by both clients. Both clocks stopped at
  "Day 1, 07:50".
- A screenshot at 30 minutes per second shows the panel under the map with
  "Current Balance $19,140", "30 min" between the arrows and "Day 1, 07:13".
- Negative control (`--miss-arrow`): the same first click 3 px beside '>',
  on the panel, fails with "no time request reached the server".
- The S1 travel probe now also checks the moved prompt: none while the route
  follows the mouse; while confirming D13 it is shown at (694, 367), below
  the map's middle (y 324) as stock places it for rows A-G; it went after
  6.2 s (stock's 1000 + 50 ms per character) with the route still waiting
  under the checkmark, and the second click then sent the order. Its helper
  tests cover both sides of the placement rule. In the screenshot a
  text-free patch inside the box measures 47% of its brightness without the
  shading (stock's shade is 48%); the map beside it is unchanged.

## Strategic map S3d: stock's message list in the map panel (client)

The empty area on the left of the map's bottom panel now holds stock's map
message list, drawn from the message history the server already replicates
(10.6). The client still never runs the native list, its index or its
scroll functions; scrolling it is each player's own view and sends nothing.

What it shows (`Ja2/FullEngineCoopClientMapPanel.cpp`), as stock's
`DisplayStringsInMapScreenMessageList`:
- The messages, oldest at the top and newest at the bottom, in stock's font
  (`TINYFONT1`), colours, place and clip; 9 rows in English, 6 in Chinese
  (`MAX_MESSAGES_ON_MAP_BOTTOM`).
- Each message wrapped at spaces, as stock's `MapScreenMessage` wraps a
  message before listing it, at the width a row shows in. The rows are
  rebuilt only when the history or the width changes.
- Stock's up and down arrows (`map_screen_bottom_arrows.sti`: grayed, normal
  and pressed frames) and the slider on its bar where stock's
  `DisplayScrollBarSlider` puts it; no slider while every row fits.

How it works (`Ja2/FullEngineCoopClientMapMessages.h`, pure and
unit-tested), as stock's:
- A new message moves the list to its end (`MoveToEndOfMapScreenMessageList`
  runs for every message); otherwise the list stays where the player left
  it. A new session starts over.
- An arrow scrolls a line when released over it, a page with the right
  button; held, it scrolls again every 100 ms (`MESSAGE_BTN_SCROLL_TIME`),
  the first held step at once. An arrow is grayed at its end of the list and
  then does nothing.
- A press or hold on the slider bar jumps: within half a slider of its top
  or foot to the list's ends, elsewhere to the row whose slider sits centred
  there (stock's formula, halves rounded up).
- The mouse wheel over the list or its bar scrolls a line
  (`PollWheelInMapView`), reversed by the invert-wheel option.
- Home and End jump to the ends; Shift+PgUp and Shift+PgDn scroll a page.

Also:
- The panel now takes its own right clicks. Before, a right click anywhere
  on it cancelled a route being plotted; stock cancels a plot only on a
  right click over the map.

Differences from stock, for later slices:
- Stock's Up and Down arrow keys also scroll the list a line; in co-op they
  still order travel until the text keys retire.
- The client's history keeps the last 32 messages (stock keeps 256 rows).
- Rows wrap at the width they show in: stock's `MAP_LINE_WIDTH` (685) in the
  wide layout, and 20 px less than stock's (the interface width less 350)
  in the others. There stock's rows start 20 px into the list but wrap at
  its whole width, so stock cuts off the end of a full row at the list's
  clip (measured in a 640x480 screenshot before this change: the text
  stopped at the clip, x 309, mid-letter).

Tests: `MapMessages` in `full_engine_coop_client_campaign_action_input_tests`
(the end on each new message, the arrows' stops and enable rules, pages,
Home and End, the bar's formula at its top, foot and middle, a new session);
ratchet rules (the list's stock rules and formulas; the panel draws stock's
list, arrows and slider from its view; the Screen wraps at stock's width and
works the wheel, arrows and keys the stock ways; neither uses the native
list, its index or its scroll functions); the probe's helper tests. The test
client's `MAP` reply now carries the list: its lines and rows, its top row,
the rows drawn, the arrows' frames, the slider's place and the list's
rectangles. `WHEEL` works on the map, `MAP_KEY` takes HOME, END, SHIFT_PGUP
and SHIFT_PGDN, and a new `MAP_HOLD` verb holds a button for repeat events.
A fixture trigger (`messages-trigger.txt`) prints a long line and N short
ones through stock's `ScreenMsg`, one every 150 ms, since the replicated log
carries only the newest 8 lines per update.

Installed evidence (`full_engine_coop_installed_map_messages.py`, 1366x768,
where the 1024 px panel's rows show in 674 px):
- After the starter victory, with both players readmitted after its
  checkpoint, both lists ended on "Co-op test line 12 of 12": 9 of 22 rows
  shown (20 messages), up arrow working, down arrow grayed, the slider at the
  foot of its bar (y 726).
- The long line showed in 2 rows that join back into the message; the
  battle's CTRL+X hint wrapped too. Every drawn row fit the list (the
  widest 594 px).
- One player then scrolled, each step drawn with stock's arrow frames and
  slider place:
  - the up arrow: a line (row 13 to 12); its right click: a page (to 3);
  - the down arrow held for 3 repeat events: 2 rows, one at once and one on
    release;
  - the bar's top, foot and middle: rows 0, 13 and 7 (slider at 678, 726
    and 703; the up or down arrow grayed at the ends);
  - the wheel over the list: up a line, then back;
  - Home 0, Shift+PgDn 9, End 13, Shift+PgUp 4.
- The other player's list stayed at its end throughout.
- A screenshot a page up shows the rows in stock's font and colours (the
  arrivals in white, the test lines in yellow) and the slider beside the
  bar.
- Negative control (`--miss-arrow`): the same first click 3 px beside the
  up arrow, on the panel, fails with the list still at its end (row 13).
- At 640x480 (`--client-resolution 0`) the rows show in 290 px: 26 rows,
  the long line in 5, the widest 284 px; every step passed the same way
  (the bar's top, foot and middle gave rows 0, 17 and 9). In its screenshot
  the rightmost text pixel is at x 302, inside the clip (309).

## Strategic map S2a: stock's team list beside the map (protocol + server + client)

Stock's team list now sits beside the client's map: a row per merc with
stock's columns, colours and pictures. The client still never runs the native
list, its globals or its sort; the list is each player's own view over a new
replicated team, and working it sends nothing to the server (except the
route plot it can start, which goes out as before).

What the server sends: `coop.campaign.team` (`Multiplayer/CoopCampaignTeam.h`,
see `MULTIPLAYER_ARCHITECTURE.md`), a record per merc with what stock's list
shows and sorts by, captured read-only (`Ja2/DedicatedCoopCampaignTeam.cpp`)
and sent on change only. It is display only: nothing waits on it.

What it shows (`Ja2/FullEngineCoopClientMapTeamPanel.cpp`), as stock's
`DisplayCharacterList` and its helpers:
- Stock's list picture for the resolution (`newgoldpiece3*.sti`) and its six
  sort buttons (`MLG_GOLDPIECEBUTTONS`).
- Name, assignment, sleep, location, destination and time left, from stock's
  text tables (a vehicle's row named after its type, cut to a soldier's 9
  letters as stock names the vehicle's soldier; squad names, vehicles,
  "Wrecked", a facility's asterisk,
  POWs and mini events as "??", spies' levels, brackets between sectors,
  "N/A", days and hours), centred in stock's cells in `BLOCKFONT2`.
- Stock's colours: the hovered row white, the dead grey, the rows getting a
  route plotted light blue, the selected sector's mercs yellow (dark yellow
  for those not on a squad or in a vehicle), the rest stock's colour 5. The
  time left in green for 3 days or more, else red, flashing white in the
  last 4 hours; a finished assignment flashing red.
- The training bar under a training assignment, the sleep icon, the
  selected arrows, and the destination glow box walking through stock's
  reds every 70 ms.
- The rows stock shows at each resolution (22 at 640x480, 34 at 800x600, 51
  from 1024x768, 57 in the 1280x720 layout); the list scrolls to keep the
  selected merc shown.

How it works (`Ja2/FullEngineCoopClientMapTeam.h`, pure and unit-tested):
- The order changes only when stock's does: when who is on the team changes
  or the map opens, the list is rebuilt (slot order, then the current sort,
  never reversed); a sort button sorts it. Each sort re-selects the
  selected merc, which scrolls the list back to him, as stock's
  `ChangeSelectedInfoChar` does after its sort. The same button again flips the
  order, another keeps it; Alt with the name button sorts by soldier id.
  Stock's exchange sort runs as in stock, ties included.
- A click on a name or location selects the merc and, unless he is dead,
  a POW, on a mini event or with rebel command, his sector; a click on
  another column selects the merc. A click on the destination starts the route plot for
  his squad; a right click there ends the plot. Each click but the plot's
  start ends a plot first, as stock's do. The keyboard's squad and merc
  follow the selection.
- A click on a map sector selects it: stock's yellow box, which flashes
  white under the mouse every 300 ms and hides while a route is plotted.
  The map opens on the sector stock's map screen entry picks: the default
  arrival sector with nobody hired, else the loaded sector (the client: the
  sector its tactical view showed last, since the server unloads it before
  the map opens), else the selection stays (the default arrival sector when
  there is none).
- A plot started on the map selects the squad's first merc in the list and
  glows his destination, as stock's squad move box does when it closes.

Also:
- The status text moves into stock's character panel box: above the list
  at 640x480 to 1366x768, beside it (with the empty inventory box below) in
  the 1280x720 layout. It drops what the map now shows (the title, the
  clock, the balance, the time keys' hint, the selected group) and keeps
  prompts, results and errors. The leader line and the held-time note come
  last, so in the 106 px box the arrival's lines and key prompts always
  show and those two drop off first (found in review: before, at 640x480 to
  1366x768 they pushed an arrival's E/R and Y/N prompts out of the box).
- The test client's `CLICK` takes an optional `ALT`.

Differences from stock, for later slices:
- The assignment, sleep and contract columns only select the merc; their
  menus come later (S2b, below, brings the sleep and contract columns). A right click on a name only selects (stock also opens
  the inventory outside the 1280x720 layout); stock's right click selects
  the sector only for rebel command, and that quirk is kept.
- A right click on the destination ends only the local plot; stock also
  cancels the squad's route, which the server does not offer yet.
- The selection is kept by merc, where stock keeps a row number. Several
  mercs can be selected since 2026-12-26 ("The character panel, several mercs
  and the levels of the map").
- Once the list scrolls (more mercs than rows), stock mixes shown rows and
  list rows in its highlights; the client uses list rows.
- The levels below the ground are drawn since 2026-12-26 (same section).
- The flashes and the glow run on the client's own millisecond clock.

Tests: `MapTeam` in `full_engine_coop_client_campaign_action_input_tests`
(rebuilds, stock's sort with its ties, every key and colour, the time-left
cases, the glow walk, the flashes, the selection and scroll rules, plotted
rows and arrows, the map's sector flash); `coop_campaign_team_tests` (the
wire format); ratchet rules (the list's order and sort rules; the panel
draws stock's pictures from its view; the Screen works the list through the
model; none uses the native list or its globals; the client registers the
new channel; hiring re-sends the team); the probe's helper tests. The test
client's `MAP` reply now carries the list: its order and selection, the
replicated team, the rows drawn and where the cells, buttons and status box
are, and the map's selected sector.

Installed evidence (`full_engine_coop_installed_map_team.py`):
- After the starter victory both clients listed the 4 mercs in stock's
  rebuilt order (Bull, Gary, Kaboom, Vinny), each "Squad 1", "A9", "7D" in
  green, in yellow for the selected sector A9, the first merc selected.
- One player then worked the list:
  - the mouse over row 1 lit it white;
  - a click on A10 moved the yellow box there, every row in colour 5;
  - a click on Vinny's name selected him and A9;
  - the name button kept name order, again reversed it, and with Alt sorted
    by soldier id (slots 3, 2, 1, 0), Vinny selected throughout;
  - a click on his destination plotted his squad's route: all 4 rows light
    blue with arrows and the glow, the map's box hidden; a right click
    ended the plot.
- The other player's list kept its own order and selection.
- The same steps passed at 1366x768 (the 1024 layout centred: list at
  171,106 262x540, status box 171,0 262x106), 1280x720 (list at 0,0 254x600,
  status box 254,0 262x596) and 640x480 (list at 0,106 262x254, status box
  0,0 262x106). The screenshots show stock's list with the plotted squad in
  light blue, the hovered row in white, the arrows and the glow box.
- Negative control (`--miss-row`): the name click on the first empty row
  fails with the selected sector still A10.
- After the review fixes, the Omerta to Drassen leg
  (`full_engine_coop_installed_drassen_leg.py --client-resolution 0
  --decision-screenshot`, new evidence-only options) passed at 640x480 with
  4 battles on the way. Its screenshot of the first decision (B11) shows,
  in the 106 px box above the list: the last time request's result, the
  battle line and its detail, "E: enter battle with native spread
  deployment", "R: choose retreat", then the leader line; the held-time
  note no longer fit and was dropped. The list beside it showed the squad
  at B11 bound for D13.

## Strategic map S2b: stock's contract menu and the sleep column (protocol + server + client)

The team list's contract column now opens stock's contract menu, and its
sleep column puts a merc to sleep or wakes him, as stock's do. The
contract keys (`C`, Tab, Up/Down, Enter, Enter again to dismiss) are gone.
Every choice is a campaign action the server checks again, as before:
`ExtendContract` (kind 15), `DismissMerc` (16) and `SetAssignment` (14) with
the rest and wake codes.

What the server sends: the team record (`coop.campaign.team`) grows from 32
to 48 bytes (12,512 bytes at most) with what the menu needs: whether the merc
is an AIM merc, whether a vehicle carries passengers, and an AIM merc's three
prices (stock's `sSalary`, `uiWeeklySalary` and `uiBiWeeklySalary`; zero for
anyone else). The protocol version stays; the decoder rejects unknown flag
bits, nonzero spare bytes, prices on a non-AIM merc and passengers without a
vehicle.

The menu (`Ja2/FullEngineCoopClientMapContract.h`, pure and unit-tested; drawn
by `Ja2/FullEngineCoopClientMapContractPanel.cpp`), as stock's
`TeamListContractRegionBtnCallBack`, `CreateContractBox` and
`ContractMenuBtnCallback`:
- A left click in a merc's contract column selects him, ends a route plot and
  opens the menu 15 pixels right of the mouse, unless he is in transit, a POW
  or a vehicle carrying passengers (`CanExtendContractForCharSlot`). A right
  click there only ends a plot.
- Stock's popup box with stock's lines, font and colours: the title in yellow,
  a blank line, a day, a week and two weeks with the merc's prices ("Offer
  One Week ( $1,950 )"), Dismiss and Cancel. The cell glows in stock's reds
  while the mouse is over it; once the menu opens the glow goes out, as in
  stock (the menu's screen mask takes the mouse from the list, and
  `HandleChangeOfHighLightedLine` clears the glow a frame later; the S2b
  commit first kept it lit).
- Stock's shading: the three offers are grey unless the merc is an AIM merc
  with at least `OKLIFE` and the shared balance covers the price (the day's
  price compared unsigned, as stock does, so in debt the day stays offered;
  the server then refuses it). The line under the mouse lights white, except
  the title and the grey lines.
- A day, a week or two weeks sends the extension and closes the menu. Cancel,
  a right click and any click off the menu close it; Esc too. A grey line
  does nothing.
- Dismiss closes the menu and asks stock's "Are you sure?"
  (`gzLateLocalizedString[48]`) in stock's basic message box, centred over
  the map, with stock's YES and NO buttons (pressed on button-down, acting on
  release over the same button). YES, Enter or `y` dismisses the merc; NO,
  Esc or `n` does not. The question takes all input while it shows.

The sleep column, as stock's `TeamListSleepRegionBtnCallBack`: a left click
selects the merc and, if his sleep can change, asks for stock's
`SetMercAsleep` (or `SetMercAwake` for a sleeper) as a `SetAssignment`. The
cell glows in stock's reds under the mouse when his sleep can change. The
server's refusal (for example a merc who is not tired) shows as the action's
result.

While the menu or its question shows, the time controls are held (stock's
`AllowedToTimeCompress`): the bottom panel's arrows, Space, + and - and the
leader's older time keys send nothing. A battle notice, a surrender offer, a
Meanwhile scene, an arrival decision, the hiring screen or leaving the
campaign close the menu and its question, as stock's
`InitPreBattleInterface` hides them; the menu and the sleep column don't
open then. A choice the client could not send (its own request still in
flight) leaves the menu or the question up, its result line saying why. A
menu or question whose box could not be drawn closes rather than take input
unseen. (All found in review: before, Space ran the clock under the menu, a
key meant for a battle notice could answer the question left behind, and a
choice made while a request was in flight was lost with the menu.)

Differences from stock, for later slices:
- The shared clock does not pause while the menu or the question shows
  (stock pauses the game). The menu closes by itself when its merc leaves the
  team or can no longer have one, so a decision can't land on someone else.
- A dead merc's menu (stock's Remove Merc) is not here, nor the menus for
  several selected mercs (no Ctrl or Shift multi-select yet).
- No salary quote when the menu opens (stock's merc remarks on a raise) and
  no life insurance on renewal (as since 3.3).
- The sleep click does not wake or sleep the merc's trainers or trainees with
  him (HAM's `HandleTraining*Synchronize`) or the other selected mercs.
- A passenger of a moving vehicle: stock lets him sleep, but the server
  refuses every assignment change between sectors (vehicles are deferred),
  so his sleep cell glows and the click comes back refused.

Tests: `MapContract` in `full_engine_coop_client_campaign_action_input_tests`
(who has the menu, stock's shading with the unsigned day and the unknown
balance, opening, highlighting, every line's click, the question's answers,
following the merc, the sleep and contract cells' glows);
`coop_campaign_team_tests` (the 48-byte record, its golden bytes and the new
rejections); ratchet rules (the menu's rules; the panel draws stock's popup
box and message box from its view; the Screen sends the choices as campaign
actions and gives the menu the mouse first; none uses the native menu, its
globals or the native contract handling; the campaign keys no longer decide
contracts); the probe's helper tests. The test client's `MAP` reply now
carries the menu (state, merc, highlight, its drawn lines, shading and where
its lines and the question's buttons are), the new record fields and the
cells' glows; its `CAMPAIGN_UI` reply drops the contract keys' fields, and
`CAMPAIGN_INPUT` key 18 (the retired `C`) is refused while key 22 is the
map's Space for the time leader.

Installed evidence (`full_engine_coop_installed_contracts.py`, now with the
mouse): after the seeded A9 victory the leader ran the clock until the four
starter contracts ended (day 9) and the clock held. Through stock's menu one
player then:
- extended the first merc due (slot 0) a week: the menu opened at 415,157
  beside the click at 400,157 with "Contract Options:", a blank line,
  "Offer One Day ( $340 )", "Offer One Week ( $1,950 )", "Offer Two Weeks
  ( $3,700 )", "Dismiss" and "Cancel", nothing grey; the week lit under the
  mouse;
- dismissed the second merc: Dismiss, then stock's "Are you sure?" and its
  YES button;
- extended the other two a day each.
$2,810 left the shared balance, exactly the prices the menus showed for the
week and the two days, and the dismissed merc left both rosters. Each
choice proves what is still unproven (the week, then a dismissal, then a
day): when stock's `WillMercRenew` lets a merc go, the probe dismisses that
merc and offers the next one the week. The contract cell glowed under the mouse
before each click and was dark while the menu showed. A click in a merc's sleep column then put
him to sleep on both lists (`SetAssignment` rest, applied). With every
contract decided the time leader opened a merc's menu and pressed the run
key and Space: neither sent a time request (the client itself refuses them
while contracts are due, so this is checked after). Esc closed the menu and
the clock ran again. Negative controls: `--miss-line` lands the click just
below the menu, which closes it without a request, and the probe fails; a
client built without the menu's hold on the time controls sends the run
key's request under the menu (60 min/sec, applied) and the probe fails.

Since S2c the probe settles the shared balance around every decision rather
than checking one total. Each extension must move it by exactly its menu's
price; a dismissal must cost nothing. A total check failed whenever the
dismissed merc was one hired with a medical deposit, which stock refunds when
the merc leaves at full health (`CalculateMedicalDepositRefund`): a later run
dismissed Kaboom after stock's `WillMercRenew` refused a week, and the refund
read as a missing charge. The evidence now records what was paid and what came
back.

## Strategic map S2c: stock's assignment menu (protocol + server + client)

The team list's assignment column now opens stock's assignment menu, as
stock's `TeamListAssignmentRegionBtnCallBack` does. The menu covers Doctor,
Patient, Repair > Items and Train > Practice > a stat. Every order is a
`SetAssignment` campaign action (kind 14) that the server checks again, as
before: doctor 2, patient 3, repair 4, train self 5 with stock's stat + 1.
The `O` key's assignment mode stays until S2d brings the squad and militia
boxes.

What the server sends: the team record (`coop.campaign.team`) keeps its 48
bytes. Spare bytes now carry what stock shades the menu's lines by, from the
server's own stock checks on each merc:
- whether the merc is an escorted civilian (stock's EPC box);
- an 8-bit menu mask: `CanCharacterOnDuty`, `CanCharacterDoctor`,
  `CanCharacterDoctorButDoesntHaveMedKit`, `CanCharacterPatient`,
  `CanCharacterRepair`, `CanCharacterRepairButDoesntHaveARepairkit`, items to
  repair in any pass (`DoesCharacterHaveAnyItemsToRepair` at its final pass),
  `CanCharacterPractise`;
- a 9-bit mask of the stats `CanCharacterTrainStat` lets the merc practise.

Both masks are zero for a vehicle, the dead and POWs. The protocol version
stays; the decoder rejects unknown bits and menu bits on a vehicle or the
dead. The three doctor and repair checks are now exported from
`Strategic/Assignments.cpp`, unchanged.

Stock runs these checks only while its menu shows, but the server captures
the team record at least twice a server frame, and stock's repair checks
look through every sector-mate's pockets. Checking every merc on every
capture would cost a square of the team each time. So a capture checks a
merc new to the team at once and two others in turn; the rest keep their
last values. A line may lag a change by a few frames, and the server checks
every order again.

The menu (`Ja2/FullEngineCoopClientMapAssign.h`, pure and unit-tested; drawn
by `Ja2/FullEngineCoopClientMapAssignPanel.cpp`):
- **Opening.** A left click in a merc's assignment column selects the merc,
  ends a route plot and opens stock's box beside the list at the merc's row
  (`POP_UP_BOX_X`, `giBoxY`):
  - the main box;
  - an escorted civilian's EPC box;
  - for the dead and POWs, the Remove Merc box;
  - for a living merc between sectors, stock's OK box "You can't reassign
    mercs who are on the move" instead;
  - for a vehicle, nothing.

  A right click there only selects. The cell glows in stock's reds under the
  mouse (`HighLightAssignLine`) for any merc but a vehicle; once the menu
  opens the glow goes out, as with the contract menu.
- **Drawing.** Stock's popup boxes with stock's centred lines, font and
  colours (`CreateAssignmentsBox`, `CreateEPCBox`,
  `CreateMercRemoveAssignBox`, `CreateTrainingBox`, `CreateAttributeBox`). The
  On Duty line names a merc's squad ("On Duty(1)"); with XML squad names it
  names the merc's own squad (stock names squad 1 for everyone there). The
  submenus open where stock's `DetermineBoxPositions` puts them:
  - the training box right of the main box, level with the Train line;
  - the attribute box right of the training box;
  - the repair box level with the Repair line.

  A submenu's parent line stays lit while it shows.
- **Shading** (stock's `HandleShadingOfLines*`, over the server's checks):
  - Doctor and Repair are green when the merc can, yellow when only the kit
    is missing, else grey.
  - Patient and Train (Practice) are green or grey.
  - Each stat is green when it can be practised; Items when something can be
    repaired.
  - Lines the client cannot assign yet are grey: On Duty and Militia (S2d),
    and the rest of 1.13's lines (Disease, Vehicle, Radio Scan, Snitch,
    Get Item, Fortify, Intel, Administer, Explore, Facility; the training
    box's Train workers, Trainer and Student; the EPC box's On Duty and
    Vehicle; Remove Merc). Unescort came later (see "People the squad escorts").

  The line under the mouse lights white unless it is grey.
- **Clicks** (stock's `AssignmentMenuBtnCallback`, `TrainingMenuBtnCallback`,
  `AttributesMenuBtnCallback`, `RepairMenuBtnCallback` and the screen mask's
  `AssignmentScreenMaskBtnCallback`):
  - Doctor and Patient send their order and close the menu.
  - Train opens the training box, Practice the attribute box; a stat sends
    the self-training order and closes everything.
  - Repair opens the repair box on the surface (underground nothing), whose
    Items sends the repair order.
  - A yellow Doctor or Repair line shows stock's OK box ("Kaboom doesn't have
    a medical kit.", `zMarksMapScreenText[19]` and `[18]`) and the menu
    stays.
  - A grey line does nothing. The main box ignores clicks while a submenu
    shows.
  - Each box's Cancel closes that box (the main box's, everything).
  - A right click on the main box closes its submenus; on the training box,
    the attribute box.
  - Any click on the training box while the attribute box shows only closes
    the attribute box.
  - A click off the boxes closes them all, and so does Esc.
- **The OK box.** DoMapMessageBox's box with stock's OK button, centred over
  the map, takes all input while it shows. OK, Enter, Esc, `n` or `o` close
  it, as in stock's message box screen.

As with the contract menu:
- The menu keeps to its merc's row. Stock works `giBoxY` out from the row
  every frame; here the list also re-sorts and grows under an open menu as
  other players hire or dismiss. The menu moves with the row and closes once
  the list no longer shows the merc, so it never sits beside another merc.
  The contract menu (S2b) used to stay where it opened; it now follows its
  row the same way.
- The menus take the mouse wheel, as stock's screen mask does: the message
  list no longer scrolls under them.
- Arming the `O` key's menu closes them, just as opening one of them ends
  the `O` key's.
- While the menu or its OK box shows, the time controls are held.
- A battle notice, a surrender offer, a Meanwhile scene, an arrival decision,
  the hiring screen or leaving the campaign close it.
- An order the client could not send leaves the menu as it was.
- A box that could not be drawn closes rather than take input unseen.

The contract menu's own drawing moved into the shared
`Ja2/FullEngineCoopClientMapBoxes.{h,cpp}` (stock's popup box and message box
for both menus), unchanged in behaviour.

Differences from stock, for later slices:
- The squad and militia boxes come in S2d. Until then On Duty and Militia are
  grey and the `O` key assigns them.
- The shared clock does not pause while the menu shows. The menu closes by
  itself when its merc leaves the team, starts moving, needs another box or
  is no longer on the list's shown rows.
- The repair box lists no vehicles, SAM site or robot (vehicles are
  deferred).
- Stock's surgery question for a trained doctor under the new trait system
  is not asked; the doctor just doctors.
- There is no multi-selection, so an order goes to one merc (stock's
  `SetAssignmentForList` gives it to every selected merc).
- The other 1.13 assignments (facilities, snitches, radio, fortify and the
  rest) stay grey.

Tests:
- `MapAssign` in `full_engine_coop_client_campaign_action_input_tests`: which
  box opens, every shade, hover and the parent lines, every click above, the
  kit messages, following the merc, and the assignment cell's glow. The
  team list test checks a merc's place among the shown rows (the menus'
  anchor).
- `coop_campaign_team_tests`: the new fields, golden bytes and rejections.
- Ratchet rules:
  - the model's rules;
  - the shared boxes draw stock's popup box and message box with the map
    menus' settings;
  - the assignment boxes are placed as `DetermineBoxPositions` places them;
  - the Screen sends the orders as campaign actions and gives the menu the
    mouse after the contract menu;
  - both menus keep to their merc's row and take the wheel;
  - the server shades the menu with stock's own checks, for new mercs at
    once and for the others in turn;
  - none of them uses the native boxes, their globals or
    `SetSoldierAssignment`.
- The probe's helper tests.

The test client's `MAP` reply now carries the menu (its boxes, merc, message,
each drawn box's lines, shading and place, the OK box's text and button), the
new record fields and the assignment cell's glow.

Installed evidence (`full_engine_coop_installed_assign_menu.py`, new; mouse
only): after the seeded A9 victory both clients returned to the map. The
four starter mercs all had the same masks: On Duty, the doctor and repairer
without a kit, items to repair, practice, every stat. On client A:
- Bull's assignment cell glowed under the mouse. A click opened stock's box at
  291,132 (the list's x + 120, Bull's row), with "On Duty(1)", "Doctor" ...
  "Cancel". Doctor and Repair were yellow, Train and Cancel green, the rest
  grey; the glow was out.
- The grey Vehicle line did not light and its click sent nothing.
- Train opened the training box at 361,212, right of the box and level with
  the Train line, which stayed lit. Practice opened the attribute box at
  448,212. Strength sent the self-training order, which was applied, and
  both lists showed Bull training.
- With the menu open again, a right click on the box closed the training box,
  Esc closed the menu, and a click just below the box closed it too, none
  with a request.
- Kaboom's yellow Doctor line showed stock's OK box, "Kaboom doesn't have a
  medical kit.", centred over the map. OK closed it and the menu stayed.
  Clicked again, the line brought the box back, and stock's `o` key closed
  it the same way.
- Under an open menu the time leader's run key and Space sent no time
  request.
- Last, client A opened the menu for the last merc on its list, and client
  B dismissed Bull, the first, through stock's contract menu. A's list
  closed up, the menu stayed open for its merc, and the box moved up with
  the merc's row, from 291,162 to 291,152 (row 3 to row 2).

The green Doctor, Patient and Repair > Items lines were not offered: no
starter merc carries a medical kit or a toolkit, and nobody was hurt. The
model's tests cover those clicks and the server checks each order again.
Negative control: `--miss-line` lands the stat click just below the
attribute box, which closes the menu without a request, and the probe fails.
The `O`-key assignment probe and the contracts probe still pass, the latter
with its balance now checked decision by decision (see S2b above).

## Strategic map S2d: stock's squad box from On Duty (protocol + server + client)

The assignment menu's On Duty line now opens stock's squad box, as stock's
`AssignmentMenuBtnCallback` does. So does the On Duty line of an escorted
civilian's EPC box. A squad the merc can join sends the `SetAssignment`
order with the squad kind (1) and the squad + 1; the server checks it again.
The militia box comes in S2e. The `O` key's assignment mode stays until S2f
retires it.

What the server sends: the team record (`coop.campaign.team`) grows:
- The header grows from 32 to 80 bytes. It now carries stock's squad size
  (`gGameOptions.ubSquadSize`), how many squads the box lists
  (`GetLastSquadListedInSquadMenu` + 1: the last squad in use and one empty
  squad after it, or all 40 with XML squad names) and each listed squad's
  headcount (`NumberOfPeopleInSquad`).
- Each member grows from 48 to 72 bytes. It now carries stock's
  `CanCharacterSquad` result for every listed squad, four bits a squad:
  - can join;
  - already in it;
  - the squad is moving;
  - the merc is moving;
  - the squad has a vehicle;
  - the squad is too far away;
  - the squad is full;
  - can't join.

The record is 18,800 bytes at most. The protocol version stays. The decoder
rejects:
- a squad size without listed squads, or the reverse;
- more than 10 mercs a squad, or more than 40 squads;
- unknown results;
- results for squads the box does not list;
- results for a vehicle or the dead.

`GetLastSquadListedInSquadMenu` is now exported from
`Strategic/Assignments.cpp`, unchanged. `CanCharacterSquad` only reads the
merc and the squads, so the server checks every merc on every capture. The
squad results are always current, unlike the menu checks S2c spreads over
captures.

A squad size outside stock's squads (0 or above 10, from a bad `SQUAD_SIZE`
in the ini, which the co-op hiring path refuses too) lists no squads. The
rest of the record stays valid, so a bad setting greys On Duty instead of
taking the whole team list away.

The squad box (`Ja2/FullEngineCoopClientMapAssign.h`; drawn by the shared
popup box):
- **Drawing.** Stock's `CreateSquadBox`. A line per listed squad, "Squad  1
  ( 3/6 )" (the squad's headcount of stock's squad size; with XML squad names
  the squad's own name), then Cancel. The lines are flush left, the only box
  of the menu stock does not centre. The box opens right of the main or EPC
  box, level with its top (On Duty is its first line), as
  `DetermineBoxPositions` places it; On Duty stays lit while it shows.
- **Shading** (stock's `HandleShadingOfLinesForSquadMenu`): a squad the merc
  can join is green, one stock gives no reason for is grey, the rest are
  yellow (the merc's own squad among them). Cancel is green. On Duty itself
  is green when `CanCharacterOnDuty` allows it and the server listed squads,
  else grey.
- **Hover.** The line under the mouse lights white unless it is grey.
- **Clicks** (stock's `SquadMenuBtnCallback`, which does not look at the
  shading, so grey lines act too):
  - a squad the merc can join sends the order and closes the menu;
  - the merc's own squad closes the menu without an order;
  - any other squad shows stock's OK box saying why, with the merc's name
    and the squad's ("Bull could not join Squad 2 as it is already full",
    `pMapErrorString[19]`, `[20]`, `[36]`, `[37]` and `[38]`); OK leaves
    the squad box open;
  - Cancel closes the squad box;
  - a right click on the squad box does nothing; on the main box it closes
    the squad box;
  - the main box ignores clicks while the squad box shows.

The server's squad orders, the squad box's squad and the `O` key's "any
squad" alike, now follow `SquadMenuBtnCallback` more closely. They record
the merc's previous assignment and set a vehicle passenger's exit insertion
data. They also clear the merc's desired squad and merge allowance, so a
later arrival does not move the merc back. Two cases are refused until their
features come (`DedicatedCoopSquadChangeDeferred`):
- a merc leaving the helicopter over a hostile sector (stock starts everyone
  aboard's battle);
- a spy leaving cover (stock checks whether the spy now meets the enemy).

The server sends these mercs' joinable squads as squads they can't join, so
the box shows them grey and a click brings stock's "can't join" box
(`pMapErrorString[38]`) instead of an order the server then refuses.

The shared popup boxes now take up to 64 lines (stock's popup box takes 128),
with 64-bit shading masks, so a squad box listing all 40 squads fits.

Differences from stock, for later slices:
- There is no multi-selection, so an order goes to one merc (stock's
  `SetAssignmentForList` gives it to every selected merc).
- The helicopter over a hostile sector and spies can't change squads, as
  above.

Tests:
- `MapAssignSquads` in `full_engine_coop_client_campaign_action_input_tests`:
  - On Duty's shading in the main and EPC boxes;
  - the box's lines;
  - every result's shade;
  - hover;
  - every click above, every message with the squad it names, and the EPC
    box's On Duty.
- `MapAssignSquads` also checks On Duty is grey when the server listed no
  squads.
- `coop_campaign_team_tests`: the new layout's golden bytes, every new
  rejection (squad data and headcounts on an unavailable team each on their
  own) and the ledger's new revisions.
- Ratchet rules:
  - the server sends stock's squad checks;
  - the model opens, shades and answers as stock's squad box;
  - the Screen draws stock's squad lines and boxes;
  - the server's order follows `SquadMenuBtnCallback` and refuses the
    helicopter and spies;
  - the moved pins of S2c (the 64-bit masks, the flush-left squad box, the
    message switch).
- The probe's helper tests: the squads the box lists and their shading, and
  On Duty's shading with and without listed squads. The probe's grey-line
  hover checks (S2c's and the new one) now count frames from after the mouse
  moved, so they test frames drawn with the mouse on the line.

The test client's `MAP` reply now carries the squad size, the listed squads'
headcounts, each merc's squad results and the squad a message names.

Installed evidence (`full_engine_coop_installed_assign_menu.py`, a new step
before the row-follow step; mouse only). By then Bull was practising
strength; Kaboom, Vinny and Gary were on squad 1; squads 1 and 2 were listed
at stock's size 6. On client A:
- Gary's On Duty line was green. A click opened the squad box at 361,142,
  right of the main box (291 + 70) and level with its top. Its lines were
  "Squad  1 ( 3/6 )", "Squad  2 ( 0/6 )" and "Cancel", flush left. Squad 1,
  Gary's own, was yellow; squad 2 green. Clicking squad 1 closed the menu
  without a request.
- Bull's squad box at 361,132 showed both squads green. Clicking squad 2, the
  empty one, sent the order (`[1, 2]`), which was applied. Both lists showed
  Bull on squad 2, squad 2's headcount became 1 and the box now listed three
  squads, as stock's does once a squad is in use.

No squad was refused in this setup (no squad was full, moving or far away),
so the OK box path is covered by the model's tests only. The `O`-key
assignment probe still passes, its "back onto a squad" order now through the
same steps as the squad box's. Negative controls: with On Duty no longer
opening the squad box, `MapAssignSquads` fails; the probe's `--miss-line`
control still fails it at the attribute box, before this step.

## Strategic map S2e: stock's militia box from the Militia line (protocol + server + client)

The assignment menu's Militia line now opens stock's militia box, as stock's
`AssignmentMenuBtnCallback` does. Its Train line sends the `SetAssignment`
order with the militia kind (6) once the player has agreed to the sector's
fee; the server checks it again. The `O` key's assignment mode stays until
S2f retires it.

What the server sends: the team record's members use their last spare bytes,
so a member stays 72 bytes and the record 18,800 at most. The protocol
version stays. Each member now carries:
- two menu bits: `TrainMilitia` (stock's `CanCharacterTrainMilitia`, 256)
  and `TrainMilitiaBasic` (stock's `BasicCanCharacterTrainMilitia`, 512);
- why stock refuses the training (byte 46): enemies in the sector, no
  volunteers left, not enough resources, not enough leadership, not enough
  loyalty, the town or sector is full of militia, or the sector has its
  most trainers already;
- a number for that reason (byte 47): the town for "full", the trainers the
  sector allows for "trainers";
- the fee for the merc's sector (bytes 68-71), stock's cost with its
  regular and veteran multipliers, 0 once the sector is paid.

The decoder rejects:
- `TrainMilitia` without `TrainMilitiaBasic`;
- an unknown reason, or a fee above 2^31 - 1;
- a reason, number or fee without `TrainMilitiaBasic`;
- a number with any reason but "full" and "trainers".

Stock's `CanCharacterTrainMilitiaWithErrorReport` (`Strategic/Assignments.cpp`)
is split in two. The new `MilitiaTrainingRefusal` runs the same checks in
the same order and returns the reason, the first failing check as before,
and for "trainers" the number allowed. It builds no strings and shows no
boxes. The error report switches on that reason and shows exactly the boxes
it showed before. `BasicCanCharacterTrainMilitia` is now exported,
unchanged. The server fills the bytes above from these for every merc on
every capture. S2c's menu checks, by contrast, are worked out for a few mercs
in turn, because the repair checks search every sector-mate's pockets. The
militia checks search no pockets, and the question must quote the fee as it
stands. A cached fee could still say 0 after a paid session ended, and the
click would then be refused without a word.

The server now asks for the player's consent to the fee. The militia order's
parameter 1 means the player agreed to the fee. With parameter 0, a sector
that still costs money refuses the order with the new code `FeeNotAgreed`
before anything is charged. A paid sector takes parameter 0 or 1. The `O`
key's militia choice sends 1 without showing a fee, as it always paid at
once; S2f retires it.

The militia box (`Ja2/FullEngineCoopClientMapAssign.h`; drawn by the shared
popup box):
- **Drawing.** Stock's `CreateMilitiaBox`: "Train new militia" and "Cancel"
  (`szMilitiaText`), centred like the other boxes. The box opens right of
  the main box, level with the Militia line, as `DetermineBoxPositions`
  places it; Militia stays lit while it shows.
- **Shading** (stock's `HandleShadingOfLinesForMilitiaMenu`): Train is green
  when the merc can train now, yellow when only the basic check passes, else
  grey. Cancel is green. The Militia line itself is green when
  `CanCharacterOnDuty` allows it, stock's "very basic check".
- **Hover.** The line under the mouse lights white unless it is grey.
- **Clicks** (stock's `MilitiaMenuBtnCallback`):
  - a grey Train does nothing (stock's basic check stops it);
  - a yellow Train shows stock's box saying why, as the error report does,
    with the merc's name, the town or sector, or the trainer limit
    (`New113HAMMessage[5]`, `[6]`, `szSMilitiaResourceText[4]`, `[5]`,
    `zMarksMapScreenText[20]`, `[21]`, `gzLateLocalizedString[47]`); OK
    leaves the militia box open;
  - a green Train in a paid sector sends the order and closes the menu;
  - a green Train in an unpaid sector closes the menu and asks stock's
    question, "Training a squad of town militia will cost $N. Approve
    expenditure?" (`pMilitiaConfirmStrings[0]`, the fee, `[1]`), with YES
    and NO. YES sends the order with the player's yes; NO sends nothing.
  - if the shared balance is below the fee, the menu closes and stock's
    `pMilitiaConfirmStrings[8]` says so, with OK;
  - Cancel closes the militia box;
  - the main box ignores clicks while the militia box shows.
- **The quote holds.** The question and the "can't afford" box close once
  what they quoted no longer holds: the merc moves, goes underground or sets
  off, or the record's fee or training checks change. In stock nothing can
  change under the modal box. Here another player can move the merc, or a
  new day can raise the fee, so YES never pays a fee the player was not
  shown. Train asks again with the new fee.

The message box gains stock's YES/NO buttons for the question. The keys are
stock's: Enter or `y` answer YES, Esc or `n` answer NO. The OK box keeps
Enter, Esc, `o` and `n`.

Differences from stock, for later slices:
- Stock sets the merc to `TRAIN_TOWN` before asking and undoes it on NO. The
  co-op client sends the order only after YES, so the other player never
  sees an assignment that may still be withdrawn. The end state is the same.
- Stock's question totals the fee of every unpaid sector any selected merc
  trains in. Without multi-selection the co-op question names the merc's
  own sector's fee.
- Stock's Drill and Doctor lines (individual militia, off in the stock
  settings) are not shown.

Tests:
- `MapAssignMilitia` in `full_engine_coop_client_campaign_action_input_tests`:
  - the Militia line's shading, opening and hover;
  - the main box ignoring clicks, left button only;
  - Cancel, and a grey Train doing nothing;
  - every refusal's message with OK;
  - a green Train whose error report still refuses (stock's two checks can
    differ) showing that box too;
  - a paid sector sending parameter 0;
  - the question, NO, YES sending parameter 1;
  - a fee above the balance, and an unknown balance still asking;
  - the fee's boxes closing once the quote no longer holds (another sector,
    underground, setting off, a new fee, a sector paid meanwhile, a check
    that now refuses);
  - the box closing when the merc leaves the list.
- The `O`-key test checks its militia order sends 1.
- `coop_campaign_team_tests`: the new bytes' golden values, every new
  rejection and the ledger's new revisions.
- Ratchet rules:
  - stock's militia box order and the split error report (the reasons in
    stock's order, the boxes unchanged);
  - the server captures the militia checks, the reason and the fee for
    every merc on every capture, never from the menu cache;
  - the server refuses an unagreed fee before paying;
  - the model opens, shades and answers as stock's militia box, and closes
    the fee's boxes once their quote no longer holds;
  - the Screen draws stock's texts and the YES/NO question.
- The assignment menu probe's helper tests: the Militia line's and the
  militia box's shading. The new militia box probe's helper tests: its seed
  lines and stock's texts.

The test client's `MAP` reply now carries each merc's militia reason, number
and fee, the message's number and fee, and the message box's buttons.

The test host has a new switch, `JA2_COOP_ENTRY_MILITIA_BOX=1`, on top of
the Drassen seed. It takes all leadership from the squad's second merc, then
sends the leader's training order once with parameter 0 and logs the result
and what was charged.

Installed evidence, mouse only:
- `full_engine_coop_installed_assign_menu.py`, a new step before the
  row-follow step. Omerta has no militia-training facility in the 1.13 data
  (`Facilities.xml` lists none for A9), so stock's basic check fails there.
  Bull's Militia line was green. A click opened the militia box at 361,222:
  right of the main box (291 + 70) and nine 10-pixel lines below its top
  (132), with "Train new militia" and "Cancel". Train was grey: it did not
  light under the mouse and its click did nothing. Cancel closed the militia
  box only, Esc the menu, and no request went out.
- `full_engine_coop_installed_militia_box.py`, new, on the Drassen seed with
  the new switch. The seed's own order (Kaboom's training without the yes,
  parameter 0) came back `FeeNotAgreed` with nothing charged and Kaboom not
  on `TRAIN_TOWN`. On client A, in D13:
  - Vinny's militia box opened at 361,252 with Train yellow (reason:
    leadership; the 1.13 ini asks for 20). Its click showed stock's box "Vinny
    lacks sufficient Leadership score to train militia." with one button; OK
    left the militia box open, Cancel closed it, Esc closed the menu, and no
    request went out.
  - Kaboom's Train was green, with the record's fee of $750. Its click
    closed the menu and asked "Training a squad of town militia will cost
    $750. Approve expenditure?" with YES and NO. NO sent nothing. Asked
    again, YES sent the order (`[6, 1]`), which was applied. The shared
    balance went from 19140 to 18390, exactly the fee, and both lists
    showed Kaboom on `TRAIN_TOWN`.
- The `O`-key probes' shared order helper now expects the militia order's
  parameter 1 (`parameter_for`). With it, the `O`-key assignment probe
  passes; its Omerta militia order is still a stock refusal with nothing
  charged. The Drassen militia probe passes unchanged: the `O` key's order
  paid the $750 fee (19140 to 18390), and the training put 10 militia in
  D13.

Negative controls:
- `--miss-yes` clicks 3 pixels below the YES button. Nothing is sent, and
  the probe fails waiting for the order's receipt, after the yellow-Train
  step has passed.
- With the Militia line no longer opening the militia box, `MapAssignMilitia`
  fails ("Militia opens the militia box").
- With the fee's boxes not following their quote, `MapAssignMilitia` fails
  at every quote check ("the merc in another sector closes the question"
  first).

## Strategic map S2f: the O key's assignment mode retired (client + probes)

The co-op client's `O` key no longer opens its own assignment mode. That
mode was a stand-in from Phase 3.1, before the client had stock's interface:
`O`, Tab to a merc, the arrow keys to an assignment and a stat, Enter.
Stock's interface now covers every assignment:
- stock's assignment menu on the team list (S2c), with its squad box (S2d)
  and militia box (S2e);
- the list's sleep column (S2b) for rest and waking.

On the co-op map `o` now only answers stock's OK box, as stock's message box
does. The server is unchanged: any ready player may assign any merc, and the
`SetAssignment` order and its checks stay as S2e left them.

Removed:
- the input model's assignment mode (`Key::Assign`, the merc, assignment and
  stat it picked, its order);
- the Screen's prompt and its "O: assign" hint;
- the test client's `assigning`, `assignee`, `assignment_code` and
  `assignment_stat` view fields;
- bit 2 of the `CAMPAIGN_INPUT` armed mask (now unused).

The list's selection still steers the travel keys' squad. `select` now takes
only the squad, as the merc's place in it only served the `O` key.

The probes that ordered assignments with the `O` key now use stock's menu.
The assignment menu probe has a shared helper, `order_by_menu`. It opens the
merc's menu and clicks Repair > Items, or Militia > Train with YES to stock's
fee question when the sector is unpaid, and returns the order's receipt. It
returns none, with the menu closed by Esc and nothing sent, when stock's menu
does not offer the order: the line or Train is not green.
- `full_engine_coop_installed_assignment_done.py`: Repair > Items. Its old
  loop tried both clients, because the `O` key only offered the player's own
  mercs; the menu offers every merc, as the server allows.
- `full_engine_coop_installed_drassen_militia.py`: Militia > Train and YES.
- `full_engine_coop_installed_campaign_driver.py`, militia in the real
  Drassen: every squad member's Militia > Train. A member whose Train is not
  green now gets nothing sent, recorded as not offered, where the `O` key
  sent an order the server refused.
- `full_engine_coop_installed_npc_dialogue.py`, militia in Omerta: every
  merc's Train is grey (no facility), so nothing is sent and nothing charged.
  Before, every order went out and came back a stock refusal.
- `full_engine_coop_installed_assignments.py`, the `O` key's own probe, is
  now only the shared helpers: a merc's assignment in a `GROUPS` reply, one
  Screen key against a fresh view, the shared balance both replicas agree
  on, and waiting until both replicas show an assignment. Its scenarios are
  the assignment menu probe's steps.

Stock's menu never sends an order its gates refuse, so no probe sends one
any more. The `O` key's probe did, which checked the server's own refusal
end to end. To keep that check, the militia box fixture (S2e) now also
sends the leaderless merc's training, with the yes, straight to the server.
Its stock gate refuses it (`Refused`), and nothing is charged.

Tests:
- `NoAssignmentKeys` in `full_engine_coop_client_campaign_action_input_tests`
  replaces the `O` key's test: no strategic key, nor Enter after it, orders
  an assignment. The armed-prompt check now arms the time-lead hand-over, and
  the list's selection test checks the squad only.
- The probes' helper tests: `order_by_menu` takes only green lines; the
  model's militia messages, the militia code and stock's `TRAIN_TOWN`; the
  shared assignments module keeps no key-driven helpers.
- Ratchet rule: the input model never orders an assignment and keeps no
  assignment mode, and the Screen has no `O` mapping, prompt or hint. Planting
  `return Key::Assign;` in the Screen fails the ratchet with this rule.

Evidence (2026-12-09, headless against the installed 1.13 data): ctest
386/386, and the migrated probes all pass through stock's menu:
- assignment menu, assignment finished (Repair > Items, then the finished
  job reported and time run again);
- seeded Drassen militia (the $750 fee paid, 10 militia trained);
- militia box (the fixture's leaderless order refused with nothing charged);
- Omerta's story (every merc's Train grey at A9, the balance unchanged);
- the campaign driver: in the real Drassen, stock's menu offered Train to 1
  of 5 mercs, who trained for the stock fee (19140 -> 18390); the other 4
  were not offered, so nothing was sent for them.

## Strategic map S3e: stock's exit buttons under the map (client + probes)

Stock's map-screen bottom panel has three exit buttons beside the clock:
Laptop, Tactical and Options (`CreateButtonsForMapScreenInterfaceBottom`).
The co-op client now draws them where stock does (`UI_BOTTOM.Button.*`),
with stock's `map_border_buttons.sti` frames: normal, and pressed while
held. A disabled one is drawn normal with stock's black hatch over its
area, as stock's button system draws a disabled button that has no grayed
frame (`DrawQuickButton`, `DrawHatchOnButton`). A button presses on
button-down and acts on release over the same button, as stock's
`BUTTON_TOGGLE` callbacks do. These buttons replaced two custom keys:
- **Tactical** replaces E then Enter. Stock goes to tactical in the selected
  sector when mercs are there and nothing holds the map
  (`AllowedToExitFromMapscreenTo`). Here the server loads the selected
  squad's own sector (`EnterSector`), the same request E then Enter sent:
  for peaceful play or, with enemies there, for the battle. The squad is the one the team list selects (S2a), and an
  underground level counts. It is disabled for a squad between sectors,
  with a destination, or in a vehicle; during an arrival decision; while a
  campaign request is in flight; and for a retired player. Any ready player
  may use it, as the server allows; the server refuses it when nobody in the
  sector can be commanded. A route being plotted ends.
- **Laptop** replaces the H key. Stock opens the laptop, where AIM hires;
  here it opens the co-op hiring panel. Esc closes the panel (the H key also
  closed it). Laptop is disabled while the economy or AIM offers are not
  known, and while a campaign request is in flight.
- **Options** stays disabled. The co-op client has no options or save
  screen: the server saves.

E still answers a battle's arrival (enter the battle) until stock's
pre-battle panel replaces it. The status column names the stock buttons
instead of the keys.

Removed:
- the input model's armed peaceful entry (`enterArmed`) and its prompt;
- the hiring model's `Toggle` key and the Screen's H mapping;
- the test client's `enter_armed` view field and bit 1 of the
  `CAMPAIGN_INPUT` armed mask;
- `AIM_INPUT` key 1, which was H. The later keys keep their numbers and
  only work while the panel is open.

The probes press the buttons with the shared `press_exit` helper (in the
map-time probe). It waits until the panel draws the button working (its
normal frame, no hatch), then clicks the middle of its area. Moved to it:
- peaceful entry in `full_engine_coop_installed_peaceful_sector.py`,
  `full_engine_coop_installed_secured_stop.py` and the exit-grid probe's
  peaceful A10 (shared with the map-edge probe, Omerta's story and the
  campaign driver): the Tactical button;
- `full_engine_coop_installed_hiring.py`: Laptop opens the panel; at the end
  Esc closes it (twice when a choice is armed).
The test client's map view reports the buttons' frames, hatching and areas
(`exit_frames`, `exit_hatched`, `laptop_rect`, `tactical_rect`,
`options_rect`).

Tests:
- `TacticalButton` in `full_engine_coop_client_campaign_action_input_tests`
  replaces the E key's test. Tactical sends the selected squad and its
  sector, and follows the list's selection. E and Enter no longer load a
  sector. Tactical is disabled for a vehicle, a moving squad, a destination,
  an arrival, a pending request, a retired player and unknown groups.
- The hiring model's tests open the panel with Laptop: Laptop does nothing
  while the panel is open or a request is pending, and Esc closes it.
- Ratchet rule: no E entry, no H mapping and no "E: enter this sector" or
  "H: AIM hiring" hint. The Tactical request, the Laptop method, the
  Screen's button handling and the panel's stock frames and hatch stay.
  Planting `case 'h': return Key::Toggle;` in the Screen fails the ratchet
  with this rule.

Evidence (2026-12-10, headless against the installed 1.13 data):
- The map-time probe passes with the new buttons on the panel.
- Peaceful entry through the Tactical button passes in the peaceful-sector,
  secured-stop and exit-grid probes. The exit-grid probe recorded its click
  on the button at (1051, 698), 33 x 33 px. Omerta's story and the campaign
  driver enter A10 the same way and pass. The map-edge probe passes too.
- The campaign probe (retreat choice) passes. The hiring probe resumed from
  its run: the Laptop button opened the panel, the hire was applied once
  with a single debit on both clients, Esc closed the panel, and with
  `--stop-after-hire` the probe passes, the pending hire saved.
- The hiring probe's full run then lets time run until the merc lands. Here
  an enemy group (80:81) reached A9 first (world time 112500) and stopped
  time for a battle; the probe treats any arrival decision during the
  flight as a failure. That is the server's campaign simulation, which S3e
  does not touch. It was not checked against the previous build.
- The Tactical test's negative controls: without the between-sectors check,
  or without the destination check, `TacticalButton` fails.
- The probe's negative control: a client whose Tactical button sends nothing
  fails the secured-stop probe, because the server never logs "peaceful
  sector entered (9,1,0)".

## Strategic map S4a: stock's pre-battle panel (protocol + server + client + probes)

When a squad's arrival prepares a battle, stock opens its pre-battle panel
over the left side of the map (`InitPreBattleInterface`,
`RenderPreBattleInterface`). The co-op client now draws that panel while
the waiting arrival decision is a prepared battle, and its buttons replace
the E and R keys. It draws, as stock does:
- stock's panel picture for the screen resolution (`MLG_PREBATTLEPANEL*`
  through `GetMLGFilename`), where stock puts it;
- the header (`RenderPBHeader`): the encounter's title in stock's text,
  blinking white and light red for an ambush, a creature or bloodcat attack
  and the raids;
- the sector line: "Sector" and stock's detailed sector name
  (`GetSectorIDString`);
- three counts: the enemies, the mercs in the battle and the militia. The
  enemies show "?" where stock shows "?": for creatures, bloodcats, zombies
  and bandits, and while the player does not know how many there are;
- two lists, in stock's fonts, columns and centring: the mercs in the battle
  (name, assignment, condition, HP %, BP %) and the others (name,
  assignment, location, destination, departure), or "None" when every merc
  is in the battle. Stock's column pieces and the "uninvolved" header sit
  between them;
- three buttons from stock's `PreBattleButton.sti`: Autoresolve, Go to
  Sector and Retreat, with stock's labels, the pressed frame while held, a
  white label under the mouse, and stock's shade over a disabled button.

What the buttons do:
- **Go to Sector** enters the battle. It sends the request E sent: stock's
  deployment when the battle has one, forced insertion otherwise.
- **Retreat** retreats at once, as stock's button does. R then Enter asked
  for a confirmation stock does not ask.
- **Autoresolve** opens stock's autoresolve window for both players (see
  "Autoresolve and placement" at the end). It was shaded until then.
A button works only when stock allows that choice for this battle (the
server's `nativeEnterSector` and `nativeRetreat`), for a player still in
the campaign, with no campaign request in flight, and while this battle is
the only decision waiting. It presses on button-down and acts on release
over the same button.

While the panel is up, as in stock (`fDisableMapInterfaceDueToBattle`,
`AllowedToExitFromMapscreenTo`):
- the team list is hidden under it, and the status column keeps to stock's
  character panel box;
- the map takes no clicks. The panel's blanket takes clicks over the panel,
  and clicks elsewhere on the map do nothing. The exit buttons are disabled;
  the message list under the map still scrolls;
- the contract, assignment and hiring panels stay closed (they close for
  any arrival decision).

The server sends what the panel shows, worked out with stock's own
functions, in the existing records:
- the arrival in the status record gains the enemies (only when stock
  shows their number), the militia, and whether the enemies are known
  (bytes 79 and 94-95, and a flag in byte 74);
- each member of the team record (74 bytes now) gains stock's breath, its
  condition, and whether stock counts the merc in this battle
  (`PlayerMercInvolvedInThisCombat`, while the server's pre-battle
  preparation is active).
Stock's panel and the server's preparation now share one function for
whether the enemies' number shows (`NativePreBattleEnemyCountKnown`) and
one for a merc's condition (`NativeSoldierConditionIndex`, the chain
stock's `GetSoldierConditionInfo` uses), so the two cannot drift apart. The
client lists the mercs only while the team agrees with the battle's counts.

Not yet as in stock:
- the panel appears and disappears without stock's zoom;
- no retreat arrows on the map while the mouse is over Retreat, and no help
  texts over the buttons;
- the lists do not scroll: a team too long for the room is cut off at the
  bottom (stock scrolls it);
- the battle's sector does not blink on the map.

Removed:
- the E and R keys for a prepared battle, R's confirmation
  (`retreatArmed`) and their hints in the status column;
- the test client's `retreat_armed` field, bit 0 of the `CAMPAIGN_INPUT`
  armed mask, and keys 11 ('e') and 12 ('r'). The later keys keep their
  numbers.

The probes press the panel's buttons with the shared `press_battle` helper
(in the campaign probe). It reads the panel from the `battle` object the
test client's MAP reply now carries: whether it is shown, frames, the
header and its colour, the sector, the counts, the rows, "None", each
button's frame, shade, hilite and area, and the panel's area. It waits until
the button is drawn working, checks the screen still shows the same
decision with no request in flight, then clicks the middle of the button.
Moved to it:
- battle entry in the campaign, controlled-battle-return,
  defensive-entry, Drassen-leg, exit-grid (hostile A10) and reinforcements
  probes;
- the campaign probe's retreat.
The controlled battle probe's command list now allows `MAP` and a plain
left `CLICK` instead of key 11.

Tests:
- `MapBattle` in `full_engine_coop_client_campaign_action_input_tests`:
  when the panel shows; which buttons work and what they send (the
  decision shown when the click is made, spread or forced entry, retreat);
  the header and its blinking for every encounter code; the enemies' label;
  the two lists (vehicles and the dead left out; a team that disagrees with
  the battle lists nobody); the HP percentage; stock's list layout. The
  `Arrival` test now checks that no key answers a prepared battle.
- The status and team codec tests cover the new bytes, the golden bytes,
  the reserved bits, and the invalid values: breath over 100, condition
  over 8, a vehicle or a merc with no sector counted in the battle, enemies
  that are not known, and militia on an arrival that is not prepared.
- Ratchet rule (S4a): no E or R battle key, armed retreat or their hints;
  the input model sends no battle action; the panel model and the panel
  draw only what they are given (no Text.h, no native soldiers, no native
  panel state). The model's button rules, the panel's stock pictures and
  layout, the Screen's wiring, and the server's use of stock's functions
  stay. Planting "R: choose retreat" in the Screen, or letting the buttons
  work with two battles waiting, fails the ratchet.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 386 tests pass, the architecture ratchet included; JA2, JA2UB and the
  map editor build.
- The campaign probe (battle entry) passes. At the prepared A10 battle the
  non-leader's panel drew the header "ENEMY ENCOUNTER", "Sector A10:
  Omerta", 7 enemies, 4 mercs and 0 militia; the four mercs in the battle
  ("Squad 1", "Excellent", 100% HP, 79-83% BP); "None" under the others;
  Autoresolve shaded. Its click on Go to Sector, at (302, 69) in the button's
  66 x 31 area at (269, 54), entered the battle. The screenshots show the
  panel where stock draws it and the three exit buttons hatched.
- The campaign probe's retreat passes: the Retreat click sent the retreat
  at once, and both clients saw the paused A10-to-A9 return leg.
- The reinforcements probe passes: the non-leader called the militia in
  (B9 militia 0 -> 6), and the squad entered the battle through the panel.
- The campaign driver passes: Omerta's story, then the Drassen leg, where
  the squad met four battles (B11, B13, C13 and D13) and entered each
  through the panel's Go to Sector button. Its first run failed in Omerta's
  basement, before any battle: a slow walk let the server reach the
  basement before the probe counted the playable worlds, so the probe
  waited for one world too many. The hideout helper
  (`follow_to_hideout`) now counts before each look for the server's
  acceptance.
- Negative controls:
  - A client whose panel buttons send nothing fails the campaign probe:
    "client did not expose the expected campaign Screen state or receipt".
  - `MapBattle` fails with Autoresolve enabled, or with the header's white
    phase a millisecond short.
  - The ratchet fails with "R: choose retreat" planted in the Screen, or
    with the buttons working while two battles wait.

## Strategic map S4b: stock's reinforcement question (client + probes)

When a battle starts in a sector with militia in the neighbouring sectors,
stock asks whether they should join, before it opens the pre-battle panel
(`MilitiaHelpFromAdjacentSectors`, called just before
`PrepareForPreBattleInterface`). The co-op client now asks in stock's own
box, and the Y and N keys with Enter's confirmation are gone. As stock:
- the text is stock's (`gzCWStrings[0]`, "Call reinforcements to %s from
  adjacent sectors?") with the battle's sector name, built the way stock
  builds it (`GetSectorIDString`, not detailed);
- the box is `DoScreenIndependantMessageBox`'s YES/NO box on the map, the
  same box the assignment menu's militia fee question uses (S2e): stock's
  picture, centred over the map, with YES and NO;
- YES calls the militia in and NO fights without them, at once, as stock's
  `MSCallBack` takes the box's answer. A button acts on release over the
  button it was pressed on; Y or Enter answers YES, N or Esc NO, as stock's
  message box takes them;
- while the box is up it takes every key and click: the map, the team list,
  the bottom panel and the exit buttons do nothing. An open contract or
  assignment menu closes when it appears.
Either player may answer; the server takes the first answer, and both
clients' boxes close when the battle moves on. The pre-battle panel (S4a)
follows once the server has prepared the battle. The box does not show over
the AIM hiring panel; closing that panel shows it.

The server did not change: the answer is the same request the old keys
sent (`AcceptReinforcements` or `DeclineReinforcements` for the waiting
decision).

Removed:
- the Y and N keys of the campaign input (`Key::Yes`, `Key::No`), the armed
  answer (`reinforcementArmed`) and Enter's confirmation of it, and their
  hints in the status column;
- the test client's `reinforcement_armed` field and bits 6-7 of the
  `CAMPAIGN_INPUT` armed mask. Its keys 20 ('y') and 21 ('n') stay: they
  answer stock's YES/NO boxes, as stock's message box takes them.

The reinforcements probe answers with the shared `answer_reinforcements`
helper (in the campaign probe). It reads the box from the `assign` record
of the test client's MAP reply (shown, stock's text, two buttons and their
areas), checks the screen still shows the same decision with no request in
flight, then clicks the middle of YES or NO.

Tests:
- `MapReinforcement` in `full_engine_coop_client_campaign_action_input_tests`:
  when the question asks (only for a battle waiting on it, on the map,
  outside a Meanwhile scene, and never together with the pre-battle panel);
  what YES and NO send for the exact decision; no answer from a player who
  may not act or beside a request in flight. The `Arrival` test now checks
  that no key of the campaign input answers the question.
- Ratchet rule (S4b): no Y or N key, armed answer or their hints; the input
  model sends no reinforcement answer. The model's rules, the Screen's
  stock text and YES/NO box, the box's answer and the input order (the box
  first, then the pre-battle panel) stay.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 386 tests pass, the architecture ratchet included; JA2, JA2UB and the
  map editor build.
- The reinforcements probe passes both ways. At the B9 battle the
  non-leader's box showed stock's text "Call reinforcements to B9: Plains,
  road from adjacent sectors?" in the box at (508, 271), 349 x 86:
  - a click on YES at (644, 337) sent the call (the server's receipt for
    `AcceptReinforcements`); B9's militia went from 0 to 6 and the squad
    entered the battle through the pre-battle panel;
  - a click on NO at (720, 337) sent the refusal (`DeclineReinforcements`);
    B9 kept no militia and the squad entered the battle.
- Negative controls:
  - A client whose box sends nothing fails the reinforcements probe:
    "client did not expose the expected campaign Screen state or receipt".
  - `MapReinforcement` fails when an answer may go out beside a request in
    flight.
  - The ratchet fails with "Y: call them in" planted in the Screen.

## Strategic map S5a: the P, 1, 2 and 3 time keys retired (client + probes)

Stock's map runs time only from its controls under the map: the two arrow
buttons, the speed text, Space, + and - (S3). The co-op client also had the
P, 1, 2 and 3 keys, which asked the server for a pause or a speed directly.
They are gone: time runs only from stock's controls, which ask the server
for the speed stock would set (`FullEngineCoopClientMapTime`):
- + (or the faster arrow) starts stopped time at 5 minutes per second and
  steps running time up to 30 and 60;
- - (or the slower arrow) steps it down, and below 5 minutes stops it;
- Space stops running time, or resumes it at the speed it ran at.
When the bottom panel cannot be drawn, the status column now says that
stock's time controls could not be shown, instead of naming the old keys.

The P key's stock counterpart is now there too: stock's pause
(`HandlePlayerPauseUnPauseOfGame`), from the keyboard's Pause key or a
click on the clock (stock's region around it, one pixel wider on each
side). It pauses the game whether time runs or not. That matters after a
peaceful arrival, which stops the clock without pausing the game; there
Space would start time again. Pressed on a paused game it unpauses: the
co-op pause also stops the clock, so time resumes at the kept speed. The
leader's pause also asks for the autosave, as Space's does. Not drawn yet:
stock's "Game Paused" box, and its rule that any key unpauses.

The SDL3 port never delivered the Pause key: its key table had no entry,
so stock's pause key was dead in the single-player game too. It now maps
to stock's `PAUSE`.

The server did not change.

Removed:
- the client's time-key latch (`FullEngineCoopClientCampaignTimeInput`)
  and its tests; the header keeps only the status line for the server's
  answer;
- the test client's keys 13 to 16 ('p', '1', '2' and '3'). The later keys
  keep their numbers.

Added to the test client: `MAP_KEY PAUSE`, and the clock region
(`clock_rect`) in the MAP reply's panel.

The probes set time the way a player does, with the test client's
`MAP_KEY` (SPACE, PLUS, MINUS, PAUSE):
- the shared `apply_time` (campaign probe) presses the key that moves the
  clock toward the wanted setting, waits for the server's applied answer
  and for the client's clock to show it, and repeats (at most three
  presses, from stopped to 60 minutes per second);
- `press_run` (contracts probe), used by the run-until loops, reaches 60
  minutes per second the same way in one call and stops at the first
  refusal, recording each outcome;
- the contract and assignment menu probes now check that Space and + send
  nothing while the menu is open (the run key's check went with the key);
- the Drassen militia probe pauses with Space;
- the controlled-battle and pending-hire probes' command lists allow
  `MAP_KEY` PLUS (and SPACE for the pending-hire flight) instead of keys 13
  and 16;
- the hiring probe's non-leader refusal check presses Space instead of the
  old run key;
- the map-time probe also clicks the clock while time runs at 30 minutes
  (a pause, the game paused) and then presses the Pause key (time runs
  again at 30).

Stepping takes several presses, so the clock runs a little at 5 and 30
minutes per second on its way to 60, and a native arrival can stop it
between presses (the A9 to A10 leg arrives within the first minutes). The
helpers treat that as stock would: a press whose answer shows a decision
instead, or a clock the server stopped before it showed the asked speed
(the control revision of the server's answer, not wall time), ends the
helper with the presses so far, and the probe handles the decision as it
did before. A probe that wants the game paused before a checkpoint after a
peaceful arrival presses stock's Pause key, so no time runs.

Tests:
- `MapTime` covers stock's pause: running time pauses, a native stop
  pauses (where Space would resume), a paused game resumes at the kept
  speed, and nothing works for a player who may not lead time.
- Ratchet rule (S5a): no time-key latch, no 'p' key, no P/1/2/3 hint in the
  Screen, and no 'p', '1', '2', '3' in the test client's key table; the
  Screen's map time comes from stock's controls under the map. Stock's
  pause stays: the model's rule, the Screen's routing of the clock and the
  Pause key, the panel's clock region and the SDL key entry.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 386 tests pass, the architecture ratchet included; JA2, JA2UB and
  the map editor build.
- The map-time probe passes with stock's pause added. At 30 minutes per
  second the leader's click on the clock, at (1142, 751), paused the game
  (both panels showed the flashing "Paused"); the Pause key then ran time
  again at 30 on both clients. The other steps are S3's: '>' twice (5, 30),
  the speed text, Space, '-' and '<'.
- The campaign probe passes both ways. Entering A10: the leader's first +
  started time at 5 minutes per second and the second made it 30; the A10
  arrival stopped the clock before a third press, and the battle was
  entered from the panel.
  Retreating: the return leg reached A9 at 112260 s with the clock stopped
  but the game not paused; one press of the Pause key paused it with no
  time run, and the cold checkpoint followed.
- From that retreat the hiring probe (`--stop-after-hire`) passes: the
  non-leader's Space was refused at the leadership boundary, the hire was
  applied once with a single debit on both clients, and the pending hire
  was saved.
- With the new helpers these probes pass too: reinforcements (call and
  decline), multi-leg travel, pause autosave, exit grid, assignment menu,
  contracts, assignment done, militia battle, Drassen militia (its pause
  goes through the shared helper), campaign complete, Omerta's story (NPC
  dialogue) and the campaign driver.
- Not run end to end: the controlled-battle, defensive-entry and
  pending-hire probes. They start from a pending-hire checkpoint whose
  numbers the restore checks pin (Grunty, profile 6, hired at minute 1870
  leaving $13640, from a run no longer on disk); today's hiring probe hires
  profile 14 and leaves $12740, with the previous build too, so the chain
  drifted before S5a. Their S5a edits (`MAP_KEY` in place of keys 13 and
  16 in their command lists) are covered by their unit tests.
- The full hiring run (time until the hired merc lands at minute 2250)
  still meets the enemy group that reaches A9 at 112500 s first, as S3e
  recorded. With the stepped start (5, 30, then 60 minutes per second)
  that happened in all ten runs; the previous build's direct 60 met it in
  one of two runs from the same checkpoint.
- Negative controls:
  - The ratchet fails with "P: pause" planted in the Screen.
  - `MapTime` fails when the Pause key acts like Space on a stopped clock.
  - A client whose clock click does nothing fails the map-time probe: "a
    click on the clock: no time request reached the server".


## Strategic map S5b: the travel keys retired; stock's merc and line keys on the map (client + probes)

Stock's map orders travel with the mouse: a click on the squad's sector
starts the route plot, a click on the destination plots the route there,
and a second click there sends the squad (S1 brought that plot to the
co-op client). The co-op client also had keys for it: Tab, ] and [ cycled
the squads, the arrows moved a destination cursor a sector at a time, and
Enter sent the squad there. They are gone; travel is the mouse's.

The arrows do stock's map jobs instead (stock's `GetMapKeyboardInput`),
and stock's PgUp and PgDn, which the client lacked, are there too:
- Left and Right select the previous or next merc in the team list
  (`GoToPrevCharacterInList`, `GoToNextCharacterInList`), wrapping at the
  ends; with nobody selected, Right picks the first merc and Left the
  last. PgUp and PgDn select the first and last merc
  (`GoToFirstCharacterInList`, `GoToLastCharacterInList`). Over the
  pre-battle panel stock's PgUp and PgDn scroll its list instead; the co-op
  panel does not scroll, so there they do nothing.
- With each of these a route plot in progress ends, as stock's
  `AbortMovementPlottingMode` does. The selected sector stays, as stock's
  `ChangeSelectedInfoChar` leaves it. The Tactical button's squad follows
  the merc, as after a click on the list (S2a). An open contract or
  assignment menu does not stop the keys, as in stock (the menu keeps the
  merc it opened for); their YES/NO and OK boxes take every key, as stock's
  message box does. The AIM panel keeps the arrows for its own list.
- Up and Down scroll the message list a line, beside S3d's Home, End and
  Shift+PgUp/PgDn.

Enter and Esc remain only for T's time-lead hand-over, which has no stock
counterpart yet. The status column's travel hint now says to click the
squad's sector, then the destination twice.

The server did not change: the route plot sends the same Travel action.

Removed:
- the campaign input's group keys, destination cursor and travel request
  (`FullEngineCoopClientCampaignActionInput`), and the destination in the
  Screen's controls;
- the test client's keys 1 to 6 (Tab, [ and the arrows). The later keys
  keep their numbers, and the command's destination values must be 0.

Added to the test client: `MAP_KEY LEFT`, `RIGHT`, `UP`, `DOWN`, `PGUP` and
`PGDN`.

The probes order travel the way a player does. A new shared helper,
`order_travel` (campaign probe), clicks the squad's sector, waits for the
plot from it with the selected squad, clicks the destination, waits for the
route there to await its confirming click, clicks again, and then waits for
the server's Applied receipt for exactly that squad and destination.
- The campaign, exit-grid (and through it Omerta's story), multi-leg
  travel, reinforcements and Drassen-leg probes use it. The multi-leg probe
  plots its two sectors in one order; the Drassen leg sends one order per
  stretch, from wherever a battle left the squad.
- The team-list probe walks the list with the Right arrow a full turn and
  the Left arrow a full turn back, from A10. Each press must select the
  next or previous merc with A10 still selected and no order sent, and the
  Tactical button's squad must follow. It then opens stock's assignment
  menu for a merc and presses Right: the selection moves, the menu stays
  open for its merc, and Esc closes it. PgDn, PgUp and PgDn then select the
  last merc, the first and the last again.
- The message-list probe presses Up and Down from the list's end.

Tests:
- `MapTeam` covers the stepping rule (`FullEngineCoopClientMapTeam::stepped`):
  Left and Right one row each way, wrapping at both ends; PgUp and PgDn the
  ends; with nobody selected Right the first merc and Left the last; an
  empty list nobody.
- The campaign input's `NoTravelKeys` test: no key sends travel, Enter
  included, and the list's selection holds. The stale-context, held-key and
  reconnect cases now use T's hand-over, the input's one remaining prompt.
- The Drassen-leg helper's unit tests check `order_travel`'s clicks (the
  squad's sector, then the destination twice), that a plot of another
  squad sends nothing, and that a waiting decision blocks an order.
- Ratchet rule (S5b): none of the following remain: the group keys, the
  destination cursor or travel request in the input, an arrow, Tab or
  bracket among the Screen's campaign keys, the destination in the
  controls, the old hints, or Tab, [ and the arrows in the test client's
  key table. The keys' routing stays (Left, Right, PgUp and PgDn through
  `StepMapTeam`, PgUp and PgDn not over the pre-battle panel, Up and Down to
  the message list), with the stepping rule.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 386 tests pass, the architecture ratchet included; JA2, JA2UB and
  the map editor build.
- The campaign probe passes. The non-leader's three clicks, A9 at
  (848, 62) and then A10 at (891, 62) twice, plotted A9 to A10. The server
  applied the Travel for squad 30:31 to A10, and the A10 battle was then
  entered from the pre-battle panel.
- The multi-leg probe plotted A9 to C9 in one order: clicks at (848, 62),
  then (848, 132) twice, for the route A9, B9, C9. The native route carried
  the squad there.
- The Drassen-leg probe reached D13 with one order per stretch (visits A9,
  B10, B11, B12, B13, C13, D13) and won four battles on the way.
- The exit-grid, reinforcements (the militia called in), map-travel (S1)
  and time-lead (T + Enter) probes pass. Omerta's story (NPC dialogue)
  passes with its A10 to A9 leg now plotted with the mouse. The campaign
  driver passes: Omerta's story, the Drassen leg and Drassen's militia in
  one campaign.
- The team-list probe: from row 2 with A10 selected, Right went to rows 3,
  0, 1 and 2 and Left to 1, 0, 3 and 2. A10 stayed selected, no order went
  out, and the Tactical button's squad followed (30:31). With the
  assignment menu open for merc 1:2 (row 2), Right selected row 3 and the
  menu stayed open for 1:2; Esc closed it. PgDn, PgUp and PgDn selected
  rows 3, 0 and 3.
- The message-list probe: from the list's end (top row 13 of 22, 9 shown),
  Up showed row 12 and Down row 13 again.
- That probe's held-arrow step now waits out stock's double-click window
  first. It had failed once, under the load of two probe lanes: the hold
  came within 300 ms of the probe's earlier click on the up arrow, stock's
  input turned the release into a release and a double click, and the test
  client reported the hold as not queued. That is a timing flake in the
  S3d probe, not a client fault.
- Negative controls:
  - The ratchet fails with the old "Tab / ]" hint planted in the Screen.
  - `MapTeam` fails when Right stops at the last row instead of wrapping.
  - A client whose merc keys select nothing fails the team probe: "the
    strategic map never showed the RIGHT arrow's merc at row 3 with A10
    still selected".

## Strategic map S4c: stock's notice when a squad comes upon someone (protocol + server + client + probes)

When a squad enters a wilderness sector where a profiled NPC stands whom
nobody has spoken to, stock stops it there and asks
(`HandlePlayerGroupEnteringSectorToCheckForNPCsOfNote`): "Squad 1 has
noticed someone in sector B9: Plains, road". Where the route ends the box
has OK; on the way it has Continue and Stop. The co-op client answered that
notice with its own keys (A acknowledged at the route's end, S stopped on
the way). It now shows stock's box instead, and the keys are gone.

The client draws the box in the frame the assignment menu's and the
reinforcement question's boxes use (stock's `DoScreenIndependantMessageBox`):
- stock's text (`pLandMarkInSectorString`), with the squad number, or the
  squad's XML name when `fUseXMLSquadNames` is on, as stock picks it, and
  stock's sector name (`GetSectorIDString`);
- OK (`pMessageStrings[MSG_OK]`) where the route ends; Continue and Stop
  (`pUpdatePanelButtons`) on the way;
- stock's message-box keys: Enter answers OK or Continue; on the OK box
  Esc, n and o answer OK too. Stock's Continue/Stop box takes no Esc, so
  only a click stops. A button acts on release over the button it was
  pressed on. The box takes every other key and click while it stands, and
  the contract and assignment menus close under it.
- Either player may answer. The server takes the first answer; the other
  client's box closes when the decision does.
- Stop also selects the sector the squad stopped in on that player's map,
  as stock's callback does (`ChangeSelectedMapSector`, under its highlight
  rule).

The server (`ReplyToDedicatedCoopArrival`) answers as stock's callback
(`HandlePlayerGroupEnteringSectorToCheckForNPCsOfNoteCallback`) does:
- OK and Continue let the squad arrive safely (`PlayerGroupArrivedSafelyInSector`).
  On the way, that walks it on to its next waypoint, the multi-leg route's
  own path (Phase 6.1); at the route's end it does nothing more.
- Stop clears the squad's route (`ClearMercPathsAndWaypointsForAllInGroup`);
  the squad stays in the sector.
- Before, the server refused OK on the way and Stop at the route's end.
  Continue is now allowed on the way; Stop at the route's end stays refused,
  as stock's OK box has no Stop. Both answers on the way first check that
  every member's route is intact (`ValidNpcRoutePaths`, formerly
  `ValidNpcStopPaths`), since Continue rebuilds the walk from the first
  member's route.
- The shared policy (`CoopCampaignAction.h`) follows the same rule.

Protocol: the notice's squad rides in campaign status byte 111, which was
reserved. It is the first merc's assignment, as stock's text reads it, set
when the server holds the notice (`DeferDedicatedCoopArrival`), and only a
wilderness notice may carry one. A decision cannot change its squad; the
status record keeps its 128 bytes and its version.

Removed: the campaign input's Acknowledge and Stop keys; its kinds are now
Confirm, Cancel and TimeLead, and no campaign key answers an arrival. The
status column's A and S hints are gone. When the box cannot be drawn, the
column says so. The test client's keys 9 and 10 (a and s) are unbound.

Added to the test client: the message box's button words (`label`,
`label_no`) in the MAP reply's box record.

The new probe `full_engine_coop_installed_wilderness_notice.py`:
- The test host (`JA2_COOP_ENTRY_WILDERNESS_NPC`) puts Gabby in B9 and
  Madame in C9, nobody having spoken to either, after the seeded A9 victory
  (with `JA2_COOP_ENTRY_CLEAR_ROUTE` keeping B9 and C9 free of enemies). It
  checks that stock's rule (`WildernessSectorWithAllProfiledNPCsNotSpokenWith`,
  a blank sector, not a SAM site) stops a squad in both.
- The non-leader plots A9 to C9 with the mouse; the leader runs the clock.
  In B9 both clients show the same stock text with Continue and Stop. Esc
  leaves the box standing (no request goes out). The non-leader clicks
  Continue, and the squad walks on toward C9.
- In C9, at the route's end, the box shows OK alone; the leader answers
  with Enter.
- The non-leader plots C9 to A9. In B9 the box asks again and the
  non-leader clicks Stop: B9 becomes the selected sector on that player's
  map, and the squad stays in B9 with no route while the clock runs on for
  three hours.

A shared probe helper changed too. After a time press, `clock_caught_up` now
waits for the clock to settle. A clock started after an arrival still
carries stock's time interrupt (`gfTimeInterrupt`) until its first step
clears it (`ProcessPendingGameEvents`). That clearing is another
time-control revision, and a quick second press raced it: the server
refused that press as stale. The first probe run failed that way on the
leader's second + press after Stop. A player who presses + twice that fast
gets the same refusal: the client says the time state changed and to press
again.

Tests:
- The arrival native tests: a notice on the way takes Continue (the squad
  walks on toward its next waypoint) and Stop (the route ends). Members on
  squad 2 publish squad 2. A broken member route refuses both answers. At
  the route's end Stop is refused and OK accepted.
- The shared policy: on the way OK and Stop apply; at the route's end OK
  applies and Stop is unsupported.
- The status record: a squad of 19 round-trips through byte 111; a battle
  with a squad is invalid; a decision whose squad changed is not the same
  decision.
- The campaign input: no key answers a notice, a battle or an unsupported
  arrival. `MapNotice` covers the box's model: when it stands, which
  answers it sends for which decision, and no Stop at the route's end.
- The probe's helpers: stock's text, squad and buttons; another sector, a
  different button set or a different question refused; the two clients
  must draw the same box; the clock settling after an arrival.
- Ratchet rule (S4c): none of the following remain: the A and S keys
  (input, Screen and test client), their hints, the old policy and server
  restrictions, or `ValidNpcStopPaths`. The status byte, the squad's
  validity, the policy's rule, the server's squad capture and reply, the
  box's model, text, buttons, keys and Stop selection, and the box's place
  first among the map's input handlers are required. The S4b, S5b and
  native-reply rules were updated for the shared box and the new reply.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 387 tests pass, the architecture ratchet included; JA2, JA2UB and
  the map editor build.
- The wilderness-notice probe passes. The test host found stock's rule true
  in both sectors ("B9 noticed=1; C9 noticed=1"; Gabby is profile 104,
  Madame 107). The non-leader's clicks at (848, 62), then (848, 132) twice,
  plotted A9, B9, C9.
  - In B9 (decision 1, world time 116940) both clients drew "Squad 1 has
    noticed someone in sector B9: Plains, road" with Continue and Stop, in
    the box at (508, 271), 349 by 86. Esc sent nothing and left the box.
    The non-leader's click on Continue at (644, 337) was applied, and the
    squad walked on from B9 toward C9.
  - In C9 (decision 2, 122280) both drew the C9 text with OK alone. The
    leader's Enter was applied, and the squad stayed in C9.
  - On the way back toward A9, in B9 (decision 3, 127620), the non-leader
    clicked Stop at (720, 337). It was applied: that player's selected
    sector went from C9 to B9, and the squad stayed in B9 with no route
    from 127620 to 139140, over three game hours.
- The first run failed on the leader's second + press after Stop, refused
  as stale (the race described above). With the settle wait the probe
  passed the next two runs, the second with the Stop selection added.
- The multi-leg travel, reinforcements (stock's YES/NO box), militia box,
  assignment menu, team list, contracts and exit-grid probes pass.
- The pause-autosave probe passed when run alone. Its first run, beside
  another probe, failed: the leader's pause receipt never reached the
  client. The server sent it and then saved, and the save's reconnect
  dropped it unread; the server waits only until the receipt is sent
  (`delivery.pending`), not until it is read. That race predates S4c and
  is not fixed here.
- Negative controls:
  - With the server's old rule restored (OK only where the route ends), the
    non-leader's Continue is refused (Unsupported, from the native reply's
    `UnsupportedDecision`) and the probe fails: "campaign action lacks an
    exact authoritative Applied receipt".
  - A client whose Stop selects nothing fails the probe: "the strategic map
    never showed stock's Stop selecting B9" (the selection stayed on C9).
  - Without the settle wait, the helper test fails: `clock_caught_up`
    returns after one status read, before the interrupt clears.

## Strategic map S5c: stock's "Game Paused" box (protocol + server + client + probe)

Stock's Pause key, and a click on the clock under the map, pause the game
(`HandlePlayerPauseUnPauseOfGame`). Stock then shows a "Game Paused" box in
the middle of the screen, writes "Game Paused" where the clock was, and takes
every key and click until one of them unpauses. Its pause keeps the
compression under it, so the unpause puts time back as it was: running
again at the same speed, or still stopped. Since S5a the co-op client
treated the Pause key as a stop, with no box, and a second press resumed
time even when it had been stopped before.

Protocol (`CoopCampaignTime.h`, `CoopCampaignStatus.h`):
- Two new time actions: PlayerPause (5) and PlayerUnpause (6). The request
  and result records keep their sizes and version; any other action number
  is still refused.
- The campaign status carries the player's pause in byte 30's bit 32 (bits
  64 and 128 stay reserved). It may stand only on the strategic map with
  the game paused and time not compressing. It is part of the time-control
  state, so setting or clearing it starts a new time-control revision.

The server (`DedicatedCoopRuntime.cpp`):
- PlayerPause stops time the way Pause does (X0 and `PauseGame`), so the
  pause autosave still applies. It also remembers the compression time ran
  at (X0 if time was stopped) and sets the player's pause.
- PlayerUnpause applies only while that pause stands. It resumes the
  remembered speed through the same native check as a resume
  (`TrySetWorldlessStrategicTimeCompression`), or stays stopped if time was
  stopped. If the native check refuses the resume, the pause still ends with
  time stopped and the result is NativeBlocked. This matches stock's unpause
  under a pause lock, which removes the box and leaves the game paused.
- Any other applied time action ends the player's pause, as does leaving the
  map or time running again.
- The server keeps its own flag. It never sets stock's
  `gfPauseDueToPlayerGamePause`, whose screen mask and popup belong on a
  player's screen.

The client:
- Both clients draw stock's box while the pause stands: the PausedGame text
  in a merc popup box at most 300 px wide, centred on the screen, prepared as
  `CreateDestroyScreenMaskForPauseGame` does, over everything else on the
  map. The clock under the map reads "Game Paused" instead of the time, as
  stock's `RenderClock` does.
- The Pause key and the clock ask for PlayerPause whether time runs or is
  stopped. While the pause stands, the leader's key presses and clicks only
  unpause (stock's `GetMapKeyboardInput` check and the pause's screen mask);
  key releases go on as in stock. The arrival boxes still come first.
- The other player sees the box but keeps the map: plotting, the team list
  and the menus all still work, since only the leader runs time and a
  stopped clock is free for planning. That is a co-op choice, easy to
  change.

The test client reports `player_paused` in the CAMPAIGN reply, and the box
in the MAP reply (`paused`: shown, rect, and the text drawn).

The map-time probe (`full_engine_coop_installed_map_time.py`) now checks:
- With time running at 30, the leader's click on the clock pauses it. Both
  clients draw the same box, and the clock reads the same text.
- The other player's click on the box and '-' key send nothing, and the
  pause stands.
- The leader's '-' only unpauses: time runs again at 30, not 5.
- After '<' stops time, the leader's Pause key shows the box again, and the
  leader's click on the box unpauses with time still stopped and the clock
  back.

Tests:
- The time protocol: actions 5 and 6 round-trip; 7 is refused when encoding
  and decoding; neither new action can answer an arrival.
- The status record: the player's pause round-trips in byte 30's bit 32. It
  is refused off the strategic map, with the game unpaused, or with time
  compressing. Bit 64 stays reserved. The pause is part of the time-control
  state.
- The client's time model (`MapTime`): the Pause key asks for the player's
  pause whether time is running, was stopped by a native event, or was
  stopped with Space. While the pause stands, every control asks for the
  unpause.
- The probes' helpers: actions 5 and 6 are valid receipts and 7 is not, and
  `apply_time` dismisses the box before its next key.
- Ratchet rule (S5c) requires the two actions, the status bit and its
  validity, the server's capture and unpause, the box as stock prepares and
  centres it, the clock text, the Screen's box for both players with the
  leader's input, and the test client's reports. The server must not use
  stock's `gfPauseDueToPlayerGamePause`. The S5a pause rule and the
  autosave rule were updated for PlayerPause.

Evidence (2026-12-10, headless against the installed 1.13 data, 1366x768):
- All 387 tests pass, the architecture ratchet included; JA2, JA2UB and
  the map editor build. The 837 Python tests pass.
- The map-time probe's first run failed in the probe itself: its receipt
  check still allowed only time actions 1 to 4. With 5 and 6 allowed it
  passed twice. In the second passing run client-a led time:
  - With time at 30, its click on the clock at (1142, 751) was applied as
    the player's pause (request 5). Both clients drew "Game Paused" in the
    box at (637, 367), 92 by 33, and on the clock.
  - client-b's click on the box and its '-' sent nothing, and the pause
    stood.
  - client-a's '-' (request 6) was applied as the unpause, and time ran at
    30 again.
  - After '<' stopped time at Day 1, 07:37, client-a's Pause key (request 9)
    showed the box again. Its click on the box (request 10) unpaused with
    time still stopped and the clock reading Day 1, 07:37.
- The wilderness-notice, multi-leg travel, reinforcements, militia box,
  assignment menu, team list, contracts, Drassen militia, NPC dialogue,
  time-lead, peaceful clock, map travel and exit-grid probes pass. The
  pause-autosave probe failed once in that batch, on the receipt race S4c
  describes: the save's reconnect drops the pause's receipt unread. It
  passed when run again. That race is still not fixed; it has now shown up
  in two slices, so it is next in line.
- Negative controls:
  - With a server that forgets the speed (every unpause stops time), the
    leader's '-' is answered NativeBlocked instead of resuming at 30, and
    the probe fails there.
  - With a client that does not take the leader's input while the box
    stands, the probe fails: "the leader's click on the box: no time
    request reached the server".

## Pause autosave: the lost pause answer, and stock's box across the save

The pause-autosave probe failed now and then (in the S4c and S5c batches)
and passed when run again. The cause was in the probe, not the game:
- The server saves once the pause's answer has gone out to the leader, then
  reconnects every client.
- A client that loses its connection forgets a time request it holds no
  answer to, since its outcome is unknown, and numbers new requests from 1.
- The reconnect could therefore clear the answer before the probe read it.
  The probe's `apply_time` then waited for an answer that would never come,
  and timed out after 300 s.

What changed:
- `apply_time` (tests/full_engine_coop_installed_campaign.py) also stops
  waiting when the client loses its connection with no answer. It records the
  press as "lost to a reconnect", waits until the client is back, and reads
  the clock to decide whether another key is needed.
- `next_time_key` takes TIME_PLAYER_PAUSE as a target: stock's Pause key,
  running or stopped.
- The server comment now says "sent", not "reached".

The probe also covers S5c now. The second pause, the one that saves, uses
stock's Pause key. After the reconnect, the probe requires:
- the player's pause on both clients;
- stock's "Game Paused" box on both;
- the leader's next key to only unpause, with time running at the five
  minutes it ran at before.

Tests:
- Two unit tests in test_full_engine_coop_installed_campaign.py:
  - a scripted client loses its connection after the Pause key, and
    `apply_time` reads the clock once the client is back;
  - the TIME_PLAYER_PAUSE target.
- Both fail against the old helper (two errors) and pass with the fix. The
  Python suite passes (838 tests).

Evidence (installed probe, one run):
- The early pause came 4 s after the map return's save: not due, no save.
- After 60 s the leader's Pause key (request 4, action 5) saved the campaign
  at world minute 1872, the paused minute.
- Both clients came back on the map, paused, with `player_paused` true and
  the same leader. Both drew the box: "Game Paused" at (637, 367), 92×33.
- The leader's Space (request 1 after the reconnect, action 6) resumed time
  at five minutes in one press, and the box went away on both clients.
- The answer arrived before the reconnect in this run, so the lost-answer
  path is shown only by the unit test.

## Strategic map S5d: the time controls change hands in stock's boxes

T armed the time-lead hand-over, Enter confirmed it and Esc cancelled it.
Stock's map binds T to the Teams filter, and stock has its own answer to a
click on its time controls when time may not run: a mask over them calls
`TellPlayerWhyHeCantCompressTime`, which says why in an OK box. The client
now does the same:
- Another player's click on the time controls (the arrows, the speed text,
  the clock) shows stock's OK box "The other player holds the time
  controls." With the leader offline it shows a YES/NO box instead: "The
  player holding the time controls is offline. Take them over?"
- The leader's right click on the clock, a button stock leaves free, asks
  in a YES/NO box: "Hand the time controls to the other player?" The
  status column tells the leader about it.
- YES sends the existing time-lead transfer; the server still decides who
  may (`transferTimeLead`). OK, NO and a stale box send nothing.
- The boxes draw in the box the assignment menu's question uses (S2e), with
  stock's buttons and message-box keys: Enter or Y for YES, Esc or N for NO;
  on the OK box Enter, Esc, N and O all answer OK. While one stands it takes
  every key and click, closes stock's contract and assignment menus, ends a
  route plot, and hides the "Game Paused" box until it is answered.
- A box closes once what it asks about changes: another session or
  leadership revision, the leader back or gone, the other player gone (for
  the hand-over), the map closed, an arrival's question, a Meanwhile scene,
  or a request in flight. An ordinary clock tick keeps it.

The model is `Ja2/FullEngineCoopClientMapTimeLead.h`. The campaign action
input takes no key any more. Its T arming, held-key tracking and `cancel()`
calls are gone; it keeps the squad selection and stock's Tactical button.
The test client's key 19 ('t') is retired. Its `time_lead_armed` field now
reports the YES/NO box.

Tests:
- `full_engine_coop_client_campaign_action_input_tests`:
  - `MapTimeLeadBoxes`: each box opens only for its player and state, OK and
    NO send nothing, YES sends the transfer with no fields;
  - `MapTimeLeadStale`: the seven closing cases, plus a clock tick that keeps
    the box;
  - `Arrival`: no box opens beside a squad's notice or a prepared battle.
  The tests of T's arming and of "no key orders travel or assignments" are
  gone with the keys.
- `coop_campaign_meanwhile_tests`: no box opens behind a Meanwhile scene,
  even with the leader offline.
- The time-lead probe now covers three cases:
  1. the other player's click on '>' and the OK box;
  2. the leader's right click on the clock and YES;
  3. with the new leader's client quit, the remaining player's click on the
     speed text and YES.
- The map_time probe's other player now dismisses the OK box its click
  opens.
- Ratchet: an S5d block pins the box choice, the drawing and the dispatch
  order. The old key fragments are forbidden in the Screen and the input
  header. The older rules that pinned T's coupling to the plot, the menus,
  the shared box and the decision order now pin the new code.

Evidence:
- 387 C++ tests pass (ctest), and the Python suite passes (838 tests). The
  scratch ratchet reports 0 errors, and JA2, JA2UB and JA2MAPEDITOR build.
- Time-lead probe:
  - Client-a's click on '>' at (1090, 750) showed the OK box (1 button), and
    OK sent nothing.
  - Client-b's right click on the clock at (1142, 751) showed the hand-over
    question, and YES (request 1, action 17) was applied. Both clients
    agreed on client-a as the new leader, which ran the clock (run
    outcomes 1, 1, 1).
  - With client-a quit, client-b's click on the speed text at (1059, 749)
    offered the take-over, and YES (request 2) made it the leader again.
- The map_time probe passes with the other player's OK box dismissed.
- The map team, contracts, assignment menu, map travel, message list, map
  edge, reinforcements, wilderness notice, militia box, peaceful clock,
  multi-leg travel, Drassen militia and pause-autosave probes pass.
- Negative control: with the leader's right click opening nothing, the
  time-lead probe fails with "the strategic map never showed stock's box
  saying 'Hand the time controls to the other player?'".

## 11.24: the tactical confirmations ask in stock's message boxes

The tactical view asked its shared questions in a line of text, with Enter to
confirm and Esc to cancel: stock's "Apply first aid automatically?" (Alt+A),
the return to the map (M) and a merc's hand-over (Alt+J). Auto-bandage's
refusals passed by as a line of text. Stock asks BeginAutoBandage's question
in DoMessageBox's YES/NO box and answers a refusal in its OK box. The client
now does the same, and asks the co-op's own two questions in the same YES/NO
box:
- "Apply first aid automatically?" (stock's text) after Alt+A; the refusals
  in stock's OK box with stock's texts ("No one needs first aid." and the
  others).
- "Go back to the map? Every player leaves this sector." after stock's `m`.
  Shift+M is stock's "move items" and is no longer caught.
- "Give this merc to your teammate?" after Alt+J.

The box is the one the map's questions draw (S2e). It is centred on the whole
screen, as DoMessageBox places a box without a centring rect: on a 1366x768
screen the question's box stands at (558, 347), 249 by 73. While it stands it
takes every key and click, as MSG_BOX_SCREEN does:
- Stock's message-box keys answer it: Enter or Y for YES (OK), Esc or N for
  NO (OK), and O for OK.
- Its buttons answer when released where they were pressed.
- The cursor is stock's arrow, and the view doesn't scroll under it.
- Key releases still reach the inputs, so the arming keys never read as held.

The inputs keep deciding what YES sends. Each frame they close a stale box:
another session, sector, group or control revision, a request in flight, a
battle notice, a surrender offer, a Meanwhile scene, or an open conversation.
A box that cannot be drawn is closed rather than left to take input unseen.
The world under a closed box is redrawn. An exit grid and a map edge still
confirm with a second click until stock's sector exit menu replaces them.

The test client:
- `RETURN_MAP_UI` and `HAND_OVER_UI` now report the box (shown, rect, buttons,
  text, labels);
- `TACTICAL_KEY` sends stock's Y and N.

Tests:
- The auto-bandage probe:
  - sees the question's YES/NO box;
  - sees the refusal's OK box, which it closes with a click on OK;
  - answers NO with Esc and YES with Y.
- The hand-over probe answers N first, and nothing is sent. Then it clicks
  YES, and the merc changes hands.
- Every probe that returns through the shared helper
  (`return_from_secured_sector`) now needs the return's YES/NO box, with its
  text, before it presses Enter. A unit test covers a return asked in another
  box.
- Ratchet: an 11.24 block pins the box choice, its drawing and closing, the
  dispatch order (the box first) and the release of the arming keys. The old
  prompts and the `'M'` catch are forbidden. The letter A stays one
  predicate, used only by Alt+A's dispatch and its release.

Found by the probe: `LeaveMapForTactical` runs every tactical frame and
released the shared message box, so the box drawn at the end of a frame was
gone when the next frame's input asked which button a click hit. The first
run failed with "the secured-sector controls never showed the refusal box
closed". The box was shown with `pressed` -1, and the click on OK never
answered it. That release now leaves the tactical view's own box alone.

Evidence:
- 387 C++ tests pass (ctest), and the Python suite passes. The scratch ratchet
  reports 0 errors, and JA2, JA2UB and JA2MAPEDITOR build.
- Auto-bandage probe: the question's box said "Apply first aid
  automatically?" (YES, NO). The refusal's OK box said "No one needs first
  aid.", and a click on OK closed it. Esc sent nothing. Y ran stock
  auto-bandage to completion (clock 111608 -> 111673, bleeding 15 -> 0).
  Esc stopped a second run.
- Hand-over probe: the box said "Give this merc to your teammate?". N sent
  nothing (armed back to the invalid id). A click on YES gave merc 1:2 to the
  teammate on both clients.
- Peaceful-sector probe: `m` opened the return's box, Enter returned to the
  map, and the shipping host resumed the checkpoint cold.
- The exit grid, map edge, NPC dialogue, time-lead, map time, drop, inventory,
  cursor, camera, Drassen militia, reinforcements, wilderness notice,
  contracts and assignment menu probes pass.

## 11.25: the campaign's shared decisions ask in stock's message boxes

Three shared decisions stood in lines of text over the view, each answered
with a letter and then Enter: a Meanwhile scene (`S`, then Enter), a battle's
notice (`C`, then Enter) and the enemy's surrender offer (`N` or `Y`, then
Enter). The client now asks them in stock's message box, which answers at
once, on a key or a click:
- A Meanwhile scene: stock's `BringupMeanwhileBox` asks "Meanwhile....." with
  OK (play the scene) and SKIP. Co-op cannot play the scene, so the box keeps
  only the one button, stock's Skip, and says which scene it is: "Meanwhile.....
  The Queen learns of your first battle. Co-op skips the scene; its effects
  still apply."
- A battle's notice: an OK box with the outcome, for example "Your squad was
  defeated at A9 (level 0)." or "Enemy forces attacked the militia at B9. The
  militia held: 0 militia lost, 10 enemies killed." (Stock's own words since
  "Stock's boxes on the strategic map" below.)
- The surrender offer: stock's "Surrender?" YES/NO box (`Message[STR_SURRENDER]`,
  asked after the enemy's demand), as "The enemy offers to take your squad
  prisoner. Surrender?" YES surrenders, NO fights on.

Stock's message-box keys answer it: Enter or Y for YES, Esc or N for NO; on a
box of one button Enter, Esc, N and O all answer it. A button answers when it
is released where it was pressed. Either player answers; the box closes on
the answer, as stock's does, and on the other screen once the authority
applies it. A refused answer leaves the decision standing, and its box
returns. While this player's answer is on its way the box is down, so it
cannot be answered twice.

The box stands over the map where DoMapMessageBox puts it, and over the
tactical view where DoMessageBox does (centred on the whole screen). It is
its own box: the map's menus and questions, and the tactical confirmations
(11.24), share another one, which the tactical view releases every frame.
While it stands the cursor is stock's arrow, the map's "Game Paused" box (S5c)
waits behind it, and every key and click goes to it, as before.

The three inputs no longer arm a choice. Each answers on a fresh press of its
key: a key held from before, key repeat, a request in flight, a decision of
another session or no decision at all cannot answer.

The test client:
- `MEANWHILE_UI`, `BATTLE_NOTICE_UI` and `SURRENDER_UI` report the box (shown,
  rect, buttons, text, labels) and no longer an armed choice;
- `MEANWHILE_INPUT`, `BATTLE_NOTICE_INPUT` and `SURRENDER_INPUT` take the
  decision's scope and one of stock's box keys (Enter, O, Esc, N; for the
  surrender N, Y, Enter, Esc).

Tests:
- Native: each input answers on the press with only the shown decision, and
  refuses a held key, no decision, another session's groups, a blocked input
  and a request in flight.
- The probes' helpers wait for the box, check its words and buttons, and send
  one key: the Meanwhile skip (Enter on Skip), the defeat and capture notices
  and the militia notice (Enter on OK), the surrender (N on NO). Unit tests
  cover a box for another decision, with other words or other buttons.
- Ratchet: an 11.25 block pins the box choice, its words and buttons, its
  drawing and release, the key and click reading, and the three inputs'
  one-press answer. The old text prompts and render functions are forbidden.

Evidence (headless, 1366x768):
- The militia battle probe (held): both clients drew the Meanwhile box over
  the map at (508, 264), 349 by 99, with the one button "Skip"; the
  non-leader's Enter skipped the scene with its exact Applied receipt. Then
  both drew the militia notice's OK box at (508, 271), 349 by 86: "Enemy
  forces attacked the militia at B9. The militia held: 0 militia lost, 10
  enemies killed." The non-leader's Enter acknowledged it, and the clock ran
  again.
- Also passing: contracts (a Meanwhile scene skipped through the box),
  drassen_militia and assignment_done (notices observed), and the 11.24 and
  S5d boxes, whose drawing now shares the code: auto_bandage, hand_over and
  time_lead.
- Not run live at the time: the surrender offer and the tactical defeat and
  capture notices. The surrender box then turned out never to appear in a
  battle; see "Decisions over the tactical view" near the end of this file. The
  defeat and capture notices over the tactical view are still covered by unit
  tests only.

## 11.26: leaving a sector asks in stock's "Exiting Sector" menu

Leaving a secured sector across a map edge (1.3) or through an exit tile
(11.5) took two clicks: the first armed the exit and a line of text asked
"Click again or Enter: confirm  Esc: cancel". The client now opens stock's
"Exiting Sector" menu on the first click, as stock's
`HandleCheckForExitArrowsInput` opens `InitSectorExitMenu`:
- The box is stock's: a dialog merc popup box titled "Exiting Sector" (100
  wide, margins 85, 2 and 75), centred in the tactical view above the panel's
  line, with the "Selected Merc" and "All Mercs in Squad" radio buttons
  (`popupradiobuttons.sti`), the "Go to Sector" or "Go to Map" check box
  (`popupcheck.sti`) and OK and Cancel (`popupbuttons.sti`), each at stock's
  place, in stock's font and colours.
- Co-op moves whole squads, so the squad's radio button is on and the
  selected merc's is off and disabled (dark grey, its button hatched, as stock
  shows a disabled option). The check box is locked to where the squad goes,
  as stock locks it for an all-squad move: "Go to Sector" for an exit tile or a
  town crossing (stock's five minutes), "Go to Map" for any other crossing.
  The squad's words light up while the mouse is over them.
- OK (or Enter) takes the exit; Cancel (or Esc) closes the menu. A button
  answers when it is released where it was pressed. The menu takes every key
  and click while it stands, as stock's does, and the cursor is the plain
  arrow.
- After a click on an edge's exit arrow, stock's confirm arrow shows until the
  mouse moves, as stock's `gfUIConfirmExitArrows` does.
- OK on an exit tile the selected merc does not stand on walks the merc
  there first, as stock's `JumpIntoAdjacentSector` walks the squad to the exit
  grid. Once the merc has stood still on an exit tile for half a second the
  exit is taken for the merc's squad, once. Another command, another
  selection, a refused walk or any box ends the wait (the hand's walk-up wait
  of 11.23, reused).
- Where no menu can open (not a secured sector, a request in flight), a click
  on an exit tile asks for an ordinary move onto it, which the server refuses:
  an exit tile is an obstacle to every route but stock's exit walk (11.26b).

What co-op does not offer from the menu:
- "Selected Merc": a single merc cannot leave alone yet; the server moves
  whole squads.
- Unchecking "Go to Sector" to send the squad over the map instead: the server
  decides by the crossing, as before. A town crossing into a sector with
  enemies still goes over the map and the pre-battle panel, though the check
  box says "Go to Sector", as stock's would, without revealing the enemies.
- Stock's help texts over the options (fast help) and pausing the game while
  the menu stands: time is shared, so one player's menu does not stop it.

The test client:
- `RETURN_MAP_UI` reports the menu: shown, rect, OK and Cancel, their labels,
  and the three options with their words and states; `exit_tile` (the tile
  the menu opened for, -1 for an edge) and `exit_walking` (an OK waiting for
  the merc's walk).

Tests:
- The probes' helpers wait for the menu after the click, check its words,
  options and states and that nothing was sent, then click its OK. Unit tests
  cover the menu with other words, a selectable single merc, the wrong load
  word and an exit taken before the OK.
- The NPC dialogue probe, in Miguel's basement before Ira is recruited,
  clicks the exit tile up to A10 from where the merc stands: the menu must
  open for that tile with "Go to Sector", and its Cancel must close it with
  nothing sent and the merc unmoved. Its later exit (`leave_basement`) also
  clicks from where the merc stands and would walk there on OK, but Miguel
  sends the squad up first: stock's `NPC_ACTION_LEAVE_HIDEOUT` fires the
  moment Ira is recruited, so that click never runs (11.5 thought the merc's
  nearing the exit set it off; the server log shows it follows "Ira has been
  recruited").
- The exit-grid probe goes down into the basement with Fatima and climbs out
  through the menu's OK, walk included (11.26b).
- Ratchet: an 11.26 block pins the menu's stock places, pictures, words and
  states, the click that opens it, its keys and buttons, the walk on OK and the
  confirm arrows; the "Click again" prompts are forbidden.

Installed evidence:
- Map edge (`full_engine_coop_installed_map_edge.py`, 1366x768): the click on
  A9's east exit arrow opened the menu at (553,259), 260x110, centred above
  the panel, with OK at (618,337) and Cancel at (688,337), 61x20 each, as
  stock places them. It showed "Selected Merc" off and disabled, "All Mercs in
  Squad" on, and "Go to Sector" on and locked, and nothing was sent while it
  stood. Its OK crossed into A10 (5 minutes, 4 mercs, entered at once). At
  A10's south edge the menu said "Go to Map", and its OK sent the squad to B10
  over the map (104 minutes). The engine's screenshot of the menu matches
  stock's box: the hatched radio button and check box, the dark grey words,
  and the popup buttons.
- Exit tile (`full_engine_coop_installed_npc_dialogue.py`): in Miguel's
  basement the click on the exit tile up to A10 (12562), the merc standing on
  13362, opened the same menu at the same place with "Go to Sector"; Cancel
  closed it, nothing was sent and the merc did not move. The squad then left
  by Miguel's own action, as in every run.
- The menu's OK on an exit tile, with the walk: its first live run found the
  walk refused, fixed and proven in 11.26b.

## 11.26b: the exit menu's OK walks the merc on stock's exit-walk route

The first live run of 11.26's OK on an exit tile (the exit-grid probe, in
Miguel's basement) showed the walk never started: the client sent an ordinary
move to the exit tile and the server refused it. In stock pathing an exit tile
is an obstacle to every route (`TRAVELCOST_EXITGRID` is 255, above
`TRAVELCOST_BLOCKED`), except the one stock plans for its own exit walk:
`JumpIntoAdjacentSector` sets `gfPlotPathToExitGrid` for the route of each merc
to the exit grid, and with it the path search (`PATHAI.cpp`) and the step's AP
cost (`Points.cpp`) take the tile's terrain cost instead.

Now:
- The menu's OK on an exit tile the merc does not stand on sends a move with a
  new flag, stock's exit walk (bit 1 of the move's flag byte; bit 0 is
  reverse; 3 is invalid). Same 79 bytes, no version change.
- The server admits it only to an exit tile, from the ground, forwards (stock:
  `SoldierOKForSectorExit` needs level 0, the walk is forward), and plans the
  path probe, the first step's AP cost and the executed route with
  `gfPlotPathToExitGrid` set for that request only, as stock does. Any other
  move still finds an exit tile blocked.
- The journal keeps the flag (MoveToGrid only; ApproachWorldObject's flags are
  unchanged).

A side effect worth knowing: where no menu can open (not a secured sector),
a click on an exit tile asks for an ordinary move, which the server refuses
because the tile is an obstacle, as stock's pathing would.

Tests:
- Native (`native_coop_move_preflight_tests`): with an exit tile on the route's
  end, an ordinary walk is refused (no path) and the exit walk is admitted,
  leaving the poisoned path-policy globals, the route and the campaign random
  stream unchanged; a backwards exit walk, one from a roof and one to a tile
  that is no exit tile are refused (`exit-walk-not-to-exit-tile`).
- Host: the intent's flag reaches the admission and the command. Codec: the
  flag byte's goldens (2 valid, 3 and 4 invalid, reverse+exit does not
  encode). Journal: the flag round-trips. Controller: `walkToExitGrid` sends a
  forward exit walk under the same gates as any move.
- Ratchet: an 11.26b block pins the flag through intent, host, admission, path
  probe, executor, journal and controller.

Installed evidence (`full_engine_coop_installed_exit_grid.py`, rewritten to
go Fatima's way: stock A10 has no surface exit grid):
- Before 11.26b the menu's OK left the merc where they stood and the server
  never took the exit (the run waited 300 s for "exit-grid traversal
  accepted").
- Now: after the seeded A9 victory the squad followed Fatima through A10 into
  Miguel's basement (the hideout traversal, 4 mercs), and Miguel read the
  letter; nobody was recruited. A click on the exit tile up to A10 (12562), the
  merc standing on 13362, opened the menu at (553,259), 260x110, with "Go to
  Sector"; Cancel closed it with nothing sent. The same click and OK then
  walked the merc 13362, 13202, 13042, 12882, 12722, 12562 onto the tile, and
  the server took the exit for the squad: "exit-grid traversal accepted to
  (10,1,0) grid 8048 with 4 mercs", the same 4 that went down. A10 was entered
  peacefully and secured again; the final return, its checkpoint and the
  shipping host's cold resume followed.
- The same run showed A10 without its trapdoor after the climb (the fixture's
  "world=4 sector=10,1,0 exits=0"; stock keeps it). That was an engine
  regression, fixed below ("A10 keeps its trapdoor"). Clients still never see
  exit grids added during play, so the basement stays one-way in co-op until
  they do.

The probe's A10 travel steps also wait out stock's arrival-quote pause lock
(`LockPauseState(15)`, about 2 s), during which the client rightly drops time
keys, and stop pressing once the server has stopped the clock: the first
exit-grid run had pressed into that lock and waited 300 s for an answer that
never came (a probe race since S5a, not a server stall).

## G1: no words on screen name a retired key

The client still showed keys that are gone:
- the command strip ended in "I: inventory" (I was retired in 11.10; ` opens
  the panel): removed, and the strip's line takes the full width;
- the turn banner's button said "End turn (T)" or "Pass (T)": the key is D,
  stock's end-turn key, which also passes an interrupt; it now says (D), as
  does the fallback screen's interrupt line;
- the loot caption said "then I, P" and "click to choose a pickup": I and P
  are gone (11.10, 11.17) and the marker at the merc's feet picks the top item
  up, so it now says "click to pick up", "click to walk here" and "click a
  marker to walk there";
- the leave prompts said "Press L again": the key is Alt+X (only the words;
  what Alt+X should do is still open).

Stale comments went with them (Q / E turning, the talk key K, the H throw
entry, F targeting), and the doc line that called Esc's stop co-op-only now
says stock's Esc stops a merc who is not standing still. A ratchet rule
forbids the old words in the three client files. No behaviour changed.

## A10 keeps its trapdoor: the map save cache appends again

Found by the 11.26b run: A10, loaded again after the basement, listed no exit
grids, so the hideout trapdoor was gone. The cause is in shared engine code,
so single player has it too.

- Leaving a sector runs stock's `SaveCurrentSectorsInformationToTempItemFile`.
  It writes the sector's blood, smell and openable records through the map
  save cache, which opened the sector's map temp file (`Temp\m_A10.DAT`) with
  `FILE_CREATE_ALWAYS` and then seeked to the end: it meant to append.
- Before 784adef44 (first in v0.9.0-alpha7) `FileOpen` never truncated, as in
  every 1.13 build. Since then it honours `CREATE_ALWAYS`, so the first cached
  write emptied the file, and every lasting record in it went too: exit grids
  added in play (the hideout trapdoor, the O3 statue route), moved, added or
  removed structures (the hideout crate, blown walls, shattered windows) and
  mine flags.
- Fix: the cache opens with `FILE_OPEN_ALWAYS`, as the other temp-file writers
  do (one token in `TileEngine/SaveLoadMap.cpp`). The load path still deletes
  the file before it re-saves through the cache, so it starts clean.
  `FileOpen` keeps honouring `CREATE_ALWAYS` for the whole-file writers.
- Stock's trait comes back with it: each save while a sector is loaded
  appends one more set of transient records. The next load applies them in
  order (the latest wins) and re-saves only the lasting ones, so the file
  shrinks again then.

Tests:
- A headless test (`ja2_headless_tests`) writes GOTO_HIDEOUT's trapdoor record
  for A10, then a record through the cache as a sector save does, and
  requires both in order. Negative control: with the old flag only the second
  is left, and the test fails.
- The exit-grid probe now requires A10, loaded again after the basement, to
  list the trapdoor down to (10,1,1). Installed run: "world=4 sector=10,1,0
  exits=1" with "exit-grid source=7887 destination=10,1,1 grid=12722" (before
  the fix: "exits=0"); the rest of the probe (the exit walk, the final
  return, the checkpoint and the shipping host's cold resume) passed as
  before.

Left:
- Clients saw only the map file's exit grids, so they could not see or click
  the trapdoor (fixed in the next section).
- Saves made since v0.9.0-alpha7 that went through the hideout have already
  lost it; this fix does not bring it back.

## Clients see exit grids added in play

The fix above keeps the hideout trapdoor on the server, but clients read exits
only from their own untouched map file, so they could neither see nor click
it: the basement was one-way for players.

- The server now replicates its loaded world's live exit-grid table in a new
  revisioned record, `coop.exitgrids` (`Multiplayer/CoopExitGrids.h`): the
  map's exits, the ones replayed from the sector's map temp file, and every one
  added or removed in play. It is a full replacement (a 48-byte header and 12
  bytes per exit, at most 4096 exits or 49200 bytes), sent to each
  campaign-ready peer once per revision, as the conversation record is. So
  reconnects and late joiners get it with no extra code.
- The capture (`Ja2/DedicatedCoopExitGrids.cpp`) only reads the table,
  through two new read-only accessors in `TileEngine/Exit Grids`. It skips the
  holes `RemoveExitGridFromWorld` leaves and lists the exits by grid. A table
  it cannot carry (too many exits, an exit outside the world) is published as
  unavailable, and clients keep their map file.
- The client binds the record to its committed world: the same session, world
  generation, sector and map size, only while its map plan is bound and no
  resync is pending. Then its one exit lookup, `ExitGridAt`, reads the
  server's table instead of the map file's. That lookup serves the exit
  cursor, the click that opens stock's "Exiting Sector" menu, the menu's OK
  walk and the exit-walk refresh. The record replaces the map file's table
  instead of joining it, so exits removed in play go away too.
- The server still decides: it checks the exit tile again when it plans the
  exit and when it routes the exit walk. A stale client view can at most show
  a cursor for a frame.
- The record is about 48 KB, so it never sits on a stack: the runtime keeps it
  in members, and the client heap-allocates its record and decode scratch and
  swaps them on acceptance.

Tests:
- `coop_exit_grids_tests` (new, in the ASan lists): the wire layout byte by
  byte, the largest table at 49200 bytes, every malformed record refused, each
  field of the binding, the lookup, and the ledger's revisions.
- `native_coop_exit_grid_tests`: the capture on a live table. It checks the
  destinations, that a removed exit's hole is skipped, that an exit added out
  of grid order is still listed by grid, that an exit outside the world marks
  the table unavailable, and that no world is named when none is loaded.
  Negative control: without the sort and the hole skip, two checks fail.
- Ratchet: the capture must not name the table's mutators or include Text.h.
  It also pins the publish on both campaign publish lines, the listener's and
  the transport's size checks, the client's forward-only swap, the view's
  binding and `ExitGridAt`'s use of the table.
- The exit-grid probe, after the climb up: both clients' `EXIT_GRIDS` views
  are bound and list the trapdoor. A click on it opens stock's exit menu, and
  the OK walks the merc onto it and takes the squad down to the basement
  again. The final return, the checkpoint and the shipping host's cold resume
  follow. The squad climbs up onto the tiles in front of the trapdoor on the
  screen, so first each merc that could cover it steps aside (its owner's
  MOVE), as a player would; otherwise the click selects a merc.
  Installed run: the server published "exit grids r9 world=4 sector=10,1,0
  exits=1", and both clients' views showed revision 9 with exit 7887 to
  (10,1,1) grid 12722. The merc walked 7729, 7888, 7887 and "exit-grid
  traversal accepted to (10,1,1) grid 12722 with 4 mercs" followed. The rest
  of the probe passed as before. A10's map file has no exit grid (the
  server's first A10 record, r4, lists "exits=0"), so before this slice a
  client read no exit at 7887 and the click had nothing to open.

Left: clients still draw the map file's structures, so the moved crate, the
trapdoor graphic, blown walls and the like do not show on them.

## A crash in the basement keeps the hideout's crate and trapdoor (G2)

Stock edits A10 for the hideout in the fade-out down to the basement
(`DoneFadeOutActionBasement`). With A10 unloaded, it moves the crate off the
trapdoor tile (7887) to its final tile and shows the trapdoor. The co-op server
made those edits only after it had moved the squad to the basement, which is
after the checkpoint it takes on the way down. Until the next checkpoint, a
crash or a kill in the basement resumed from one whose A10 still had the crate
on the trapdoor. The trapdoor's exit grid is added before that checkpoint, so
it survived: clients showed the exit and its click opened stock's menu, but
the merc's walk ended one tile short and the squad could not go down again.

- The server now makes stock's edits right after it unloads A10 for the
  descent, before the world drain and the checkpoint that follow. The unload
  runs once per return, so the edits do too. The relocation to the basement
  now only marks Carlos's welcome as due.
- No new state is saved: the edits go to A10's map temp file, as before, and
  the checkpoint carries that file.

Tests:
- Ratchet: the hideout rule now pins the edits between the return's unload and
  the drain and checkpoint, and the welcome after the relocation. A new count
  rule allows exactly one call of `ApplyDedicatedCoopHideoutSurfaceChanges` in
  the runtime. Negative controls on copies of the tree: the old order (the
  edits after the relocation) fails the hideout rule, with all 6 errors
  from it; a second call after the relocation fails only the count rule
  ("found 2 calls").
- The test host (`full_engine_coop_installed_entry`) reports A10's surface
  once for each world it loads there: "hideout surface world=N entry=7887
  crate-at-entry=… crate-at-final=… trapdoor=…". It reads the world's structure
  lists for the mod settings' crate and trapdoor tiles.
- A new probe, `full_engine_coop_installed_hideout_resume.py`, plays the
  opening up to Fatima leading the squad down to the basement. It requires
  the crate on 7887 before the descent and the descent's checkpoint. Then it
  kills the server in the basement, halts the clients and requires that no
  newer checkpoint was taken. It resumes the server (the test host in
  `plain-resume`, so nothing is seeded), reconnects both clients and enters
  A10 again from the map. A10 must have the crate on its final tile and the
  trapdoor shown, and the trapdoor must take the squad down again, as in the
  exit-grid probe. Then the server is stopped gracefully in the basement.
  Installed run: "checkpoint 3 taken on the way"; after the resume the server
  reported "hideout surface world=1 entry=7887 crate-at-entry=0
  crate-at-final=1 trapdoor=1". Both clients listed exit 7887 to (10,1,1)
  grid 12722, the merc walked onto 7887 and "exit-grid traversal accepted to
  (10,1,1) grid 12722 with 4 mercs" followed.
- Negative control: with the edits moved back after the relocation, the same
  probe failed. The resumed A10 reported "crate-at-entry=1 crate-at-final=0
  trapdoor=0". Both clients still listed the exit at 7887, but the merc's
  walk ended at 7888 and the server never accepted the exit.
- The exit-grid probe (no crash) passed again after the trapdoor steps moved
  into a helper both probes share: A10, loaded after the basement, reported
  "crate-at-entry=0 crate-at-final=1 trapdoor=1", and the merc walked 7729,
  7888, 7887 down again.

Left:
- A hideout descent the server abandons (a contested sector, or a replan that
  no longer matches) keeps the exit grid; the surface edits are made when A10
  is left, also after the server was stopped in between.
- Clients still draw the map file's structures, so the moved crate and the
  trapdoor graphic do not show on them.

## 11.27a: conversations in stock's talk panel

Before, an open conversation showed as one HUD line at the top of the
tactical view (the NPC's name and the subtitle, wrapped over two lines), and
the player who could answer chose with the keys 1 to 5 and Esc, which a hint
line named. Stock shows its talk panel (`Tactical/Interface Dialogue.cpp`)
and answers with the mouse. Now both clients draw stock's panel while the
server's conversation is open:

- **Where.** As `InitTalkingMenu`: centred on the top corner of the NPC's
  tile on this player's screen when the conversation opens, and kept there
  while the camera moves. The panel stays on the screen (the right edge is
  checked first, then the left), below the view's top and above the bottom
  panel (that check runs last and wins). The NPC's tile comes from the
  client's snapshot; when this player does not see the NPC, the merc's tile
  is used, else the view's centre. Stock's own `ConvertGridNoToXY` and
  `CellXYToScreenXY` place it.
- **What.** Stock's pictures and layout: `talkbox1.sti` for the panel, the
  NPC's big face (frame 0 of `FACES\b<index>.sti`, `IMPFACES\` for an IMP,
  `FACES\placeholder.sti` when the file is missing), the nickname in
  `MILITARYFONT1` colour 33, the six words (Come Again?, Friendly, Direct,
  Threaten, Give, Recruit) black with the military shadow, or white with the
  default shadow under the mouse, and Done (`talkbox2.sti` frame 3, frame 4
  while held), drawn as the button system draws it. The words are stock's
  own (`zTalkMenuStrings`, `zDialogActions[0]`); the panel's files do not
  include `Text.h`.
- **While a line is spoken.** Stock's busy look: the shade over the menu,
  the rows unlit and Done disabled (its picture, word and shade). The
  subtitle stands in a basic merc popup box 200 wide beside the panel:
  below it, else left, else above, else right, worked out for each line.
- **Who may use it.** The player who may answer (the initiator, or the
  merc's owner when native gameplay opened the conversation) gets the rows
  and Done once the line is spoken. The other player sees stock's busy look,
  so nothing looks clickable, and no new words were added; after 60 seconds
  without an answer Done works for them too (see "A talk panel that nobody
  could close").
  In an NPC-to-NPC scene the rows stay shaded (the server accepts only
  leaving there) and Done works for every player with mercs.
- **Input.** While a conversation is open the panel takes every key and
  click, as stock's screen region does. A row answers when the left button
  is released over it, wherever it was pressed (the mouse system sends the
  release to the region under the mouse). Done answers when released where
  it was pressed, as stock's buttons do, and Esc when released, as
  `HandleTalkingMenuKeys` does. Come Again?, Friendly, Direct, Threaten and
  Recruit send stock's approaches through the existing `Converse` intent.
  Give (for an NPC who deals in nothing) leaves the conversation and then
  opens the talking merc's inventory panel, as stock's does.
- **Around it.** When a panel opens, the door menu, any action cursor (fire,
  melee, throw, aid), the first-aid selection and destination entry close,
  as stock's `EraseInterfaceMenus` closes its menus. The cursor is stock's
  arrow everywhere. No hover picks a cursor, locks a target, labels an actor
  or asks for a preview. The message lines hide
  (`HideMessagesDuringNPCDialogue`).

The server does not change: the record, the intents and their checks are
those of Phase 2.1.

Tests:
- The panel's rules are a pure header
  (`Ja2/FullEngineCoopClientTalkPanelPolicy.h`) with stock's numbers, each
  next to its `#define` name, tested in
  `full_engine_coop_client_cursor_policy_tests`: the placement and which
  check wins, the mouse regions (both corners inside; the three rows of
  pixels between rows answer nothing), all eight answerable, speaking and
  NPC-to-NPC cases, and the subtitle box's side and place for each side.
- Ratchet: the policy's numbers, clamp order, subtitle order and row table;
  the renderer's pictures, face files, drawing order, colours, shade, popup
  box and disabled Done; the Screen's input order (the panel right after the
  message boxes), its row, Done and Esc rules, stock's words and the arrow;
  the hidden message lines; the test client's report. Forbidden: the old
  hint words, the 1-5 keys, the HUD lane, and the test client's key verb.
- The test client's `CONVERSATION` reply now carries the drawn panel: its
  box, name, face file, busy look, the six rows (word, box, enabled, lit),
  Done and the subtitle box. Its `CONVERSATION_INPUT` key verb is gone: the
  probes click the panel with `MOUSE_AT` and `CLICK` and press Esc with
  `TACTICAL_KEY`.
- The NPC dialogue probe answers every conversation on the panel, and now
  gives Enrico's letter the stock way: it talks to Fatima, clicks Give, and
  in the inventory that opens takes the letter and clicks her with it.
  Before it leaves the basement it lets Ira's last panel close (see below).
  The exit-grid probe and the campaign driver share these steps.

Installed evidence (`full_engine_coop_installed_npc_dialogue.py`, 1366x768;
kept in `coop-artifacts/runs/1127a-talk-panel`):
- Client B talked to Fatima from 46 tiles away (stock's walk-up) and left
  with Esc on the panel.
- Client A's click on Fatima opened the panel on both clients at
  (578,248)-(789,380), with "Fatima" and her face `FACES\b101.sti`. Once
  "Why are you here?" had been said, A's panel offered its rows and Done; B's
  kept stock's busy look, and B's click on Friendly sent nothing. The
  engine's screenshots of both panels match stock's panel.
- A's click on Friendly brought her reply. While it was said, both panels
  showed the busy look with the subtitle box below the panel, at
  (583,380)-(783,439). A's Done closed the panel on both clients.
- Give: A talked to her again and clicked Give (row 4, (680,326)-(775,338)).
  The panel closed on both clients, the talking merc's inventory opened on A
  only, and A gave her the letter with the item cursor: "Hmmm... A letter
  from Enrico Chivaldori. He has not forgotten us...".
- In the basement, Miguel's NPC-to-NPC scene showed shaded rows and an
  enabled Done (`FACES\b57.sti`), and a player's Done closed it.
- After Ira joined, her last line ("I'm afraid my marksmanship is a little
  weak for a soldier. ... I'll lead the way.") kept the panel up until stock's
  leave-hideout action closed it and took the squad up to A10; the run went
  on to A9 as before.
- The first run of this step failed in the basement: it looked for the exit
  cursor right after Ira joined, and under her open panel the client showed
  stock's arrow for the whole ten seconds it waited. The old client showed
  the exit cursor over an open panel; stock does not. So the leave-hideout
  action does not follow the recruitment at once, as 11.26 read the log: it
  comes when her last line has been said, which took over ten seconds here.
  The probe now waits for that panel to close first.
- The exit-grid probe, which shares the steps up to the basement, passed
  with the same Give: row 4 at the same place, the inventory opened on the
  acting client only, the letter taken.

Negative controls:
- Ratchet, on a copy of the tree: with the clamp's x checks swapped, Done
  answering without its press, and the old key verb named in the test
  client, the ratchet reported all three.
- Probe: with a client whose approach rows answer nothing (Esc and Done
  unchanged), the NPC dialogue probe failed at A's Friendly: "client-a: the
  command neither completed nor was refused". B's Esc from afar, both panel
  checks and B's refused click had passed before it.

Left (11.27b and later):
- A dealer's Give (buy and sell), and stock's ten-second wait of the NPC
  after Give.
- A click on the name (stock's "who are you"), a click on the panel or the
  subtitle to cut a line short, and Backspace. Stock's Esc also closes the
  panel while the last line is still being said (its queue is empty); here
  Esc and Done wait until the line has been spoken.
- The face does not blink or talk, Elliot's moods are not shown, and a
  player who does not see the NPC gets the placeholder face: the record does
  not carry the face yet.
- The item pointer is not dropped when a panel opens (stock's
  `CancelItemPointer`).

## 10.6c: the client's own stock lines and UI message

A click the client answers by itself, without asking the server, now gets
stock's whole answer. So far that is a click on the no-exit arrow at a map
edge (1.3). Stock answers it in `HandleCheckForExitArrowsInput` with
`ScreenMsg(FONT_MCOLOR_LTYELLOW, MSG_UI_FEEDBACK, ...)`, which in tactical
does two things: `TacticalScreenMsg` adds the line to the message lines, and
`MapScreenMessage` shows it as the UI message (`BeginUIMessage`). The client
used to show the text in the secured-sector hint for four seconds instead.

- The line: the client keeps its own lines (`FullEngineCoopClientLocalMessages`
  in `Ja2/FullEngineCoopClientMessageLogPolicy.h`, the newest six, stamped on
  the lane's clock) and the 10.6 lane draws them with the server's lines in
  the order they arrived, under the same rules: ten seconds each, six lines
  at most, newest lowest. Stock's yellow (colour 144) and priority 4
  (`MSG_UI_FEEDBACK`). A line from the client has no server sequence (0);
  on a tie with a server line it counts as the newer.
- The box: stock's UI message, prepared as `InternalBeginUIMessage` does
  (a merc popup box 200 wide with margins and the stop icon), centred
  across the screen 150 px from the top over a shaded backing, gone after
  stock's `CalcUIMessageDuration` (1000 ms and 50 more per character). A new
  message replaces the one shown. As in stock's real-time input, a left
  click on the world while it shows only removes it.
- The three edge refusals use it: "You can't leave the sector from this
  side.", "%s is too far away." with the selected merc's name, and for
  co-op's rule that the whole squad leaves together, the stock text of the
  exit menu's help ("All of your mercs must be in the vicinity in order to
  allow the squad to traverse."; a line break became a space in the lane).
  The hint's notice and the observation's `notice` field are gone.
- The server is unchanged.

Unit tests: `coop_message_log` (the client's line keeps its colour and
priority, line breaks become spaces, long text is cut, empty lines are not
kept; the merged view orders by arrival, breaks a tie toward the client's
line, ages and caps both lists together, and shows the client's lines with
no server line).

Installed evidence (`full_engine_coop_installed_map_edge.py`, extended):
- A9's north edge, the edge of the world: a click on the no-exit arrow put
  "You can't leave the sector from this side." in the lane with colour 144
  and priority 4, and stock's box with the same text at (555, 150), 255 by
  46 (the stop icon and margins widen stock's 200), centred on the
  1365-pixel screen. The next click only removed the box: no second line,
  nothing armed or sent.
- A9's east edge with the squad away: a click put "Vinny is too far away."
  in the lane and the box; left alone, the box went 2.2 s after the probe
  first saw it (stock's time for that line: 2.1 s).
- The run then crossed to A10 and B10 as before.

Negative controls:
- Ratchet, on a copy of the tree: with the old `EdgeNotice` back, a tie
  going to the server's line, the box at y 100 and the click rule removed,
  the ratchet reported all four.
- Probe, with two broken clients: one whose refusal adds no line failed at
  the north edge ("the message lane never showed stock's refusal; the
  client's own lines were []"); one without the click rule failed with
  "stock's UI message was still up after 2 seconds" (the second click was
  taken as another refusal and started the box again).

Left:
- Stock's other refusals for that click (a robot without its controller,
  escorted characters, turn-based mode) need state the client does not
  have; co-op refuses them on the server.
- Lines the server's stock prints as `MSG_UI_FEEDBACK` still never reach a
  client (10.6 observes `MapScreenMessage`, which turns them into the
  server's own UI message), and stock's skull message
  (`MSG_SKULL_UI_FEEDBACK`) has no client side yet.
- With the inventory open, stock's item cursor click also only removes the
  box (`HandleItemPointerClick`); the client's inventory clicks do not.

## 11.28: stock's action cursor per item, the throw at a soldier, the red aid cross (client)

The action cursor (11.1) guessed from the hand item's class: any gun fired,
any blade or fist struck, any grenade, thrown item, throwing knife or
launcher threw at a tile, any medical kit treated. Stock decides in
`GetActionModeCursor` (`Tactical/UI Cursors.cpp`): first the weapon mode,
then the item's own cursor (`Item[].ubCursor`). The client now does the same,
as far as a co-op action takes the result (`FullEngineCoopClientHandActionKind`
in `Ja2/FullEngineCoopClientPresentationInventoryNative.cpp`):

- An attached grenade launcher's modes (`WM_ATTACHED_GL`, `_BURST`, `_AUTO`)
  and an underbarrel gun's modes keep the gun's target cursor. Stock shows
  the trajectory cursor for the launcher, but co-op's aimed-fire command
  takes those modes and gives stock's `HandleItem` the launcher, as stock's
  click does, so the gun's cursor is the one that works.
- A bayonet (`WM_ATTACHED_BAYONET`) gets no cursor. Stock shows the knife,
  but co-op's melee command takes only a blade or a fist in the hand. See the
  server gap below.
- Otherwise the item's own cursor: the target cursor for a gun, the knife or
  punch cursor for a blade or fist, the toss cursor for a grenade or thrown
  item, the trajectory cursor for a launcher (a grenade launcher or mortar;
  both are the throw command's two kinds), the aid cursor for a medical kit.
- A throwing knife and a rocket launcher have the gun's target cursor, as in
  stock (since "Rocket launchers and throwing knives").
- No cursor where stock's cursor leads to an action co-op does not have yet:
  a camera, a blood bag, a splint, an item stock applies to others (drugs,
  canteens, gas masks, camouflage, clothes, bombs).
- The Shift+right-click unload (11.18) asks its own question, stock's
  `IC_GUN` (`FullEngineCoopClientItemIsGun`).

A throw at a soldier: stock's `UIHandleMercAttack` aims a throw at the soldier
under the cursor, on that soldier's level, and at the clicked tile otherwise.
The client did only the latter, so a click on an enemy's body aimed at the
tile drawn behind the body (in the installed run, 6450, the tile just above
the enemy's 6611 on screen). Now
the throw click aims at the hovered soldier's tile and level, else at the
clicked tile on the level in view. The controller's
`throwAt` takes the level and still refuses the thrower's own tile on either
level. The typed throw entry (`beginThrowEntry`, `submitThrow`), unused since
11.1, is gone.

The red aid cross: stock's `HandleAidCursor` shows `CURSOR_CROSS_ACTIVE` over
any soldier while the aid cursor is up. The client's cursor policy has a new
last cursor, `AidActive`, chosen when a soldier is drawn under the mouse and
the medic stands on the ground.

The server is unchanged. Checked while reading it: the aimed-fire command
admits an attached launcher's modes only with a grenade loaded (`EnoughAmmo`
checks the attached launcher's ammunition in those modes). Found while
reading it, not fixed here: in bayonet mode the same command would stab
whoever stands on the target tile at any distance (`FireWeapon` treats the
mode as `IC_BLADE` and `UseBlade` does not check range). The client never
sends it now; the server should refuse the mode in that command.

Unit tests:
- `native_coop_inventory_capture` (it links the game's item table): a gun in
  normal and auto mode, an attached launcher's and an underbarrel gun's modes,
  a bayonet, a throwing knife, a rocket launcher, a grenade launcher, a
  grenade, a thrown item, a blade, brass knuckles, a medical kit with and
  without drug effects, a splint, a canteen, a bomb, a misc item with a toss
  cursor, no item; and the unload's gun test.
- `full_engine_coop_client_controller`: a soldier on a roof is thrown at on
  the roof, a tile on the ground, never at the thrower's own tile on either
  level, and no third level.
- `full_engine_coop_client_cursor_policy`: the red cross over a soldier, the
  plain cross without one, no red cross without the aid cursor, the plain
  arrow over the panels; the throw cursor from the renamed input.

Installed evidence:
- `full_engine_coop_installed_grenade.py --mouse` (new option): the owner
  chose the thrower on its TEAM face, right-clicked free floor for the throw
  cursor and left-clicked enemy 263:10's body at (683, 32). The test host,
  which now reports the thrower's stock target when the grenade is in the
  air, logged grid 6611 on level 0: the enemy's tile. The grenade exploded at
  5651 (stock scatter); both clients showed one grenade gone.
- `full_engine_coop_installed_self_aid.py` (extended): with the kit in hand,
  the owner chose the merc on its TEAM face and right-clicked free floor:
  stock's cross; over the merc: the red cross; back on the floor: the cross;
  Esc: the walk cursor. Then the self-aid ran as before.

Negative controls:
- Probe, with two broken clients: one that always aims at the clicked tile
  failed with "the click on the enemy's body did not aim at the enemy's tile
  6611 (level 0): grid 6450" (the tile under the body's centre); one without
  the red cross failed with "the tactical view showed cursor 8, not 29".
- Ratchet, on a copy of the tree: the Screen's throw at the clicked tile, the
  policy without the red cross, the controller's ground-only throw, the old
  item-class guess in the test client and a toss cursor for any item class;
  the ratchet reported all five.
- Unit: the old guess for throwing knives and any toss cursor failed two
  native checks; the policy without the red cross and the controller's
  ground-only throw each failed their test.

Left:
- Stock's red throw cursor (`CURSOR_BAD_THROW`: out of range or no path) and
  the throw's arc need the server's throw preview (10.11).
- Stock's other action cursors (bomb, wire cutters, handcuffs, camera,
  blood bag, splint, applying an item to others) wait for their actions.
- The bayonet gap on the server, above.

## Strategic map S6a: stock's filter buttons (Towns and Teams)

Stock's strategic map has six filter buttons (`Strategic/Map Screen Interface
Border.cpp`): Towns, Mines, Teams, Militia, Airspace and Items, with the keys
W, M, T, Z, A and I. The co-op client drew none of them. Its map always showed
the squads and never the towns' names.

The client now draws all six buttons at stock's places
(`InitMapBorderButtonCoordinates`): on the map's frame, or inside the bottom
panel in the 1280x720 layout. Each button shows its filter's off or on picture
from `map_border_buttons.sti`. The filters are each player's own view, as in
stock, so nothing goes to the server
(`Ja2/FullEngineCoopClientMapFilters.h`). A session starts at stock's new-game
defaults (`InitMapScreenFlags`): Towns and Teams on, the rest off. The
filters stay as set across map visits in the same session and reset when a
new session starts.

The rules are stock's toggles:
- Towns on turns Mines and Items off; Mines on turns Towns and Items off.
- Teams on turns Militia and Items off (`TurnOnShowTeamsMode`); Militia on
  turns Teams and Items off.
- Items on turns every other filter but airspace off.
- Airspace cycles from normal to airspace, then to coloured SAM sites, then
  back. Its first two presses turn Towns, Mines and Items off.
- Turning a filter off turns nothing else on.
- Items on and the airspace presses end a route being plotted, as stock's
  `AbortMovementPlottingMode` does.
- A click on the map starts a merc's route only with none of Items, Militia
  or airspace on (stock's click opens the items, gives militia orders or
  plots the helicopter then), and it turns Teams on. A plot from the team
  list's destination column also turns Teams on and airspace off
  (`MakeMapModesSuitableForDestPlotting`), and the pre-battle panel turns
  Teams on as it opens.

The keys are stock's lower-case letters with stock's modifier rules
(`GetMapKeyboardInput`): t, m and i with any modifier, z without Ctrl, and w
and a without Alt or Ctrl. Over the pre-battle panel stock's a is
Autoresolve, which co-op does not offer there, so it does nothing. Stock's
buttons act on the press, so the client's do too.

Two filters work in this slice:
- Towns on draws stock's town names (`ShowTownText`, `DrawTownLabels`): each
  name centred on the town's point, in `MAP_FONT` up to 800x600 and
  `FONT14ARIAL` above, in stock's light green. It also draws the grey lines
  around each shown town (`BlitTownGridMarkers`). The Screen passes stock's
  `pTownNames`, so the map code stays free of `Text.h`.
- Teams off hides the squads' boxes and the arrows of squads between sectors
  (stock's `ShowTeamAndVehicles`, the only thing stock's Teams flag gates). It
  also hides the routes the client draws for every travelling squad. The
  route being plotted stays, as stock's plot does.

Mines, Militia, Airspace and Items showed data the client did not have in
this slice, so their buttons were hatched. Militia came with M1b; the other
three with "Strategic map: what the team knows of the country" below.

Test client: `MAP` reports the filters' state (airspace as 0, 1 or 2), each
button's region, the frame drawn and whether it was hatched, and the layers
last drawn (squad boxes, arrows, routes, town names). `MAP_KEY` takes T, W,
M, Z, A and I.

Unit tests (`full_engine_coop_client_campaign_action_input`): the defaults,
every toggle and what it turns off, Items, the airspace cycle, the plot
starts, which clicks may plot, the pre-battle panel, the button pictures, the
keys with their modifiers, and a new session. The probe's helpers
(`test_full_engine_coop_installed_map_filters.py`) check the probe's filter
order, pictures and hatching against the client's sources.

Installed evidence: `full_engine_coop_installed_map_filters.py` at 1366x768,
640x480 (`--client-resolution 0`) and 1280x720 (`--client-resolution 4`).
After the starter victory at A9:
- Both clients drew the defaults: frames 14, 4, 12, 8, 2, 1 (Towns and Teams
  on), the four other buttons hatched, four squad boxes at A9 and 10 town
  names. Tixa and Orta stay hidden, as in a new stock campaign.
- Client A's press on the Teams button (761, 628 at 1366x768; 397, 341 at
  640x480; 933, 621 at 1280x720) drew frame 3 and no boxes, arrows or
  routes. Client B's map kept its four boxes.
- A second press brought the boxes back. W hid the town names and showed
  them again. M and a press on the hatched Items button changed nothing.
- With Teams off (T), a click on A9 started the squad's route and turned
  Teams on (four boxes). A right click cancelled the plot.
- Screenshots at all three resolutions show the buttons in stock's places
  (the 1280x720 ones in the bottom panel's two rows), the hatching, Teams'
  raised off picture, and the green names inside grey town lines.

Negative controls:
- Probe `--miss-button`: the press lands one pixel left of the Teams button,
  and the probe fails ("the Teams button did not turn the filter off").
- Probe with a broken client whose map ignores Teams: the probe fails with
  Teams off, frame 3 drawn, and still 4 boxes.
- Ratchet, on a copy of the tree: a Militia toggle that leaves Items on, the
  Screen's map click without turning Teams on, the travelling routes drawn
  with Teams off, and stock's `fShowTownFlag` in the panel. The ratchet
  reported all four.
- Unit: a Militia toggle that leaves Teams on failed nine checks (the
  toggles, the airspace cycle that follows them, and both plot starts).

Left:
- Stock keeps the filters in its save. The client keeps them only while it
  runs, so a restarted client starts at the defaults again.

## Strategic map F2: stock's three squad-box colours

Stock's map draws a box per merc in each sector (`ShowTeamAndVehicles`, `Map
Screen Interface Map.cpp`) in three colours: yellow for mercs on duty in a
squad (`ShowOnDutyTeam`), dull yellow for mercs on an assignment
(`ShowAssignedTeam`) and white for vehicles (`ShowVehicles`). The client drew
a yellow box per member of each squad group. A merc on an assignment is in
no squad group, so that merc had no box at all.

The client now draws the boxes from the replicated team, with stock's rules
(`Ja2/FullEngineCoopClientMapSquadBoxes.h`):
- Yellow: a merc in a squad (an assignment below `ON_DUTY`) or riding a
  vehicle that is not the helicopter.
- Dull yellow: a merc on an assignment from `ON_DUTY` on, except riding a
  vehicle, in transit, a prisoner, on a mini event or in rebel command. A
  spy (concealed or gathering intel) shows on the surface, where stock keeps
  a spy 10 levels down.
- White: one of the team's vehicles.
- No box for the dead or for anyone between sectors (their squad's arrow
  shows instead).
- Per sector stock's order: yellow, then dull yellow, then white. Each kind
  draws a 10x box per ten and then a box per one, and stock draws nothing
  from the 30th place on.

The frames and the place limit are stock's defines (`SMALL_YELLOW_BOX`
and the rest, `MERC_ICONS_PER_LINE`, `ROWS_PER_SECTOR`), which the ratchet
checks in stock's file. The helicopter is left out by its vehicle type
(`HELICOPTER`, checked at compile time). Stock compares the vehicle's id,
which is the same vehicle in stock's data. The arrows of squads between
sectors still come from the groups.

The test client's `MAP` reports the boxes drawn per colour
(`drawn_box_kinds`).

Unit tests (`full_engine_coop_client_campaign_action_input`): each rule's
edges (`ON_DUTY` itself, a car's rider, the helicopter's rider, the car, the
dead, in motion, transit, prisoner, mini event, rebel command, underground,
the two spies, a non-spy 10 levels down, no sector), another level, an
unavailable team, the 10x boxes, the places running on across the kinds,
and the 30-place limit.

Installed evidence: `full_engine_coop_installed_assign_menu.py` (extended).
After the starter victory at A9 the map drew `[4, 0, 0]` (four yellow boxes).
After stock's Train > Practice order, both clients drew `[3, 1, 0]`: three
yellow and the practising merc's dull yellow box. The map-filters probe
still drew four boxes at A9 with Teams on and none with Teams off.

Negative controls:
- Probe with a broken client whose counter skips assignments: after the
  order the map drew `[3, 0, 0]` (the practising merc vanished, as with the
  old group boxes), and the probe failed.
- Ratchet, on a copy of the tree: a prisoner counted as assigned, stock's
  dull yellow define changed, the old group count in the map, and the Screen
  without the team. The ratchet reported all four.
- Unit: a prisoner counted as assigned failed two checks.

Left:
- Enemies in a sector (stock's `HandleShowingOfEnemyForcesInSector`, after
  the team's boxes) need replicated enemy knowledge.
- Stock hides the battle sector's boxes while the player hovers a retreat
  in the pre-battle panel (`gfDisplayPotentialRetreatPaths`). Co-op's panel
  has no retreat yet.
- Mercs in the helicopter show in its icon in stock; co-op has no helicopter.

## Server: a gun in the bayonet mode is no gunfire (the gap found in 11.28)

With a bayonet fitted, stock's mode cycle offers `WM_ATTACHED_BAYONET`. In
that mode stock's `FireWeapon` turns a shot into a blade attack
(`usItemClass = IC_BLADE`), and `UseBlade` strikes whoever stands on the
target tile without checking the distance. The attack's price is the
blade's: `usedWeaponNumber` returns the bayonet in that mode, so
`CalcTotalAPsToAttack` prices the walk to a tile next to the target and the
stab. Co-op's aimed fire and its fire at a tile take the gun in the hand, so
they accepted the mode wherever that walk was affordable: within a few tiles
in turn-based combat, and at any distance in real time, where `EnoughPoints`
counts no AP. The merc then stabbed from where it stood, and the server's
attack tracker, which expects a shot from the hand gun, failed the session
("native attack struck with a different weapon or actor"). A modified client
could end everyone's game that way; the shipping client never sends it,
because since 11.28 it offers no cursor in the bayonet mode.

Now both resolvers refuse the mode: `ResolveAimedFirearmAttack` and
`ResolveAuthoritativeFireAtTile`, each used at admission and again at
execution. The shot preview's "possible" uses the same check, so it says no
in the bayonet mode. The client is unchanged.

Installed evidence: `full_engine_coop_installed_bayonet.py` (new). In the
untouched starter battle, on the player's turn, the test host gave every merc
a loaded gun from the game data (item 12) with a blade from the game data
(item 37) fitted through the stock attach, set to the bayonet mode (9)
through the stock mode change. It put merc 0:1 two tiles from enemy 263:10
(grids 6291 and 6611), with the tile between them free. The owner, through
the shipping controller:
- the aimed fire at the enemy: `Rejected`, `GameplayRejected`;
- the fire at the enemy's tile: the same;
- for 1.5 s after each, on both clients: 100 AP, 30 rounds, the enemy's life
  50;
- one stock mode change: applied, single (0);
- the same aimed shot: applied, one round spent on both clients (AP 100 to
  68).

Negative controls:
- Probe with a host built without the two refusals: the server accepted the
  aimed fire and exited with code 2, "co-op runtime failed: invalid state;
  stage=tactical.attack; reason=native attack struck with a different weapon
  or actor"; the probe failed. An earlier version of the probe chose the
  nearest enemy, 11 rows away. The unfixed host refused that too, because
  the blade's walk there was more than the merc's points, so that run proved
  nothing. Hence the placement two tiles away.
- Ratchet, on a copy of the tree without both refusals: the ratchet reported
  both resolvers.
- The probe's helpers have unit tests (`test_full_engine_coop_installed_bayonet.py`):
  the seed and placement lines, the arming check on both clients, the tile
  distance and the choice of exactly the placed pair.

Left:
- A bayonet attack has no co-op action. Stock attacks with the bayonet
  through the knife cursor; co-op's melee takes only a blade or a fist in
  the hand.

## Slice 8, part 1: sgp draws stock's cursor decorations (no client change yet)

Stock's tactical cursor carries numbers: in turn-based combat the AP cost of
the move or the shot, and while aiming the chance-to-hit bar. Stock's
`DrawMouseText` and `DrawChanceToHitBars` (`Utils/Cursors.cpp`) write them
into the cursor's 64 x 64 mouse buffer from the legacy blit hook, reading
the tactical globals. The co-op client selects its cursor through
`SetPresentationCursorFromDatabase`, which never calls that hook, so its
cursor shows no numbers. Slice 8 draws them from the server's previews
(design: `coop-artifacts/designs/hud-part1.md`). This first part adds the
drawing, with no client change yet:
- `GetPresentationCursorBox` gives the box and hotspot of the database
  cursor that `SetPresentationCursorFromDatabase` last drew.
- `DecoratePresentationCursor` prints a text with stock's font calls and
  centring (`FindFontCenterCoordinates` in the box, or on a point, as the
  walk number) and writes stock's bar pattern. Every pixel is clipped to the
  cursor's box. It saves and restores the font settings and dirties the
  cursor.
- Both work only over that database cursor. Every selection clears a flag
  first: a held item, no cursor, the legacy selector, the wait cursor's
  blank delay. Only the presentation path sets it, once the whole picture is
  in the buffer. They never call the blit hook or read a tactical global.
- `CursorStateModel::ChanceBarColors` gives stock's six bar colours for a
  chance. The ratchet ties them to the six `FROMRGB` lines of
  `DrawChanceToHitBars`, so the two cannot drift apart.

Tests (`platform_legacy`): a 35 x 35 indexed cursor and a one-glyph font in
the real font manager; the mouse buffer is compared pixel by pixel:
- the box is the cursor's own (17, 17, 35, 35), without the roof offset;
- text centred in the box and text centred on (34, 34) land where stock's
  centring puts them, in the given colour, and only one pixel of the corner
  glyph stays inside the box;
- the caller's font settings, clip rectangle and roof offset come back;
- two bars draw stock's pattern; the corners keep the cursor's pixels (one
  transparent, one opaque); the second bar is cut by the box;
- nothing is drawn before a selection, for a malformed decoration, or over
  a held item, after a failed or blank selection, or after the legacy
  selector; text in an unloaded font is skipped; the overlay hook is never
  called.

`utils_cursor_state_model` checks the colours at chance 0, 50, 99 and above.

Negative controls:
- Platform test, four mutations, each failing the expected check: clipping
  at 64 x 64 instead of the box (text and bars), no font restore (text), a
  held item keeping the flag (selection), a call to the blit hook
  (selection).
- Ratchet, on a copy of the tree: the hook called in the decoration, a held
  item keeping the flag, and stock's colour formula changed. The ratchet
  reported all three.

## Slice 8, part 2: which decoration the cursor shows (pure policy)

`Ja2/FullEngineCoopClientCursorDecoration.h` decides what the client's
cursor carries, from the server's move and shot previews instead of stock's
tactical globals. It follows stock's `DrawMouseText`, `DrawUICursor` and
`HandleActivatedTargetCursor`, with the design's recommended choices:
- A number only in turn-based combat.
- The walk and the run cursor show the move's cost on stock's point (16,14).
  The move is priced only for exactly the hovered tile.
- The locked target shows the shot's cost centred, priced for exactly the
  locked shot.
- A cost above the merc's points flashes as stock's does: white for 150 ms
  (`CURSORFLASH`), near-black (palette 141) for 500 ms (`INVALID_AP_HOLD`),
  round again. A number shown as affordable restarts the cycle; frames
  without a number do not. Stock flashes the shot's cost only at aim 0,
  because its aim never passes what the merc can afford; the client's aim
  can, so it flashes at any aim (D3).
- One chance bar for a single shot with the player's `TOPTION_CTH_CURSOR`,
  in both modes (D6), smoothed as stock's `gbCtH[0] = (gbCtH[0] + chance) / 2`.
  No bar in burst or autofire, which would need a chance per bullet (D4).
  The smoothed value waits while the bar is hidden, as stock's does.
- Every other cursor shows nothing, even when a preview is ready.
- The colours (208, 141), the timings and the point are stock's; the Screen
  will check the colours against `Font Control.h`.

The header includes only `<cstdint>` and the cursor policy header.

Unit tests (`full_engine_coop_client_cursor_policy`): the walk and run
point, real time (no number, the target's bar stays), unpriced, the flash at
0, 149, 150, 649, 650, 799 and 800 ms, the phase kept over ten bare frames
and restarted by an affordable number, the target centred and flashing, the
bar's smoothing rising (31, 47, 55, 59, 61, 62, 62) and falling (81, 72, 67,
65, 64, 63), no bar with the option off or in burst, every other cursor
bare, a reset, and stock's bar geometry on the 35 x 35 target cursor.

Negative controls:
- Unit, five mutations, each failing the expected checks: no smoothing, the
  walk number centred, the flash always white, numbers in real time, a bar
  in burst.
- Ratchet, on a copy of the tree: the turn-based gate removed and `Text.h`
  included. The ratchet reported both.

## Slice 8, part 3: the Screen draws stock's number and bar on the cursor

The client's cursor now carries stock's AP number and chance-to-hit bar.
When the per-frame cursor refresh has selected a cursor from the database,
the Screen composes the decoration with part 2's policy. The inputs are:
- the server's move and shot previews, for exactly the hovered tile or the
  locked shot;
- whether the battle is turn-based;
- the selected merc's fire mode (a bar only for a single shot);
- the player's `TOPTION_CTH_CURSOR`;
- the steady millisecond clock.

When there is something to draw, the Screen asks sgp for the cursor's box
and draws through `DecoratePresentationCursor` (part 1):
- The number is printed in `TINYFONT1`, over no background, with the
  default shadow. Its colours are stock's white (208) and near-black (141),
  checked against `Font Control.h` by `static_assert`.
- The bar's geometry, fill and colours come from `CursorStateModel`.

Rules around the drawing:
- A decoration that fails to draw leaves the plain cursor.
- The held item's picture and the fallback arrow carry nothing.
- A new session or world restarts the flash and the smoothing.

The test client's `CURSOR` reply now has a `"decoration"` record: the box,
the composed number and bar, and what sgp reported drawing. `MOVE_PREVIEW`
reports `armed`. The command strip's text lines are still there; parts 4
(E3) and 5 (E5) remove them.

Installed evidence:
- **Move preview** (untouched starter battle). Merc 0:1's walk cursor showed
  the server's price, in white, on stock's point (16,14):
  - grid 5353: 33 AP of 100;
  - grid 4390: 30 AP.

  The walk cursor is 35 x 35 with its hotspot at (17,20), which answers the
  design's open question N2. Over grid 2962, priced at 237 AP of 100, the
  number was flagged invalid. Reads every 40 ms for 2 s each matched their
  place in the 650 ms cycle, and both colours were seen. The first click
  armed the move and the number stayed (D1). The second click walked
  there: 100 -> 67 points.
- **Fire preview** (untouched). The target cursor is 35 x 35 with its
  hotspot at (17,17). The shot's cost was centred: 29, then 33 at aim 1.
  The bar was shown and drawn at left 0, top 0, with 33 pixels inside. The
  chance was 0%, because the starter battle's enemies stand beyond the
  gun's range (as recorded for 10.8), so the bar was empty. Off the enemy
  the walk cursor came back with no bar; its number, a priced move, sat on
  the walk point.
- **Close shot** (seeded with the new `--close-shot` mode). The test host
  put the selected merc 0:1 5 tiles from enemy 263:10, which it then saw
  (`shot-trigger.txt`, on the melee placement's pattern):
  - the chance was 50% at aim 0 and at aim 1;
  - the shot's cost was 28, then 32, centred;
  - the bar settled at 49, one below the chance, as stock's
    `(gbCtH + chance) / 2` does after a rise, with 16 of 33 pixels filled;
  - the shot at aim 1 cost exactly the previewed 32 points (100 -> 68) on
    both clients.
- **Cursor probe** (peaceful A9, real time). Neither the walk cursor nor the
  target cursor carried a number or a bar.
- Text placement in this install (N6): the centred two-digit cost prints at
  (12,13); a three-digit walk number at (8,10).

Negative controls (each a mutated client build, run once and then
restored):
- A, the Screen's `DecoratePresentationCursor` call removed: both probes
  fail. The move probe saw the server price six tiles and the policy
  compose each number, but sgp reported nothing drawn, so no tile counted.
  The fire probe failed with "the aim feedback never showed the server's
  numbers for the shot", its cursor record again showing nothing drawn.
- B, the flash's elapsed time pinned to 0, so every read is
  self-consistent but white: the move probe fails with "the unaffordable
  number never flashed both colours: [208]" after 26 reads.
- C, the walk number centred and the shot's cost moved to the walk point:
  the move probe fails with "the move number is not on stock's point
  [16, 14]", and the fire probe with "the target cursor's number is not the
  shot's cost ..., centred".
- Ratchet, on a copy of the tree: the refresh's `DecorateCursor(choice)`
  removed, `gsCurrentActionPoints` read in `DecorateCursor`, and the
  near-black `static_assert` dropped. The ratchet reported all four: the
  call missing from both the refresh slice and the 10.5 block, the
  forbidden global, and the missing assert.

The first run of B never reached the flash. Client A had started with a
merc standing with its weapon raised, and the move probe refused that
merc before any cursor check. Which merc a client starts with varies
between runs (0:1 and 1:2 both appeared today), so any run could abort
there. The probe now presses Tab (`SELECT_NEXT_INPUT`, the player's own
next-merc key) until a merc stands with its weapon lowered. Its unit test
covers the Tab path; the final run started on a lowered merc and pressed
none.

## Slice 8, part 4 (E3): the control feedback's text line retired

The control line above the panel is gone. It showed:
- "Move to grid N | AP x of y";
- "Fire target ... | hit c% | AP x of y | click to fire";
- the throw, aid and door lines, and the typed destination;
- the medical lines.

The cursor now carries stock's number and bar (part 3), and stock shows
none of these lines.
- `BuildText` and the plan's text fields are gone. The plan is renamed
  `FullEngineCoopClientPresentationControlFeedbackPlan` and holds only the
  classified state. `Classify` stays: it drives the target marker, the door
  selection and the previews the cursor and the probes read.
- The strip's medical lines are gone too (D5): stock has no such text; the
  life bar's bleeding part and the animation show it. The model still
  captures the patient, its bleeding and its name. The top-left status lines
  (keys item 7, later E4) still show bleeding, kit points and the aid state.
- The strip above the panel now shows only the last command's receipt.
  Part 5 replaces it with stock's UI message.
- The test client's `AIM_PREVIEW` and `MOVE_PREVIEW` no longer carry
  `"text"`, and the runtime's text capture is gone.
- The fire and move probes read only the cursor's decoration and the
  previews.

Tests:
- The control feedback tests check the plan's fields where they compared
  the line:
  - the move preview: grid, cost, available points, possible, armed;
  - the locked target: actor, grid, level, aim, the shot preview;
  - the door (grid, structure, open) and the typed destination;
  - the medical facts: service, patient, bleeding, kit points, the
    first-aid flag.
- The patient's UTF-16 name is still captured whole, unit by unit. A
  name-only change still makes the plan unequal, and cancelling clears it.
  The rendering checks (the ASCII copy, the 128-unit bound, the identity
  fallback) went with the line.
- Two fixtures were tightened so their checks bite: the medic without a kit
  now stands in combat (so the missing first-aid flag is really tested), and
  the replacement actor in a reused slot bleeds (so its bleeding can't leak).
- The passive UI tests check the target and door fields instead of the line;
  the medical refresh checks the patient and the service. Their fake overlay
  never drew the strip, so no strip expectation changed.
- Spot check: dropping the copy of the move preview, or of the patient's
  name, from `Classify` fails four checks each.
- Six test messages that described the line were reworded, with their
  ratchet pins. Two door messages now say "the door state".
- The fire and move probes' unit tests lost their line parsers; the
  decoration helpers' tests stay.

Ratchet:
- The old lines are forbidden in the control feedback's source and header,
  and so are the medical literals (the old rule required them).
- The strip may not draw a control line.
- The two probes may not read `"text"` or parse the old lines.
- The rules on the text writer and on name rendering are retired. The rules
  on the patient capture stay.

Evidence (installed, two clients, the untouched starter battle unless
noted):
- Move (`ja2-coop-move-preview-knl1ht2p`): merc 0:1; grid 5353 at 33 AP of
  100 and grid 4390 at 30 AP, in white on (16,14); grid 2962 (237 AP)
  flashed both colours; the first click armed the move and the number
  stayed; the second walked there: 100 -> 67.
- Fire (`ja2-coop-fire-preview-zwd4p1as`): merc 0:1 at 263:10; 0% (out of
  range); 31 and 35 AP; the cost centred, the bar at 0; nothing off the
  enemy; 100 -> 65.
- Close shot (`ja2-coop-fire-preview-w8b9iuuz`, `--close-shot`): merc 1:2
  at 263:10; 33%; 25 and 29 AP of 96; the bar settled at 32 after the rise,
  10 of 33 pixels; 96 -> 67.
- None of the client's 125 move replies or 8 aim replies carries `"text"`.
- `ninja -k 0` clean; ctest 391/391; the scratch ratchet clean.

Negatives:
- Ratchet: putting back a line literal (`"Move to grid "`), a medical
  literal (`"Treating "`), the fire probe's `get("text")` and the strip's
  `controlActive` gave exactly those four reports.
- Probes: with the Screen's decoration call replaced by an empty record,
  both fail. Fire: "the target cursor never showed the server's numbers"
  (the number composed, 31, but not drawn). Move: every priced tile timed
  out the same way (`drawn: False` on all six), so "fewer than two free
  tiles ... were priced" (`ja2-coop-move-preview-l2j9q3xw`). The text gate
  is gone, so the decoration alone decides.

## Slice 8, part 5 (E5): the strip goes; refusals go where stock puts its own

The strip above the panel is gone. Since part 4 it showed only the last
command's receipt ("Command 12 applied", "Command 13 rejected (turn
mismatch)"), in a colour per state. Stock has no such strip. Its refusals
appear in the centred UI message (`ScreenMsg` with `MSG_UI_FEEDBACK` goes to
`BeginUIMessage`, `Utils/message.cpp`), and in tactical as a message line.
- `PassiveUi.cpp` loses `PreparedStatusFeedbackText`,
  `PrepareStatusFeedbackText`, `CommandFeedbackPixel`,
  `RenderStatusFeedbackText` and their calls in `RenderOverlay`. The world
  view now shows through the rows the strip covered. The message area never
  depended on the strip.
- The command-feedback text plan stays: the old inventory overlay's
  instruction line still uses it (keys item 11, E7).

D2 (c): a refusal the player can act on still reaches the player.
- The new pure `BuildFullEngineCoopClientReceiptLaneLine`
  (`FullEngineCoopClientPresentationCommandFeedback.h`) decides when.
  - It gives a line only for a receipt from the view's own session and
    world that is Rejected for `GameplayRejected`, `TurnMismatch`,
    `WrongTeam`, `ActorNotOwned` or `ActorUnavailable`, or Cancelled for
    `NativeAttackInterrupted`.
  - It gives nothing for sync and server-internal reasons, for `DoorLocked`
    (stock's door menu answers it), for an ended session, or for Applied,
    Queued or Discarded receipts.
  - Every reason is listed, with no default, so a new one must be placed on
    purpose.
  - A mark (session, world, command) keeps each refusal to one showing; a
    reused command number in a new session is a new refusal.
  - The words are the strip's old ones (`ReasonText`), such as "Command
    rejected: turn mismatch". Plainer words come with the i18n tables.
- Each tactical frame, after the door menu takes its locked door, the
  Screen's `RefreshReceiptRefusal` passes that line to `ScreenFeedback`.
  That is the map-edge refusals' path: stock's centred UI message, plus a
  line in the message lane in `FONT_MCOLOR_LTYELLOW` at `MSG_UI_FEEDBACK`.
- For the probes, the Screen's new `CaptureFullEngineCoopClientUiMessage`
  reports the UI message. The test client's `MESSAGES` reply now carries it,
  so it can be read in combat (`RETURN_MAP_UI` is ready only when a return
  to the map is offered). The return-to-map capture reuses it.

Tests:
- Three new command-feedback tests:
  - `TestReceiptLaneShowsOnlyActionableRefusals` runs every status against
    every reason (5 x 23). Exactly the six refusals give a line, in the
    strip's words, marked by session, world and command. Every other pair
    gives none and leaves the output untouched. No line holds a `%`, which
    `ScreenFeedback` would read as a format.
  - `TestReceiptLaneShowsARefusalOnce`: the same refusal gives no second
    line. The next command gives its own line, even in the same words, and
    so does a reused number in a new session.
  - `TestReceiptLaneIgnoresOtherWorldsAndBadInput`: no receipt, an older
    world, another session, a view without a session, an invalid receipt
    and a receipt without a command all give nothing.
- The bayonet probe's unit tests cover the lane-line count (own lines, in
  stock's feedback colour and priority, the exact words) and the centring
  rule. The once-only rule is checked against scripted replies: a second
  line, a line on the other client, a never-centred message and a missing
  lane line all fail it.
- The passive UI tests needed no change. Their fake overlay never drew the
  strip.

Evidence (installed, two clients, the seeded bayonet battle):
- Bayonet (`ja2-coop-bayonet-3kdhzahx`): commands 1 (aimed fire) and 2
  (fire at the enemy's tile) were refused by the game. Each added exactly
  one line, "Command rejected: gameplay rejected", to the sender's lane (1,
  then 2 lines) in stock's feedback colour and priority. Each time stock's
  UI message showed it centred at [555, 150, 255, 46]. In 11 and 12 reads
  over the next 1.5 s no second line came, and the other client showed
  none. After the applied control shot one line was left (the first had
  aged out after ten seconds) and none was added.
- Map edge (`ja2-coop-map-edge-zpouytv9`), the regression for the shared UI
  message capture: stock's no-exit line and its box at [555, 150, 255, 46],
  gone by itself after 2.09 s; the exit menu and the crossings as before.
- Fire (`ja2-coop-fire-preview-n3wy_xdk`): the overlay without the strip;
  cost 33 centred, the bar at 0 for 0%, 96 -> 63.
- `ninja -k 0` clean; ctest 391/391; the scratch ratchet clean.

Negatives:
- Ratchet: the strip's `RenderStatusFeedbackText(` put back, a `default:`
  in the refusal list, `BeginUiMessage(` called straight from the Screen's
  refresh, and the per-frame call removed were all reported. The removed
  call is reported twice: the scratch copy keeps going past the first
  missing fragment.
- Unit tests: letting `DoorLocked` through fails "every other status and
  reason gives no line" and "a locked door gives no line". Dropping the
  shown check fails "the same refusal again gives no second line". (The
  first mutation also showed that the ended-session check reused the line
  the door check had overwritten; it now starts from its own sentinel.)
- Probe: with the Screen's per-frame call removed, the bayonet probe fails:
  "the message lane never showed 'Command rejected: gameplay rejected'"
  (`ja2-coop-bayonet-l2r8kce7`). With the mark not kept, it fails: "the
  refusal showed 6 new lines in the lane", one line every frame up to the
  lane's six (`ja2-coop-bayonet-u3mri3u3`).

## Slice 9 (map E1): stock's ETA box, with the server's minutes

While a route is plotted, stock shows an ETA box beside the map
(`MapScreenHandle` calls `RenderMapBorderEtaPopUp`, then `DisplayGroundEta`,
`Strategic/mapscreen.cpp`).
- It reads "ETA:" and the time to the route's end: hours and minutes under a
  day, else days and hours.
- For 200 ms after the mouse reaches a new sector it reads 0h 0m. Stock
  draws the temporary route only after `MIN_WAIT_TIME_FOR_TEMP_PATH`.
- The time comes from `GetGroundTravelTimeOfCharacter`, which depends on the
  squad's load, traits and backgrounds. The client has none of that, so it
  asks the server.

Protocol (new `Multiplayer/CoopCampaignTravelPreview.h`):
- `coop.campaign.travel.preview.request`, 40 bytes, magic `J2EQ`: the
  session, the groups revision the player sees, a request id, the group and
  the destination.
- `coop.campaign.travel.preview.result`, 440 bytes, magic `J2ER`, holds:
  - the request;
  - an outcome;
  - the planner's code and native error;
  - the server's groups revision and the total minutes;
  - up to 64 sectors, origin first, each with its leg's minutes.
- Outcomes:
  - Planned.
  - Refused: the planner refused, or the route is longer than the 64
    sectors one travel order may name. That second case is sent with the
    code Planned.
  - Stale: the player plotted on another groups record.
  - Unavailable: no groups record, or no campaign map.
- A decoded answer is whole:
  - each leg crosses one edge and takes time, and the origin takes none;
  - no sector appears twice;
  - the route ends at the asked destination;
  - the total is the legs' sum;
  - every unused sector slot is zero.
- A refusal carries no route and no minutes. A Stale answer planned nothing.

Server:
- The new `AnswerDedicatedCoopTravelPreview`
  (`Ja2/DedicatedCoopTravelPreview.cpp`) runs the travel order's own
  read-only planner, `PlanDedicatedCoopTravel`, for the real squad. It
  plans against the groups record the players were last sent, and changes
  nothing: no path, waypoint, event, group or clock change.
- The runtime's `answerTravelPreview` sends the answer to the asking player
  only (`sendToPeer`), at most once per player per server frame. A second
  request in the same frame gets no answer; the client asks again later.
- The listener takes the request at its exact width, as its own inbound
  kind (`TravelPreviewRequest`), and sends answers only at theirs.

Client:
- The client, transport and runtime carry the request. As with the shot
  preview, they keep only the answer to the request in flight.
- The new pure `FullEngineCoopClientMapEta`
  (`Ja2/FullEngineCoopClientMapEta.h`) decides when to ask and what the box
  shows:
  - A new route end reads 0. The route end is the sector under the mouse,
    or the destination while confirming. Once the mouse has rested on it
    for more than stock's 200 ms, the model asks the server.
  - Only one request is in flight. One with no answer is asked again after
    a second.
  - Only the answer to the request in flight counts: same session, group
    and destination. It gives the box its minutes and the map the server's
    route, drawn instead of the client's estimate.
  - A new groups or team record for the same route asks again, at most
    every 200 ms; stock recomputes every frame. The last answer stays shown
    meanwhile.
  - A Stale answer keeps the last minutes and waits for the newer groups
    record.
  - A refused route reads 0 and keeps the client's estimate.
  - Over the squad's own sector the box reads 0 and nothing is asked.
  - With the mouse off the map the last route and time stay (stock's
    `PlotTemporaryPaths` does nothing there). If the mouse leaves the map
    during the wait, nothing is asked until it is back on that sector; then
    the request goes at once.
- Every map frame, before the map is drawn, the Screen's `RefreshMapEta`
  feeds the model and sends what it asks for.
- `FullEngineCoopClientStrategicMap.cpp` loads stock's
  `INTERFACE\eta_pop_up.sti`. While a route is plotted it draws stock's box
  with `RenderMapBorderEtaPopUp`, then `DisplayGroundEta`'s text with the
  server's minutes:
  - stock's label, font and colours;
  - stock's `SetClockMin`, `SetClockHour` and `SetDayAlternate`.
- For a route of a day or more, the client draws `SetHourAlternate`'s hours
  text itself, at stock's place. `SetHourAlternate` registers a background
  rectangle (`gprintfdirty`) on every call, which the client's frame never
  restores.
- The test client's `MAP` reply reports the drawn route's source and the
  ETA: shown, minutes, frame, box rectangle, request state, outcome, route
  and legs.

Decisions taken (D5 and D6 of the design; open to change):
- D6: any player may see the ETA for any squad. The data belongs to the
  shared team.
- D5: the client still draws its estimate of the route at once, then the
  server's route once it answers. Stock draws the route only after its
  200 ms wait.

Tests:
- New `coop_campaign_travel_preview_tests`, also in the ASan build's target
  list, covers:
  - the request and answer layouts and exact widths;
  - the request's bounds: session, groups record, id, group, and a
    destination on the map;
  - every route rule above: corner and skipped legs, a sector twice, legs
    without time, an origin with time, the wrong total, the wrong end, and a
    byte past the route, even in the last slot;
  - a 64-sector route;
  - the refused, stale and unavailable answers.
- `MapEta` in `full_engine_coop_client_campaign_action_input_tests` has 35
  checks: the wait, one request in flight, wrong answers ignored, asking
  again on new records with the spacing, stale, overdue and refused
  answers, a new sector, off the map, the squad's own sector, a short visit,
  confirming, a request without an id, a new session and the plot's end.
- Five new probe unit tests (nine in all) cover the route source, the ETA
  check, the box placement per resolution, the resolution read from the
  client's ini, and the negative control against scripted replies.

Evidence (installed, two clients, the A9 squad):
- 1366x768 (`ja2-coop-map-travel-hhy36e5x`):
  - Resting on the detour B10: stock's box (frame 2 at [774, 575],
    89 x 23) read the server's 109 minutes (5 + 104) for the route A9,
    A10, B10.
  - Confirming D13: 386 minutes over eight sectors (legs 5, 104, 89, 89,
    89, 5, 5), and the map drew that route.
  - After the order, the squad's first edge took 5 minutes, the answer's
    first leg, and the box was gone.
- 640x480 (`ja2-coop-map-travel-g52z_w7i`): frame 0 at [427, 286], 89 x 21;
  the same minutes.
- 1280x720 (`ja2-coop-map-travel-rhzab2hw`): frame 1 at [859, 575],
  89 x 21; the same minutes.
- The boxes sit where stock's formula puts them. That settles the design's
  unknown 1, the picture sizes: 89 x 21 for frames 0 and 1, 89 x 23 for
  frame 2.
- `ninja -k 0` clean; ctest 392/392 (the new protocol test included); the
  scratch ratchet clean.

Negatives:
- Probe: `--no-hover-hold` moves the mouse between B10 and B11 every 50 ms.
  The probe fails with "the ETA box still reads 0, never the server's
  minutes for the route to [10, 2]", and nothing was asked
  (`ja2-coop-map-travel-00w63ove`).
- Unit tests: nine mutations each failed their own check:
  - dropping the revisit check;
  - dropping the unused-slot check;
  - letting a leg cross a corner (`dx + dy >= 1`);
  - waiting `<` instead of `<=` 200 ms;
  - taking any answer;
  - dropping the Stale branch;
  - dropping the off-map freeze;
  - asking from off the map;
  - dropping the 200 ms spacing.
- Ratchet: five planted changes were all reported:
  - `SetHourAlternate(` in the client's map;
  - `StartDedicatedCoopTravel` in the preview answer;
  - the runtime's dispatch removed;
  - the answer's registration removed from the client transport, reported
    twice (the name and the count);
  - `WaitMs = 100`.

## Slice 10, part A: stock's first-aid walk-up (server + client + probe)

Stock lets the first-aid cursor click any wounded teammate (`HandleItem`'s
medkit branch, `Tactical/Handle Items.cpp`):
- Beside the patient, the aid begins at once.
- Otherwise `FindAdjacentGridEx`, forced to the person, picks the action
  tile beside the patient, and `PlotPath` prices the walk. Stock checks
  `EnoughPoints` for the begin and the walk together (always true outside
  turn-based combat), walks the medic there with a pending `MERC_GIVEAID`,
  and the aid begins on arrival.

Before this slice the client refused a patient who did not stand on a
straight neighbour of the medic.

Server:
- `FirstAidPairAdmissible` (`Tactical/Simulation Commands.cpp`) is the
  pair rule the begin and the walk-up share:
  - the medic has a merc body and a hand slot;
  - both are on the player team;
  - the patient is active and alive, bleeds or is below OKLIFE, is not on
    duty elsewhere and not in a vehicle;
  - no surgery.
- The new `FindFirstAidActionGrid` (`Tactical/PATHAI.cpp`) runs stock's
  search inside the move admission's path probe scope:
  `FindAdjacentGridEx` forced to the person, then `PlotPath` to the tile
  for its cost. No route is kept or plotted, nothing is spent, no campaign
  random is drawn, and every borrowed path global comes back.
- The new `PrepareDedicatedCoopFirstAidApproach` prepares an ordinary
  `MoveToGridCommand` to that tile, in the medic's movement mode, when:
  - the pair is admissible and the kit is exact;
  - the tile treats this patient and is not the medic's own;
  - stock's `EnoughPoints` holds for the begin and the walk together.
- The host (`DedicatedCoopTacticalHost::translate`) tries the aid first.
  If it cannot begin, the host queues that walk after the ordinary move
  admission (`canBeginMoveToGrid`). A walk the admission refuses is
  refused plainly (GameplayRejected), as before.
- The kept last stride:
  - In turn-based combat, 1.13's `NO_STANDING_ANIM_ADJUSTMENT_IN_COMBAT`
    (on by default) leaves a player merc in its last moving animation at
    a route's end: the path cleared, the out-of-points marker set, at the
    tile's centre.
  - The begin refused that pose, so the aid sent on arrival was always
    refused.
  - The move admission's own test for this pose is now one shared
    predicate, `TacticalActorRouteExecution::retainedLocomotionAtDestination`,
    and `FirstAidStartPoseReady` accepts it. Stock's pending first aid
    begins from it too.
- The startup proof:
  - After the native start, the command checks that the medic entered
    START_AID, or stock's stance continuation into it.
  - The proof compared the medic's prior animation with STANDING and PRONE
    exactly. Any other standing animation makes the native start kneel
    first (KNEEL_DOWN, START_AID pending). That covers the kept stride and
    the aim poses accepted since 4e8cad583.
  - The proof rejected that kneel after the native start had run. The
    authority then invalidated the world and the session stopped ("tactical
    world integrity invalid").
  - The proof now reads the prior animation's end height, as the native
    start does.

Client:
- `beginFirstAid` no longer requires a straight neighbour. It is only the
  public filter: a merc body with kit points, and a teammate on the same
  level who bleeds or is below OKLIFE. `firstAidAdjacent` tells whether the
  aid begins at once. The older selection mode (`firstAidCandidate`) stays
  beside-only.
- A click with the aid cursor (`ActionCursor::Aid` in the Screen) submits
  the aid. For a patient not beside the medic, the click also arms the new
  pure `FullEngineCoopClientAidWalk` (`Ja2/FullEngineCoopClientAidWalk.h`)
  with the command:
  - It waits for the walk's Applied receipt; Queued is not an answer.
  - Once the medic's tile has stayed the same for 500 ms, beside the
    patient, with both standing settled, it sends the aid once. A send the
    client core refuses is tried again, at most three times.
  - Any of these ends the wait: another command, selection or world; a
    refused walk; the medic gone; the patient gone or no longer in need.
  - A medic that stops short, or never settles, gives up after ten seconds.
- `firstAidPosesSettled` (controller) holds when both stand in an idle or
  aim pose, or in the kept stride at the tile's centre. `FirstAidKeptStride`
  is standing in WALKING, RUNNING or RUNNING_W_PISTOL, or prone in
  CRAWLING, at exactly the tile's centre. A merc's tile changes halfway into
  its last step, so standing beside is not yet the moment.
- The Screen's `RefreshAidWalk` feeds the model every frame.

Test host: `full_engine_coop_installed_entry` gains an aid trigger. The
probe names a medic and a patient; the host puts a full first-aid kit in
the medic's hand and makes the patient bleed.

Tests:
- `ja2_headless_authoritative_first_aid`, seven new checks through the
  real native start:
  - a stride one unit short of the tile's centre is still walking, so the
    begin waits;
  - the kept stride at the centre is the boundary the begin prepares from;
  - the begin from it kneels into START_AID with the world valid, and it
    stops like any other;
  - without the retain option the same stride is no boundary;
  - a begin from AIM_RIFLE_STAND prepares, kneels into START_AID with the
    world valid, and stops.
- `ja2_headless`: the client's kept strides are exactly stock's retained
  moving animations that queue no aim and keep their height, read from the
  real animation table. `native_coop_medical_input_tests` pins the four
  numbers the snapshot header names.
- Host tests, four checks: a patient not beside enters the inbox as stock's
  walk, to the authority's action tile in its mode after the move
  admission; a walk the admission refuses is refused plainly; a medic
  beside begins at once.
- Controller tests, three checks: a bleeding teammate two tiles away is a
  patient the medic walks to (and its fixture); self-aid's own tile counts
  as beside.
- Cursor policy tests, 29 checks for the walk model: the answers, the
  still time, beside and settled, the send attempts, every way the wait
  ends, and both ten-second give-ups.
- Presentation interaction tests, 15 checks: a distant or diagonal patient
  is clicked too, and the settled poses (walking, aim, a standing animation
  under another stance, the kept strides, a crawl under a standing or
  crouched stance, a stride one Q8 unit off the centre either way,
  crouched locomotion, the patient's own stride).
- Probe unit tests, seven: the pair choice, the seed, the two clients'
  agreement, and the click point.

Evidence (installed, two clients, the A9 battle in turn-based combat):
- `ja2-coop-aid-walk-51sjsvv1`: the medic 1:2 on 4710, the patient 2:3
  on 4869, a diagonal neighbour.
  - The probe right-clicked the floor for the kit's cross (cursor 8) and
    saw stock's red cross over the patient (cursor 29).
  - The click's walk (command 1) was applied, and the medic walked to
    4709, a straight neighbour.
  - The medic stood in the kept stride (WALKING), and the aid sent on
    arrival (command 2) was applied.
  - Both clients showed the medic kneeling and treating the patient
    (bleeding 15, kit 100).
- `ja2-coop-aid-walk-gny4p8mz`: the roles reversed, the medic 2:3 on 4869
  and the patient 1:2 on 4710.
  - A healthy merc a tile in front covers the patient's middle, so the
    probe clicked [703, 95], above that merc's box.
  - The medic walked 4869 -> 4709 and began from the kept stride; both
    commands were applied.
- `ja2-coop-aid-walk-bny7o995` and `ja2-coop-aid-walk-n00o9h05`: the
  final probe, with its own wait and the receipt wait. Each passed with
  poses standing, walking, the kept stride on 4709, then KNEEL_DOWN.
- `ninja -k 0` clean; ctest 393/393; the scratch ratchet clean.

Negatives:
- Client: the aid sent on arrival disabled in the Screen. The probe fails
  with "the medic walked beside the patient but never began aid: path
  [4869, 4709]", and the walk was the only command
  (`ja2-coop-aid-walk-t_w514ob`).
- Server: the old exact-pose proof restored. The kept-stride begin fails
  its check, and so does every check after it, because the world is
  invalid. With the stride begin also discarded, the aim-pose begin alone
  still prepares, then fails "kneels into START_AID without poisoning the
  world". That is the old aim-pose stop, shown on its own.
- Unit tests: 12 mutations each failed their own check.
  - The walk model (3): sending once beside without settled; settled
    without beside; no ten-second give-up. The second was missed at first,
    so the test gained "a medic standing settled short of the patient
    waits too".
  - The controller (6):
    - the medic's kept stride dropped;
    - the patient's kept stride dropped;
    - the centre test dropped entirely;
    - only its Y half dropped;
    - the prone check dropped;
    - the pistol run dropped.
    The Y half and the prone check were missed at first, so the test
    gained "a step off the centre the other way too" and "nor under a
    crouched one".
  - The server (3): the predicate's centre test dropped; the retain
    option dropped; the begin's kept-stride acceptance dropped.
- Ratchet: six planted changes were all reported, in nine errors:
  - the walk model's settled condition removed;
  - `COPYROUTE` in the action tile search;
  - the begin's kept-stride acceptance removed;
  - the controller's kept stride removed;
  - the probe back to the box's centre;
  - the move admission's predicate call replaced with `false`.

Found while testing:
- The kept stride and the startup proof, above.
- The probe's click point: stock's `FindSoldier`, like the client, gives
  the hover to the frontmost body box (its feet lowest on the screen). In
  one geometry a healthy merc a tile in front covered the patient's middle,
  so the click went to that merc, and the client rightly sent nothing. The
  probe now clicks the nearest point on the patient's body where the
  patient is frontmost.
- The probe's wait now ends 90 s after the click, well before the run's
  deadline, so a failure names what the clients showed. It also waits for
  the aid's Applied receipt, which can arrive after the world update that
  shows the treatment.

Part B, below, adds stock's refusal lines in stock's order, the cursor's
AP number, G5 (stock's line for a patient who does not bleed,
`gzLateLocalizedString[19]`) and the server's refusal of a medic without
medical skill.

## Slice 10, part B: stock's first-aid number and refusal lines

Stock's red first-aid cross over a teammate shows what the aid costs, and
some clicks get a line of stock's own instead of the aid:
- In turn-based combat the cross carries a centred AP number
  (`DrawUIMovementPath`, `MOVEUI_TARGET_MERCSFORAID`, `Tactical/Handle UI.cpp`).
  It adds the begin, the walk to the action tile beside the patient, and the
  turn to face the patient (`CalculateActionTurningCost`). The number flashes
  when the medic cannot pay it.
- Stock refuses a click in this order (`UIMouseOnValidAttackLocation`'s
  medkit branch):
  1. a vehicle or the robot: "%s can't have first aid done here." (the
     patient);
  2. a medic without medical skill: "%s has no medical skill" (the medic);
  3. a doctor who could operate is asked about surgery (co-op never asks);
  4. a patient who no longer bleeds, below full life: "%s does not need
     immediate first aid or bandaging but rather more serious medical
     attention and/or rest." (`gzLateLocalizedString[19]`, the patient);
  5. a patient who no longer bleeds, at OKLIFE or more: "%s doesn't need
     first aid." (the patient).
- Then `HandleItem` decides. With no tile beside the patient, nothing
  happens and nothing is said. In turn-based combat, a medic who cannot pay
  the begin and the walk together gets stock's points line
  (`TacticalStr[NOT_ENOUGH_APS_STR]`, no name). The turn is not part of that
  check.

Before this part the cross carried no number. The client and the server
used a looser rule than stock (bleeds or below OKLIFE) and showed none of
stock's lines. The server did not refuse a medic without medical skill.

Protocol (`Multiplayer/CoopTacticalPreview.h`):
- New preview kind 5, `FirstAid`. Kind 4 stays free for the throw preview.
- The request names the medic and the patient (the medic itself for
  self-aid). It has no tile (-1) and no aim.
- The answer carries stock's refusal in `chance`: None 0, CannotTreat 1,
  NoMedicalSkill 2, NeedsRest 3, NoNeed 4, NoWay 5, TooFewPoints 6.
  - Ready means stock's tile exists. It carries the number, the medic's
    points and the refusal the click would meet, or None. It is never
    NoWay.
  - Refused means there is no tile. It carries no number. Its refusal is
    NoWay or the one stock's click meets first, never None or TooFewPoints.
  - The tile bytes stay zero, and there is no maximum aim.

Server:
- `StockFirstAidClickRefusal` (`Tactical/Simulation Commands.cpp`) is
  stock's click order above.
- `FirstAidPairAdmissible`, the pair rule the begin and the walk-up share,
  now refuses whatever that order refuses (G5, below).
  - Stock asks before a surgery, and co-op never asks. For such a pair the
    authority keeps its earlier rule: plain first aid for a patient who
    bleeds or is below OKLIFE.
- The new `PreviewTacticalFirstAid` prices stock's cursor without changing
  anything. It runs inside the private random stream
  (`ScopedReconstructionRandom`):
  - stock's click refusals come first;
  - some refusals only the authority makes: the medic's body, the kit, a
    patient on duty elsewhere or riding, a surgery pair. These leave the
    answer uncomputed, so the client sends the click and the authority
    answers it as before;
  - `FindFirstAidActionGrid` (`Tactical/PATHAI.cpp`) now also gives the
    turn, `CalculateActionTurningCost` from the action tile to the patient.
    It is taken inside the path probe scope, because the scope restores the
    plotted end direction the turn reads;
  - the number is the begin, plus the walk, plus the turn;
  - TooFewPoints follows `HandleItem`: `EnoughPoints` for the begin and the
    walk, without the turn. As in stock, a number one turn above the
    medic's points flashes while the click still goes ahead.
- The preview answer (`Ja2/DedicatedCoopTacticalPreview.cpp`) sends Ready
  when the aid is priced, else Refused, with stock's refusal in `chance`.

Client:
- The new pure `FullEngineCoopClientFirstAidPolicy`
  (`Ja2/FullEngineCoopClientFirstAidPolicy.h`) decides:
  - which refusal a click meets: the answer's when it is for this patient,
    else the snapshot's (body, bleeding, life);
  - whom the line names;
  - who is in need by stock's click rule: a merc who bleeds, or a merc at
    full life below OKLIFE.
- When the Screen asks:
  - only under the red cross (`ActionCursor::Aid`, inventory closed), over
    a living teammate on the medic's level, self-aid included;
  - it asks again when the medic, the patient, the points, the tile, or the
    patient's life or bleeding change;
  - only the answer to exactly that question counts.
- The cursor (`FullEngineCoopClientCursorDecoration`) shows a priced answer
  as a number centred on the red cross, in turn-based combat only. The
  number is flagged invalid past the medic's points.
- A refused click shows stock's own line, in the message lane and as the
  UI message, and sends nothing. The Screen alone reads stock's strings
  (`ScreenFeedback`). TooFewPoints names nobody. With no tile, the click
  says nothing and does nothing.
- `beginFirstAid` and the walk-up's wait use the same in-need rule.

Decision taken (G5, open to change):
- The begin and the walk-up now apply stock's click rule on the server too.
- A teammate who no longer bleeds, below full life, is refused, even below
  OKLIFE, where the server used to treat.
- The user was told and may ask to keep the server's looser rule.

Known gap: until the answer for exactly this medic, patient and state
arrives, the client falls back to the snapshot rule. The snapshot has no
medical skill. So, while the answer is in flight, a medic without medical
skill can get the patient's line ("doesn't need first aid", or the rest
line) instead of stock's skill line. A click the fallback lets through
goes to the authority, which refuses it in stock's order.

Test host: the aid seed line also reports the medic's begin and one look
(`GetAPsToLook`).

Tests:
- `coop_tactical_preview`, 10 new checks:
  - the request's layout and round trip, and self-aid;
  - a tile, an aim or no patient is refused;
  - the tile bytes stay zero, and kind 4 never decodes;
  - Ready carries the number;
  - refusals 1-4 and 6 come with a price; a priced NoWay is invalid;
  - Refused NoWay and CannotTreat come without a price;
  - these are invalid: a priced Refused answer, a Refused None or
    TooFewPoints, code 7, an aim.
- `native_coop_move_preflight`, 25 new checks against the real native
  rules. Its oracle runs stock's own cursor formula under the probe scope's
  path settings.
  - A patient two tiles away: the preview equals the oracle, the turn is
    not zero, and the walk-up goes to the oracle's tile.
  - Beside, facing away: the begin plus the turn.
  - Self-aid equals the oracle. A healthy medic needs no aid.
  - The robot treated by a medic without skill: CannotTreat, with a price.
    NoMedicalSkill comes before NeedsRest.
  - NeedsRest and NoNeed; a frail merc at full life (10 of 10) is treated.
  - G5 on the walk-up: refused at life 40 and at life 10 without bleeding,
    for a healthy patient, for the robot, and for a medic without skill.
  - Points:
    - exactly the begin and the walk: None, though the number is higher;
    - one point less: TooFewPoints;
    - real time with no points: None.
  - A patient walled in on all four sides: NoWay without a price, or
    NoNeed for a healthy one.
  - Uncomputed: on duty, an enemy, upstairs, a surgery pair, no kit. The
    surgery pair's walk-up is refused at life 40 and allowed at life 10.
    Invalid ids give false.
  - No preview changes the medic's or the patient's state.
- `full_engine_coop_client_cursor_policy`, 6 new checks:
  - the number centred and flagged;
  - none over nobody, in real time, or without a tile for exactly this
    patient;
  - the refusals before an answer, in stock's order;
  - the answer decides, and an unknown code falls back;
  - whom each line names;
  - the in-need rule.
- `full_engine_coop_client_presentation_interaction`, updated for G5: a
  critically wounded teammate who no longer bleeds is refused. A teammate
  below OKLIFE at full life is still treated.
- Probe unit tests, three new (ten in all): the bystander choice, stock's
  line at full and below full life, and the number rule.

Installed probe (`full_engine_coop_installed_aid_walk.py`, in turn-based
combat):
- First the probe points the red cross at a healthy teammate and clicks.
  - Stock's line ("%s doesn't need first aid.", or the rest line below
    full life) appears once in the message lane. It has stock's feedback
    colour and priority.
  - The same line shows as stock's UI message, centred.
  - No command leaves.
  - The probe then waits until the UI message is gone. A click while it
    shows only ends it, in turn-based combat as in real time (stock's
    left click, `EndUIMessage`), and the client does the same. The first
    run that clicked the patient at once found exactly that: the click
    only removed the message.
- Then the red cross over the patient carries stock's centred number. It
  is white and within the medic's points.
- After the walk the probe checks the number: the begin, plus the points
  the medic spent walking, plus a turn of 0 or one look. The host reports
  the begin and the look.

Evidence, installed probe (2026-12-12, the A9 starter battle in turn-based
combat): the owner's medic 2:3 on 4869 and the patient 1:2 on 4710, a
diagonal step apart (health 58, bleeding 15 after the seeded gunfire hit).
- The red cross over Kaboom (0:1, 71 of 71) and a click: "Kaboom doesn't
  need first aid." once in the lane, in stock's feedback colour (144) and
  priority (4), and as stock's UI message, centred at (566, 150), 234 x 45.
  No command left. The message was gone 1.42 s after the probe's checks.
- Over the patient the cursor showed 38, centred and white, against the
  medic's 91 points.
- The click walked the medic 4869 -> 4709, the client sent the aid on
  arrival (commands 1 and 2 applied), and both clients show the treatment
  (bleeding 15, kit 100).
- The medic spent 8 points walking, and the host reports a begin of 26 and
  a look of 4. So 38 = 26 + 8 + a turn of 4: the medic arrives facing
  north, and the patient lies east.

Two runs on the way failed in the probe, not the game. The first read the
UI message from the secured-sector reply, which answers only in a peaceful
sector; in battle the MESSAGES reply carries it. The second clicked the
patient while the refusal's message still showed, and the click only ended
the message, as stock's does. A temporary print in the client's aid click
showed this; it is removed.

Negative controls, each seen to fail for its reason (2026-12-12):
- Native preview test:
  - the price without the turn: 5 failures (the oracle's number, beside
    the patient, self-aid, the robot's price, the points rule);
  - the points check with the turn: the points rule fails;
  - the skill checked after bleeding: the skill-first check fails;
  - the old pair rule on the walk-up: the life-10, robot and no-skill
    walk-up checks fail.
- Cursor policy test: the number not centred, the number in real time and
  the client's fallback order swapped each fail their check.
- Ratchet, on a scratch copy with every failure listed:
  - `MoveToGrid` planted in the first-aid preview: "The first-aid preview
    must never treat, walk or spend" (and the enclosing move-preview rule);
  - a quoted `Text.h` include in the policy header: "must stay pure" twice,
    and 244 direct `Text.h` consumers instead of 243;
  - the clean tree passes the whole ratchet.
- Installed probe:
  - a client that sends the refused click: "the message lane never
    showed stock's refusal";
  - a server that adds 1 AP to the price: "the cursor's first-aid number
    39 is not stock's: the walk 8, the begin 26 and a turn of 0 or 4".

## S7b (M1b): stock's militia on the strategic map

Stock's Militia filter (`ToggleShowMilitiaMode`, `Map Screen Interface
Border.cpp`) shows each sector's militia in small boxes
(`DrawTownMilitiaForcesOnMap`, `Map Screen Interface Map.cpp`). The client's
Militia button was hatched (S6a): militia were not replicated.

What the player sees now:
- The Militia button and its key z work once the server's map record has
  arrived for the session. Until then the button stays hatched.
- Militia on turns Teams and Items off, as before (stock's toggles). Each
  surface sector shows its militia in stock's boxes: blue for elites, cyan
  for regulars, green for greens.
  - Elites first, then regulars, then greens. Each rank draws a 10x box per
    ten, then a box per one, and stock draws nothing from the 30th place on.
  - The boxes use stock's sheet for the resolution (`Militia.sti`,
    `Militia_800x600.sti`, `Militia_1024x768.sti`), in stock's places,
    clipped to the map view.
- Militia on without any militia puts up stock's note in the middle of the
  map (stock's `MapScreenMessage` at `MSG_MAP_UI_POSITION_MIDDLE`):
  - while a merc trains town militia: "Militia will not appear until they
    have finished training." (`pMapErrorString[28]`);
  - otherwise: "You have no militia.  You need to train town residents in
    order to have a town militia." (`zMarksMapScreenText[1]`).
- The note stays for stock's time: 1000 ms plus 50 ms per character (3.9 s
  and 5.35 s). Its time stands still while the "Game Paused" box shows, as
  stock's clock does under `PauseTime`.
- Esc, a click over the map or a press on a filter button ends the note
  and does nothing else, as stock's do. While a route waits for its
  confirming click, none of them ends it. With the assignment or contract
  menu open, Esc ends the note first and leaves the menu, as stock's Esc
  chain does. Their YES/NO and OK boxes take the key before the note, as
  stock's message boxes do.
- Militia on while plotting a merc's route ends the plot, plotting or
  confirming, and no note shows. Stock's
  `CheckIfPlottingForCharacterWhileAirCraft` aborts the plot in the same
  frame, and the abort cancels the message.
- Every other end of a plot ends the note too, as stock's
  `AbortMovementPlottingMode` does: a time control, a right click off the
  map, the merc keys, a click on the team list's other columns, and a plot
  whose squad can no longer go (another player sent it, or the map may not
  be used). Esc and a click over the map end the note first and leave the
  plot, as above. A plot started from the team list's destination column
  leaves the note, as stock's `TeamListDestinationRegionBtnCallBack` does.
- The Laptop and Tactical buttons end only a plot. Without one, the note
  goes when the map does, as stock leaves its message to `EndMapScreen`. A
  Tactical request the server refuses keeps the note.
- Each player's filters are their own. The other client keeps its view and
  shows no note.

Protocol (`Multiplayer/CoopCampaignMap.h`): a new record,
`coop.campaign.map`. No protocol bump.
- The header is its siblings' 32 bytes: magic `J2MP`, version, layout 1,
  available, epoch, revision, then reserved bytes that must be zero.
- An available record adds 1540 bytes, 1572 in all:
  - a flags byte: bit 0 is stock's `DoesPlayerHaveAnyMilitia`, bit 1 a merc
    on `TRAIN_TOWN`;
  - three reserved bytes;
  - per surface sector (`(y - 1) * 16 + (x - 1)`), the green, regular and
    elite counts as little-endian 16-bit numbers.
- An unavailable record is the 32-byte header alone.
- Decode refuses a wrong magic, version, layout or size, a nonzero reserved
  byte and an unknown flag bit. A refused record leaves the output alone.
- The flag is stock's own and is not checked against the counts: stock's
  `DoesPlayerHaveAnyMilitia` skips militia vehicle groups, which its ranks
  count.

Server:
- `CaptureDedicatedCoopCampaignMap` (`Ja2/DedicatedCoopCampaignMap.cpp`)
  reads stock's answers and changes nothing:
  - per surface sector and rank, `MilitiaInSectorOfRank`, or its stationary
    part where no militia group stands;
  - `DoesPlayerHaveAnyMilitia()`;
  - `IsAnyOneOnPlayersTeamOnThisAssignment(TRAIN_TOWN)`.
- Stock walks the group list and the player team unguarded, so the capture
  checks them first:
  - the sector table holds 256 sectors;
  - the group ids are unique and nonzero, which also bounds the list;
  - each militia group has its forces;
  - the player team's ids are in range, and each slot resolves.
  A failed check publishes the record unavailable and names the fault.
- `publishCampaignMap()` runs on all five campaign publish lines, just
  before the conversation's. It encodes once per revision and prints one
  line per revision, for example
  `[dedicated] campaign map r6 militia=10,0,0 sectors=1 any=1 training=0`.
  An unavailable record's line ends in ` unavailable`.
- No receipt waits for the map record. Action receipts wait on status,
  groups, economy and quotes. Hire receipts wait on economy, quotes, status
  and groups. Time results wait on status, economy and quotes.
- One edge: the map is sent like the team record. If the listener refuses
  the map's send (backpressure) and then accepts a later receipt, a
  `TRAIN_TOWN` receipt can arrive before the map revision. The note can then
  briefly use the old training flag. The team record behaves the same.

Client:
- The core, the transport and the admission listener take the record as
  they take the team's. The transport now registers 25 handlers. A lower
  revision, the wrong epoch, or the same revision with other content fails
  the session.
- The new pure `Ja2/FullEngineCoopClientMapMilitiaBoxes.h` gives each
  sector's box frames and the note stock would show. It does not copy
  stock's `UINT8` place counter, which can wrap.
- The map draws the boxes after the towns and before the squads, into the
  frame buffer, with the squad boxes' drawer and stock's militia sheet.
- The sheet loads once, apart from the map's own pictures, because stock's
  map works without it. If it fails to load, the client logs once and draws
  no boxes. The button still follows the record.
- The note has its own popup box and state:
  - it appears at stock's middle position:
    `20 + view x + (view width - width) / 2`,
    `view y + (view height - height) / 2`;
  - it keeps its place while it shows;
  - it is drawn after the assignment menu and before the reinforcement box;
  - the map's going ends it (`hidden`).
- Two Screen helpers end a plot, and both end the note when they do:
  `CancelMapPlot` (stock's `AbortMovementPlottingMode`) and
  `SynchronizeMapPlot` (a plot that can no longer go). The Screen calls the
  plot model's `synchronize` only in the second, and never its
  `rightClick`, which would end a plot without the note.
- Only the Screen reads stock's two lines.

Defaults taken (open to change):
- The training flag travels in the record, from stock's function. It is
  not derived from the replicated team.
- The note is its own box, not stock's shared overlay. The two differ only
  when two map messages overlap, and nothing in M1b produces that. A later
  map message must reuse this one slot with stock's rules: replace the text,
  restart the time, keep the place.
- Militia works only while the session's record is known and available.
  The filter keeps its state if the record goes away.
- The record is published on all five lines and stays out of every
  receipt's prerequisites, like the team record.
- The note records how it ended (an input, the timeout, or hidden), so the
  probes can tell an input from the clock without racing it.

Known differences from stock, for later slices:
- Enemies with Militia on (`HandleShowingOfEnemiesWithMilitiaOn`), enemies
  with Teams on (`HandleShowingOfEnemyForcesInSector`) and stock's two
  moving-militia drawers need replicated enemy and militia-group knowledge
  (M1d). Until then the Teams view also lacks stock's moving-militia arrows.
  Of what stock draws there, only towns and militia are surface-only.
- Stock's militia group box (`DisplayMilitiaGroupBox`: the volunteer pool,
  resources and intel lines) is not drawn. Its options are off by default,
  though new-game feature toggles can enable them. A later record section
  can carry it.
- When a training session finishes, stock can turn Militia on. In
  dedicated co-op `HandleContinueOfTownTraining` returns from its co-op
  branch first, so nothing turns the client's filter on. The filters stay
  the player's own.
- With Militia on, a left click on a sector holding militia shows stock's
  "We cannot relay orders to this sector, militia command not possible."
  (default options). M1b makes that click reachable, and the client shows
  nothing. It goes with the militia-orders slice.

Test client: `MAP` reports `militia`:
- the record: known, revision, the two flags, the asked sector's counts,
  the totals per rank, and how many sectors hold any (`held`);
- the boxes last drawn: all, per rank, and in the asked sector;
- the note as last drawn: its place, its text, and how it last ended
  (`ended`).
`MAP_KEY` also takes `ESC`.

Tests:
- `coop_campaign_map` (new, 27 checks):
  - stock's sector numbering, the 1,572-byte layout and a round trip;
  - every truncation, a null buffer and trailing data are refused;
  - a wrong header, version, reserved byte or flag bit is refused and
    leaves the output alone. Every accepted single-bit change has one
    encoding, and every refused one leaves the output alone;
  - an unavailable record is the header alone, clears every old count and
    decodes from exactly its 32 bytes. With the militia section, trailing
    data or a reserved byte set it is refused, as is an available record
    without the section;
  - an invalid value does not change the encoded output;
  - no cross-check between stock's flag and the counts;
  - the ledger: an explicit session lifecycle and its own stamps; an
    unchanged capture coalesces; a changed count or flag is a new revision;
    an invalid capture cannot replace good data; unavailable is a new
    revision, and recovery never reuses one; the last revision cannot wrap,
    and the same content still coalesces there; a new session starts
    afresh.
- `native_campaign_map` (new, 20 checks against stock's real functions):
  - the record's sectors are stock's `SECTOR` numbers, and an empty
    campaign is available with no militia;
  - stationary militia, then a militia group's ranks joining its sector's;
  - enemies in the sector change no count;
  - each capture leaves the sector, the clock, the groups, the enemies and
    the team alone;
  - a militia vehicle group counts in stock's ranks but not in stock's
    flag; a group on foot counts in both;
  - the training flag: a merc on `TRAIN_TOWN`, another assignment, an
    inactive slot;
  - seven faults, each named, with the output untouched, and the capture
    recovers after them.
  Fault 5, a team id past the slots, also takes the trainer off training.
  Stock's walk stops at the first trainer, so with the trainer at slot 0 it
  never reaches the bad slot. The first version of the fault kept the
  trainer, and a capture that ran stock's walk before its checks passed
  (found by the controls below).
- `full_engine_coop_client`: the map's lifecycle, 12 checks, including a
  regression, the wrong epoch, and the same revision with other content.
- `full_engine_coop_client_transport`: delivery and the size bounds, 5
  checks.
- `full_engine_coop_admission_listener`: both widths and the bounds, 2
  checks.
- `full_engine_coop_client_campaign_action_input`:
  - the militia boxes and the note, 11 checks;
  - the filters, 3 checks: Militia on now ends a plot (two checks changed),
    and Militia off turns nothing on and leaves a plot.
- Probe unit tests: map filters 12 (7 new, two of them for step 9's
  checks), Drassen militia 4 (2 new).
- `native_campaign_map` indexes D13 at each use: fault 6 reallocates the
  sector table, so no reference into it outlives that fault.

Installed evidence (2026-12-12):
- Map-filters probe, a fresh campaign at A9 with no militia, at four
  resolutions. Every run passed:

  | Resolution | Militia button | Note at | Note went after |
  | --- | --- | --- | --- |
  | default, 1366x768 | (804, 628) | (694, 274) | 5.46 s |
  | 0, 640x480 | (440, 341) | (347, 129) | 5.38 s |
  | 2, 800x600 | (520, 460) | (419, 189) | 5.44 s |
  | 4, 1280x720 | (976, 621) | (779, 274) | 5.46 s |

  - In each run the record was at revision 4 with no militia and nobody
    training, and no box was drawn.
  - Esc ended the note (`input`) and Militia stayed on.
  - Client B kept Teams on, Militia off and no note.
  - Stock's time is 5.35 s, and the probe allows 5.05 to 6.85 s.
  - Militia on ended a plot, both plotting and confirming, with no note and
    no travel order.
- Map-filters probe step 9 (every end of a plot ends the note), added after
  the review. It passed at the default resolution and at 4 (1280x720),
  with every earlier step (step 7's note went after 5.47 s and 5.39 s):
  - with the note up, a merc's destination in the team list started the
    squad's plot and left the note;
  - Space ended that plot and the note (`input`). In a second plot, a right
    click off the map (the status box beside the team list) did the same;
  - with the assignment menu open, Esc ended the note (`input`) and left the
    menu, and a second Esc closed it;
  - the Tactical button left the note up until the map went (`hidden`).
- Drassen militia probe (seeded Drassen, `TRAIN_TOWN` in D13):
  - While the merc trained, the record was revision 5 with `training=1`.
    Militia put up the training note at (694, 280), and a right click on
    D13 ended it (`input`).
  - After the session: revision 6, D13 `[10, 0, 0]`, totals `[10, 0, 0]`,
    one sector held.
  - Client A drew one box, a green 10x box (`drawn_kinds` `[1, 0, 0]`).
    Client B drew none, with Militia off.
  - The server's line for r6 agreed: `militia=10,0,0 sectors=1 any=1
    training=0`.
  - Stock's fee took $750 (19140 -> 18390), and the server stopped with a
    clean checkpoint.
- Only the default resolution drew boxes, in the Drassen probe. At 0, 2
  and 4 the sheet loaded (no failure line in either client's log), but
  there were no militia to draw.
- After the review's fixes the Drassen probe passed again with the same
  numbers: the training note at r5 ended by the right click (`input`), r6
  D13 `[10, 0, 0]`, one box drawn on client A and none on client B, and the
  server's r6 line agreeing.

Negative controls, each seen to fail for its reason (2026-12-12):
- Map-filters probe:
  - `--miss-militia` presses one pixel left of the button: "the Militia
    button did not turn the filter on: the strategic map never showed
    Militia on with no militia box and stock's no-militia note".
  - A client whose Esc no longer ends the note: "the strategic map never
    showed Esc ending the note, Militia still on". The note still showed,
    with `ended` `none`.
- Map-filters probe step 9, one change at a time (after the review):
  - `CancelMapPlot` no longer ending the note: "the strategic map never
    showed Space ending the plot and the note". The plot was gone and the
    note still showed, with `ended` `none`.
  - The map's right click through the plot model's `rightClick()` again:
    "... a right click off the map ending the plot and the note", the same
    state. Space had passed.
  - Esc's note check back after the menus: "... Esc ending the note first,
    the assignment menu still open". The menu had closed and the note still
    showed.
  - The Tactical button ending the note at the press: "... the Tactical
    button leaving the note to the map's going". The map had gone, with
    `ended` `input`.
- Codec: decode without the three reserved-byte checks failed "wrong
  header, version, reserved bytes or flag bits rejected transactionally"
  and "every accepted single-bit mutation has one canonical
  representation".
- Native capture:
  - the flag taken from the counts: "a militia vehicle group counts in
    stock's ranks but not in DoesPlayerHaveAnyMilitia";
  - the militia-forces check removed: the test crashed (SEGFAULT);
  - stock's team walk before the team checks: SEGFAULT at fault 5 (with
    the trainer kept at fault 5, this control passed, so fault 5 now takes
    the trainer off training);
  - stock's militia walk before the group checks: a timeout at 30 s, as
    the walk circles the looped list of fault 2.
- Client core: a same-revision record with other content accepted:
  "regression, the wrong epoch and a same-revision map with other content
  fail the session".
- Policy:
  - greens drawn first: "elites first, then regulars, then greens, a 10x
    box per ten, then a box per one" and "no place from 30 on";
  - Militia on not ending a plot: "Militia on turns Teams off and ends a
    plot", "Militia on turns Items off and ends a plot" and "Militia on
    ends a plot, Militia off does not".
- Ratchet, on a scratch copy, all in one pass:
  - the sheet's load back in the map's own chain: "The client map must load
    stock's militia sheet outside LoadMap's chain ... ('LoadMilitiaSheet' in
    LoadMap)";
  - `DrawMapBoxIcon(` in the client's map: "The client's map must not use
    DrawMapBoxIcon(";
  - `SectorInfo` in the client's map: "The client's map must not use
    SectorInfo";
  - a raw `MapPlot.cancel()` in `StepMapTeam`: "Every plot cancel must go
    through CancelMapPlot ... appears 3 times, not 2", and the merc keys'
    rule;
  - a receipt that waits on the map: "The map record must stay out of
    every receipt's prerequisites: campaignMapDeliveries is named 4 times,
    not 3".
  - The clean tree passes the whole ratchet.
- Ratchet, a second pass after the review, four plants in one copy:
  - `MapPlot.rightClick()` in `HandleMapClick`: "The map's right click must
    cancel through CancelMapPlot ... the Screen calls MapPlot.rightClick(";
  - `MapPlot.synchronize(` in `RenderStrategicMap`: "A plot that can no
    longer go must end through SynchronizeMapPlot ... appears 2 times, not
    1";
  - a note end in `HandleMapExit`: "The map's exit buttons must leave the
    note to the map's going ... HandleMapExit names
    'EndFullEngineCoopClientMapNote('";
  - Esc's note check after the menus: the Screen's note rule, "missing or
    out-of-order 'if (event.usEvent == KEY_DOWN && event.usParam == ESC &&
    !MapContract.confirming() &&'".
  - The clean tree passes the whole ratchet again.

## Wall 4: a hired merc lands while players are in a sector

The wall (`coop-artifacts/designs/walls/REPRODUCTION.md`, wall 4): a hired
AIM merc whose landing came due while a tactical world was loaded stopped the
server. `PrepareCheckedAimArrival` (`Tactical/Merc Hiring.cpp`) refused any
loaded world, and the arrival event then threw on purpose (`Strategic/Game
Event Hook.cpp`): "fatal game-loop exception", exit 2. A won sector runs the
campaign clock, so a merc hired on the map could end the session as soon as
the players went back into a sector.

What stock does:
- `EVENT_DELAYED_HIRING_OF_MERC` runs `MercArrivesCallback` on whatever screen
  is up. Stock never holds a landing back.
- Landing zone not loaded: the merc joins a squad on the strategic map
  (`INSERTION_CODE_CENTER`). The loaded world stays as it is.
- Landing zone loaded: `UpdateMercInSector` puts the merc into that world, by
  helicopter.
- An enemy-held landing zone first moves to the nearest friendly sector
  (`CheckForValidArrivalSector`).
- For a battle, stock delays only meanwhiles and mini events
  (`DelayEventIfBattleInProgress`, 180-300 s later).

What the players see now:
- Landing zone in another sector, players in a sector they hold, no battle:
  the merc lands at once on the strategic map, as stock does. The players
  stay where they are (rule 1).
- Landing zone in the sector the players are in, no battle: the server holds
  the clock and takes both players back to the map, through the shared return
  an ended contract or a battle arriving elsewhere uses (10.7). On the map the
  clock stands still. When the time leader runs it, the merc lands there, as
  stock does on the map (rule 2).
- In a battle the landing waits. While the battle runs in real time it is
  booked again each game minute; turn-based combat stops the clock anyway.
  After the battle, rule 1 or rule 2 applies (rule 3).
- A landing the clock has already passed is booked for the next game minute,
  then lands by the rules above. A warp that skips events leaves one behind:
  stock's auto-bandage and autoresolve, and the map-edge crossing's five
  minutes. Stock lands it at once.
- The landing charges nothing and writes no finance or history line. The
  contract is stock's for the minute the merc actually lands. The merc lands
  once.

Server:
- `ClassifyCampaignAimLanding` (pure, `Ja2/CampaignAimArrival.h`) takes five
  facts and gives the path:

  | State | Path |
  | --- | --- |
  | no world loaded | `Arrive`, as before |
  | combat or enemies in the loaded world | `WaitForBattle` |
  | landing zone is the loaded sector | `WaitForMap` |
  | landing zone enemy-held (stock would move it) | `WaitForMap` |
  | nobody of ours alive in the loaded sector | `WaitForMap` |
  | otherwise | `ArriveBesideLoadedWorld` |

  `CaptureCampaignAimLandingState` (`Merc Hiring.cpp`) reads the facts. The
  last row is stock's own test from `CheckAndHandleUnloadingOfCurrentWorld`.
  The squad placement runs that function, and with nobody of ours in the
  loaded sector it unloads the world from inside the arrival. The first native
  run crashed exactly there.
- The checked arrival takes only `Arrive` and `ArriveBesideLoadedWorld`,
  exactly due. The refusal of any loaded world is gone; the postconditions
  still refuse a merc standing in the loaded sector. Every other proof stays.
- The new `PostponeAimMercArrivalChecked` takes the two waits, and an overdue
  landing whatever its path (`CampaignAimArrivalOverdue`: the request's own
  delayed-hire event behind the clock). Nothing else:
  - It makes the arrival's proofs, with two differences. The event may be
    overdue (a warp that skips events can leave it behind the clock), and the
    contract proof uses the booked minute's day.
  - It books the same event for the next game minute first, with checked
    scheduling. A refusal changes nothing.
  - It then moves the merc's arrival minute and the pending contract end, as
    stock's arrival formula moves it (by whole hours). A 14-day contract's
    `timeCanSignElsewhere` moves with it. The resume classifier's contract
    rule (`DedicatedCoopPendingAimHireEligible`) holds by construction; the
    probe's resume variant resumes a checkpoint that holds such a landing.
  - It checks that exactly two delayed-hire events are left, the executing one
    and the new one, and that the merc is still pending, in no squad or group.
  - No money, history or dialogue. The hook returns, and the dispatcher
    retires the executing event like any finished one.
- The hook asks `PostponeDedicatedCoopAimLanding`
  (`Ja2/DedicatedCoopArrival.cpp`) first. It answers:
  - `Waited`: the event ends there;
  - `Arrive`: the checked arrival runs as before, and its refusal still
    throws, so a malformed event or state stays terminal;
  - `Refused`, a refused booking: the hook throws at once ("checked native
    AIM landing could not wait"), without trying the arrival, which would
    only refuse too.
- A landing into the loaded sector sets `arrivalWaitsForMap`, the flag 10.7's
  postponed battles set. The runtime's peaceful-tactical clock hold and its
  map-return trigger already cover it. A battle, or an overdue landing
  elsewhere, sets nothing.
- The runtime now settles that flag every frame, right after campaign entry
  and whatever its state (`SettleDedicatedCoopArrivalMapWait`). Before, the
  flag was cleared only when asked with the map up, and only the
  peaceful-tactical state asked, always with a world loaded. Once set (by
  10.7 or by a landing) it stayed set after the return, and the next sector
  the players entered sent them straight back to the map; looting, first aid
  and the hideout traversal there were cut off. The installed probe's test
  host asked every frame on the map, which hid it.
- Log lines, one per path:
  - `[dedicated] AIM landing waits for the map: actor=4:11; landing=9,1;
    world=9,1,0; minute=1861->1862; contract-end=13380; overdue=0`,
    `... waits for the battle: ...`, and for an overdue landing elsewhere
    `... waits for the next minute: ...; overdue=1`;
  - `[dedicated] AIM merc landed: path=map; ...` or `path=beside-loaded-world`;
  - a refused postponement: `[dedicated] AIM landing could not wait:
    code=...; mutation=...`, then the server stops (exit 2).

Defaults taken (open to change):
- The next game minute, not stock's 180-300 s: the event and the arrival are
  whole minutes (the arrival proof needs the event at `arrivalTime * 60`), and
  no random draw is needed. The final contract is stock's formula at the
  actual landing minute.
- Not taken: holding the event in place (once the clock passes it, the
  exact-time proof never passes again); holding the clock before the event
  comes due (the runtime would have to predict events inside the fixed-step
  clock, and it cannot apply in a battle); stock's helicopter drop (it needs
  the helicopter state, the drop and its presentation on the client, so it is
  clearly bigger).

Tests:
- `native_campaign_aim_arrival` and `native_campaign_aim_arrival_dispatch`:
  46 new check sites. The postponement runs for 1-, 7- and 14-day contracts,
  the dispatcher for 7 and 14 days:
  - the decision for all 32 combinations of the five facts, against a
    written-out table, and the contract shift against stock's formula;
  - rule 2 on real native state: the arrival refuses before any effect; the
    postponement books the next minute, keeps the end within the hour and
    books nothing while the dispatcher still owns the first event;
  - an unheld loaded world never lands a merc beside it;
  - the real enemy-held landing zone is captured as a reroute and waits; an
    invalid landing zone waits as the loaded sector, and the postponement's
    own landing-zone proof refuses it untouched;
  - rule 3 keeps the landing pending, one event at a time; an overdue landing
    is booked for the next minute and its end moves with the hour;
  - an overdue landing beside a held world, and one with no world, still
    fails the arrival's exact-time proof before any effect, and is booked for
    the next minute, one event;
  - the postponed landing then arrives at its booked minute with stock's
    contract for that minute and no charge, and cannot land twice;
  - the real dispatcher books a landing into the loaded sector for the next
    minute, retires its event and waits for the map; a battle keeps the
    landing pending, one event at a time; an overdue landing beside the
    loaded world is booked again; then the merc lands beside the loaded
    world at its booked minute, on the strategic map, with the tactical
    screen up as on the server; later ticks land nobody;
  - each dispatcher run starts with no map wait; the runtime's settle keeps
    the wait while the world is loaded and clears it once the map is up.
  Dispatch context 1 now loads the landing sector.
- The test's fixture folder now names the mode and adds a random part. ctest
  starts both modes together, their clocks can read the same tick, and the
  dispatch run's cleanup then deleted the direct run's files: the longer
  direct run failed its later hires (4 or 5 in 40 paired runs, and once in a
  full ctest). After the change: none in 60 paired runs.
- Probe unit tests (`full_engine_coop_installed_aim_landing_probe`, 12).

Installed probe (`tests/full_engine_coop_installed_aim_landing.py`): two
clients win the starter battle (seeded). The fixture hook `PollAimLandingSeed`
(`JA2_COOP_ENTRY_AIM_LANDING`) hires the merc and times the landing; the
hiring probe proves the players' own hire through the laptop.
- `--path map`, the reproduced wall: hired on the map to land in A9. A
  follower presses stock's Tactical button and everyone goes back into the
  peaceful A9. After 5 s the host moves the landing to the next game minute
  (stock's contract formula recomputed).
- `--path beside`: the same, with the landing zone in a quiet sector next to
  A9, made friendly (all sectors start enemy-held).
- After a landing that waited for the map (map and battle paths), a follower
  presses stock's Tactical button again and everyone goes back into A9. For
  10 s nobody may be sent back to the map, and the clock must run; then the
  players leave A9 the stock way. This is what the stale map wait broke.
- `--path battle`: stock's `HireMerc` during the starter battle, due at the
  next clock second. The battle runs the campaign clock only in real time,
  until a sighting turns it turn-based (`AdvanceClockFromFixedStep`). The
  first run booked the landing a game minute later, and it never came due:
  the sighting came first, and the clock stood still for the rest of the
  battle.
- `--path map --resume-before-landing`: once the landing waits on the map,
  both clients and the server stop. A plain resume (`plain-resume`, no AIM
  variable) must take the waiting landing; the merc lands once at the booked
  minute after the time leader runs the clock, and the resumed log is the
  evidence (the resumed host seeds and reports nothing).

The test host also reports each wait as it sees it ("aim landing rebooked",
with the money and both ledgers right after it). It no longer asks the
map-wait query, which settles the flag and so hid the stale wait.

Each run checks:
- no failure line, and exit 0 at the stop;
- one hire, one landing and one settled report, by the expected path, at the
  hire's landing zone;
- stock's contract end for the landing minute;
- both clients' rosters show the merc out of transit, in a squad and a group
  at the landing sector, with that contract end;
- the balance and both ledgers unchanged by the landing. The fixture reads
  them just before the landing can come due: at the hire, when the landing is
  moved, and when it waits for the map. On the battle path the victory's own
  history line comes before that;
- no delayed-hire event left, and each wait booked the one landing for a
  later minute;
- the test host saw every wait, and before the victory the money and both
  ledgers right after each wait are the hire's: no wait moves any of them;
- map and battle paths: back in A9 after the landing, no further return to
  the map and the clock runs;
- the stop's checkpoint is newer, holds the landing minute and the same
  mercenary count, with no world loaded.

Installed evidence (2026-12-13), with the final binaries (after the review
fixes below):

| Path | Hire (minute 1860) | Waits | Landed | Back in A9 | Stop checkpoint |
| --- | --- | --- | --- | --- | --- |
| map | on the map, for A9; moved to minute 1861 in the peaceful A9 | map, 1861->1862 | on the map at 1862: squad 0, group 30, A9 | clock 111720 -> 111730, no return | generation 5, minute 1862 |
| beside | on the map, for A8; moved to minute 1861 in the peaceful A9 | none | at 1861 with A9 loaded: squad 1, group 31, A8 | (never left) | generation 4, minute 1861 |
| battle | in the starter battle, for A9, due at once | battle, 1860->1861; then map, 1861->1862 | on the map at 1862: squad 0, group 30, A9 | clock 111720 -> 111730, no return | generation 4, minute 1862 |

- Every path: the contract end 11940 (stock's for the landing minute, from
  the pending 13380); balance 19140, finance 6 and history 7 just before and
  after the landing; no delayed-hire event left; both clients' rosters show
  the merc in that squad, group and sector with that end, and 5 mercenaries;
  the stop's checkpoint has no world and 5 mercenaries; exit 0.
- Map path: the server printed the wait, "a campaign decision needs the map;
  returning to the strategic map", the checkpoint, and the landing after the
  time leader ran the clock. The test host saw the wait with 19140/6/7, the
  hire's values. Back in A9 the server printed no second return in 10 s.
- Beside path: nobody was taken back to the map. The probe then left A9 the
  stock way, and the server stopped with a clean checkpoint.
- Battle path: the battle's clock line at the hire read
  `second=111600; paused=0; turn-based=0; combat=0; enemies=1`. The landing
  waited for the battle (the test host saw 19140/6/6, the hire's values), the
  seeded victory followed, the won A9's clock ran, and the landing waited for
  the map (19140/6/7: the victory's history line came before the wait).
- `--path map --resume-before-landing`: both clients and the server stopped
  (exit 0) with the landing waiting on the map; the checkpoint (generation 4,
  minute 1861) held no world, 5 mercenaries and the landing booked for 1862.
  A plain resume took it: both clients showed the merc still pending for
  minute 1862 with contract end 13380. The resumed server waited no more,
  landed the merc once on the map at 1862 (contract end 11940, squad 0,
  group 30, A9) after the time leader ran the clock, the re-entered A9's
  clock ran (111720 -> 111728) with no return, and the stop checkpoint was
  generation 6, minute 1862. The first try failed in the probe, not the
  game: the resumed fixture needs `JA2_COOP_ENTRY_TEST_MODE=plain-resume`
  (`/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-resume-9p9zryiq`).
- The first battle run booked the landing a minute later and failed: "the
  server never reported the landing waiting for the battle"
  (`/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-battle-7t8iifzv`).
- Evidence: `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-ewpih6zn`,
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-beside-7srfarqm`,
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-battle-wpdlkvfr` and
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-resume-bl02ktrk`
  (`aim-landing-evidence.json` in each). The first evidence, before the
  review fixes: `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-kcapo2kx`,
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-beside-tuhns5x0` and
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-battle-6rol06qh`.

Negative controls, each seen to fail for its reason with the final probe:
- The old refusal restored (no postponement in the hook, and
  `IsJa2TacticalWorldLoaded()` back in `PrepareCheckedAimArrival`'s refusal).
  The map path failed for the wall's reason
  (`/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-y8_gq1p2`): "Installed AIM landing (map)
  failed: server exited during movement certification: 2 (server exited with
  code 2)", with the server's `[dedicated] checked AIM arrival failed:
  code=1; mutation=0` and `[dedicated] fatal game-loop exception: native
  campaign standard exception`, right after the host moved the landing into
  the peaceful A9. The first run of this control, before the review fixes:
  `/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-ehpqvxx7`, the same lines.
- The runtime's per-frame settle removed (the stale map wait). The map path
  landed as before, then failed back in A9
  (`/var/folders/9y/v1xx2nbd5jg8pt7ntqtndr0w0000gn/T/ja2-coop-aim-landing-map-jp0s0eu5`): "the server took the players
  back to the map again (1 -> 2 returns): the landing's map wait was never
  settled; the re-entered sector's clock did not run: 111720 -> 111720". The
  server printed "a campaign decision needs the map" right after "peaceful
  sector entered (9,1,0)", with nothing pending.

Ratchet: new rules pin the decision and its order, the five facts, the
preparation's single read of the decision (no other `IsJa2TacticalWorldLoaded`
there), the overdue event for the postponement only, the postconditions, the
postponement's order (prove, book, then move) and what it must not touch, the
co-op owner, the hook's order, the native tests, the probe registration and
the fixture hook. Nine plants in one scratch copy, each caught:
- the hook without the postponement: "Checked AIM dispatch lost full
  event/actor binding ...";
- `IsJa2TacticalWorldLoaded()` back in the preparation: "Checked AIM
  preparation must read the loaded world only through
  ClassifyCampaignAimLanding";
- a history line in the postponement: "Checked AIM postponement must not use
  'AddHistoryToPlayersLog' ...";
- `result.mutationMayHaveStarted = true;` removed: "Checked AIM postponement
  must prove, book first, then move ...";
- the decision without stock's world-unload test: "Wall 4 landing decision
  lost a path or its order ...";
- `PauseGame()` in the co-op owner: "Co-op AIM landing postponement must
  leave the clock to the runtime ...";
- enemies no longer a battle: "Wall 4 landing facts must read ...";
- the fixture hook not called, and the double-landing test renamed: their
  rules.
The clean tree passes the whole ratchet.

Review fixes (2026-12-13), after two reviews of the diff:
- The map wait never cleared (blocker): see the per-frame settle above. It
  was latent since 10.7; wall 4 made it the normal outcome of a landing.
- An overdue landing that could arrive still stopped the server (blocker):
  the postponement now takes an overdue landing whatever its path, and the
  co-op owner asks it whenever `CampaignAimArrivalOverdue` holds. This also
  removed the earlier "overdue with no world is still refused" limit.
- A refused wait now stops at once, with no misleading arrival line.
- Tests: the reroute and invalid-landing facts on real state, overdue landings
  beside a held world and with none (direct and through the dispatcher), the
  settle, a written-out decision table, the beside landing with the tactical
  screen up, a per-run reset check of the map wait, the waits' ledgers in the
  probe (a battle wait that wrote a ledger line passed before), the re-entry
  after a map landing, and a resume of the checkpoint that holds a waiting
  landing.
- Ratchet: the runtime must settle the map wait right after campaign entry,
  before any state's code; the settle clears only with the map up; the
  overdue fact; the preparation's overdue rule; the owner asks it, stops on a
  refusal (`Refused`) and the hook throws on that; the seeding hook must not
  ask the settling query. Five plants in one scratch copy, each caught:
  - the runtime's settle commented out: "The runtime must settle the map wait
    every frame right after campaign entry, before any state's own code";
  - the owner without the overdue test: "Co-op AIM landing must wait only
    through the checked postponement (the two waits or an overdue landing)
    ...";
  - the seeding hook asking `DedicatedCoopArrivalWaitsForMap()` again: "The
    wall 4 seeding hook must not call 'DedicatedCoopArrivalWaitsForMap' ...";
  - the hook trying the arrival after a refused wait: "Checked AIM dispatch
    lost full event/actor binding ...; missing or out-of-order 'if (wait ==
    DedicatedCoopAimLandingWait::Refused)'";
  - the preparation taking an overdue landing only while waiting: "Checked
    AIM preparation must take the landing path from the one decision ...".
  The clean tree passes the whole ratchet again.

Known differences from stock, for later slices:
- No helicopter drop into a loaded sector. A landing into the players' sector
  waits for the shared return and lands on the map. A player who goes back
  into that sector (stock's Tactical button) before the time leader runs the
  map clock is sent back again a game minute later, until the merc has
  landed.
- An enemy-held landing zone while players are in another sector waits for
  the map. Stock moves the landing zone at once, with its message box.
- A loaded world with nobody of ours alive in it waits for the map. Stock
  would unload it from inside the arrival.
- Stock never delays a landing for a battle: a landing elsewhere goes onto
  the strategic map at once, and one into the battle sector drops in by
  helicopter. Co-op waits until the battle is over, a game minute at a time.
- An overdue landing lands a game minute after the clock passed it; stock
  lands it at once.
- A 14-day contract's `timeCanSignElsewhere` moves with each wait, and stays
  moved after the landing. Stock never touches it at arrival; it keeps the
  value from the hire. The arrival's 14-day proof needs the two equal.

Open, not fixed here (each predates wall 4):
- A battle stop with a merc still pending waits for a quiet turn that never
  comes. The first battle run's failed stop logged "busy actors=2 (first
  slot 4, hazards 0x40024)", slot 4 being the pending merc. A native check
  (`CaptureJa2TacticalCheckpointReadiness` right after a checked hire) shows
  why: a pending merc, never placed in a world, carries the
  `RouteContinuation` hazard (0x20), its reserved movement grid being 0
  rather than `NOWHERE`. So any pending hire blocks a battle stop's save
  until the deadline, which then stops with the last checkpoint. Wall 4 only
  makes such a merc stay pending through more battles. The fix belongs to
  the battle checkpoint's actor scan (away actors), not to the landing.
  Fixed since: see "A battle could not be saved while a hired merc was on the
  way".
- A checkpoint that holds an overdue landing (a stop requested during
  auto-bandage, whose warp skipped the event) cannot be resumed:
  `DedicatedCoopPendingAimHireEligible` refuses an overdue pending hire, and
  its unit test pins that. The landing itself would now be booked again on
  the resumed map. Fixed since: see "A save with a landing behind the clock
  could not be resumed".

## Wall 2: two squads to one enemy sector (the coordinated attack)

The wall (`coop-artifacts/designs/walls/REPRODUCTION.md`, wall 2): a squad
reaches an enemy sector while another squad is on its way there. Stock asks
"Enemies have been detected in sector B9 and another squad is about to
arrive.  Do you want to coordinate a simultaneous arrival?". The server held
that as a `CoordinateAttack` decision nobody could answer, so the campaign
clock never ran again. Two players with a squad each meet this in their first
joint attack.

What the players see now: stock's question in stock's YES/NO box on the map,
on both clients, with stock's text ("Bloodcats" in a lair, and stock's plural
when several squads are on their way). Y or Enter is YES, N or Esc is NO, or a
click. Either player answers; the first answer counts.
- YES: the first squad goes back on the road and waits. All squads on their
  way arrive at the last one's minute and fight together. No second question.
  If the enemies have left by then, every squad goes on with its route.
- NO: the first squad's battle starts at once. As in stock, nothing is asked
  about militia next door on this path. The other squad keeps coming; after
  the battle it walks into the won sector. Its arrival while that sector is
  still loaded is covered in the walls 3/3n section.
- Time stays paused after either answer until the time leader runs it.

Server:
- `AnswerDedicatedCoopArrivalCoordination` (`Ja2/DedicatedCoopArrival.cpp`)
  proves the exact decision, minute, encounter and squad first. A change
  refuses both answers and changes nothing.
- YES runs stock's own `PrepareGroupsForSimultaneousArrival` through the thin
  `PlanHeadlessSimultaneousArrival` (`Strategic/Strategic Movement.cpp`). Stock
  leaves the first squad's mercs marked as arrived while their group travels;
  co-op puts them back on the road, since the roster and the save check merc
  and group together. Then every squad must have exactly one arrival event at
  the shared minute, or the run stops by name ("coordinated arrival could not
  be scheduled").
- The first arrival took a step off each merc's route. YES puts it back at the
  front, as stock does when a squad turns round. Stock's YES does not: there a
  squad with a route past the battle sector stops early and keeps a leftover
  route, which co-op's travel order would refuse for good ("busy").
- NO queues the squad's own `Battle` decision (a higher ID) from the unchanged
  state, with its militia answer already Declined.
- A waiting squad has travel time 0, as in stock (a value would award travel
  experience for waiting). The resume check
  (`DedicatedCoopEstablishedGroupConsistent`) now accepts that; the one
  matching arrival event is still required.
- Wire: campaign actions 24 (YES) and 25 (NO); the arrival record's
  `severalSquads` (status byte 74, bit 64) and encounter code 7 for bloodcats.

Tests:
- `native_coop_arrival_tests --coordinate-together` and `--coordinate-alone`
  run the real clock, arrival and planning code: the question, six changed
  contexts that refuse both answers without drawing a random number, the
  shared arrival with both mercs, no training from waiting, the lone battle
  with militia next door, the plural and bloodcat facts, and YES refused when
  nobody is on the way any more. The shared wait is 45 minutes, past stock's
  30-minute arrival warning.
- `--coordinate-onward`: the route goes on past the battle sector and the
  enemies leave before the shared minute; the squad walks on to the end and
  takes a new order. Without the restored step it fails there.
- `--coordinate-three`: two squads arrive in the same minute, a third later.
  All three fight at the shared minute, and a retreat sends each back the way
  it came.
- Unit tests for the record, the action policy, the box model and the resume
  check.
- `full_engine_coop_installed_coordination.py` (new, seeded: the test host
  splits the A9 squad and garrisons B9; the players send both squads and
  answer). Runs of 2026-12-15, evidence under `coop-artifacts/probe-evidence/`:
  - YES (`ja2-coop-coordination-together-v22fc8mn`): squads due at minutes
    1949 and 1960. Both clients showed the question at 1949. After YES the
    first squad waited on the road; both stood in B9 at 1960, all 4 mercs
    entered, the seeded victory returned to the map, clean stop checkpoint.
  - YES, then both clients and the server stopped while the squad waited, and
    a plain resume (`ja2-coop-coordination-together-resume-x2l2xlla`): the squad
    still waited for minute 1960 and all 4 mercs entered B9. This run ends
    there: the resumed host seeds no victory.
  - NO (`ja2-coop-coordination-alone-0_uprl7w`), with militia in A9: 2 mercs
    entered B9 at 1949 with no militia question. Later the second squad walked
    into the won sector with no question, clean stop checkpoint.
  - The same three passed again after the review fix, with the committed code
    (`ja2-coop-coordination-together-qcjay9gu`, `-alone-_a4ak5fg` and
    `-together-resume-5ppcrl_t`).

Negative controls, each failing for its reason:
- the server refuses the answer (`ja2-coop-coordination-together-xdnd1xxs`):
  "campaign action lacks an exact authoritative Applied receipt", and the
  decision stayed pending;
- NO without the Declined militia answer
  (`ja2-coop-coordination-alone-b8rparqb`): "the B9 battle is not prepared for
  2 mercs", the server logging "militia reinforcement decision required".

Ratchet: new rules pin the stock planning entry, the answer's order and what
it must not touch, the runtime dispatch, the wire, the box and its input
order, the resume check, the native cases and the probe. Six plants in one
scratch copy, each caught: the Declined answer removed, `UnPauseGame()` in the
answer, the zero travel time refused again, the status mask widened, the box's
input call removed, and the seeding hook answering by itself. The clean tree
passes the whole ratchet.

Not supported:
- A militia squad or a vehicle as the first to arrive: co-op orders neither to
  another sector. Both answers are refused by name.

As in stock: only the squad that asked goes back on the road. One that arrived
in the same minute stays in the enemy sector, without a battle, until the
others come.

Review (2026-12-15, one independent reader of the diff) found the lost route
step above; it was fixed before the commit. It also asked for the onward,
three-squad, long-wait and retreat tests, and for the record rule that one
decision never changes its enemy.

Open, not fixed here (older than wall 2):
- Stopping the server while a merc says a line fails the final save
  ("checkpoint not eligible; reason=dialogue active", exit 2) and leaves the
  last save standing. Seen when the probe stopped right after the second
  squad's arrival line (`ja2-coop-coordination-alone-ge3fi6hb`). The probe now
  waits for the line to end. Fixed since: see "Stopping the server while a merc
  talks".

## Walls 3 and 3n: an army group comes for the sector the players are in

The walls (`coop-artifacts/designs/walls/REPRODUCTION.md`, walls 3 and 3n):
the players are still in a won sector, its world loaded and the clock running,
and an army group arrives in that same sector: a counterattack while the
players are still looting.
- With militia next door the server stopped: stock's "Call reinforcements to
  A9 from adjacent sectors?" box had no co-op answer.
- Without them it froze with no message. Stock had opened its pre-battle panel
  on the server, where nobody can click.

What the players see now: what they already saw for an attack elsewhere
(slice 10.7). The clock holds, everyone goes back to the map, and the campaign
is saved there. When the time leader runs time, the attack is an ordinary
battle on the map: the militia question first if militia stand next door, then
the pre-battle panel. After Go To Sector the mercs stand on the tiles they
stood on before (checked in both runs below).

Server: `PostponeDedicatedCoopArrivalForMap` (`Ja2/DedicatedCoopArrival.cpp`)
no longer skips the loaded sector. The arrival is booked one game minute later
before the group moves, so no soldier steps into the sector the players are
in, and no random number is drawn. It logs "battle arrival waits for the map".

Differences from stock:
- The attack comes one game minute later, and only once the leader runs time
  on the map. The players can send squads away first.
- Stock plays the battle in the world that is already loaded. Co-op loads the
  sector again.

Unchanged:
- A battle already going on in the sector, or an enemy known there: stock adds
  an arriving group to it as reinforcements and asks nothing. Stock marks the
  enemy as known whenever combat starts, also against civilians or bloodcats.
- A squad of ours that walks into the loaded sector: stock adds its mercs to
  the sector. This had never been tried with clients connected. It works, and
  now has its own probe.

Tests:
- `native_coop_defensive_arrival_tests --loaded-sector`: combat and a known
  enemy leave the arrival alone; peace books it again exactly one minute
  later, with nothing moved, drawn, boxed or locked; back on the map the same
  arrival is the ordinary `Battle` decision.
- `full_engine_coop_installed_loaded_attack.py` (new, seeded: the test host
  sends three soldiers from A8 and wins the battles). Runs of 2026-12-15,
  evidence under `coop-artifacts/probe-evidence/`:
  - militia in B9 (`ja2-coop-loaded-attack-militia-woydfw21`): the attack was
    due at minute 1862. Everyone returned to the map, the question came on both
    clients at 1863, the non-leader called the militia (0 to 6 in A9), all four
    mercs entered, the seeded victory returned to the map, clean stop
    checkpoint.
  - nobody next door (`ja2-coop-loaded-attack-none-uxfvu99l`): the same,
    without the question.
  - In both, a player first walked a merc three tiles away; after Go To Sector
    all four mercs stood where they had stood.
- `full_engine_coop_installed_squad_joins.py` (new, seeded: the test host
  splits the squad, empties B9 and shortens the last walk; the players send the
  squad and enter A9). `ja2-coop-squad-joins-dfi6gvty`: two mercs walked into
  the loaded A9, both clients showed them at the same tiles, nobody was sent to
  the map, and their owner walked one of them.

Negative controls, with the loaded sector skipped again:
- militia (`ja2-coop-loaded-attack-militia-uvdfsr_o`): the server exits 2 with
  "native prompt ... has no co-op answer: Call reinforcements to A9";
- nobody (`ja2-coop-loaded-attack-none-leykiqp2`): "secured sector contested",
  then nothing for 200 seconds;
- the native case fails on the missing wait.

Not tested:
- A group arriving in the loaded sector during a battle there, with clients
  connected.

Seen on the way, not fixed here: with two squads in one sector, a click on
that sector plots a route for the first one. Stock opens its move box to
choose. The team list's Destination column is the way to send the other squad
until the move box exists (item U15).

## Decisions over the tactical view, and a Meanwhile scene during a merc's line

Two faults in code that was already pushed, both found by forcing wall 2's
battle to open as an ambush.

### The surrender box never appeared

When the army offered surrender during a battle, nobody could answer. The
client emptied its controller while a decision stood, so no merc was selected.
The tactical panel is still drawn under the box and refuses a frame with nobody
selected while the player owns a merc. Every frame failed ("passive
control-feedback refresh failed", about 5000 times in four minutes), the view
was rebuilt without end, the box was never drawn, and the server waited for an
answer that could not come. A battle's notice, and a Meanwhile scene over a
loaded sector, take the same path.

Now `FullEngineCoopClientController::hold` closes the targeting modes, the door
menu, first aid and the inventory, and keeps the selected merc. All three
decisions use it.

### A Meanwhile scene that starts while a merc talks stopped the server

`BeginMeanwhile` locks the pause (reason 6). Stock asks only once nobody talks,
and the end of a merc's line releases the pause lock (`HandleDialogue`). Stock's
message box then locks it again. Co-op's held scene did not: it found no lock
and stopped the server ("invalid native meanwhile context", exit 2). It now
takes the lock again when it is free. Another owner's lock is left alone and
still stops the run; the log line now names what it found.

Tests:
- `TestStandingDecisionClosesModesAndKeepsTheMerc` checks the held controller
  against the panel's real rule, with the old empty view as the failing case.
- `native_coop_meanwhile_tests --after-a-line` ends a line before the scene is
  asked; without the fix it fails with no pending scene. `--foreign-lock`:
  another owner's lock is not taken.
- `full_engine_coop_installed_coordination.py --ambush` (new option): the test
  host turns on stock's `gfAutoAmbush`, so the battle starts on the army's
  turn. The probe passes granted interrupts, answers a surrender offer with NO
  through the box, and wins again when stock sends troops from next door.
  Runs of 2026-12-15, evidence under `coop-artifacts/probe-evidence/`:
  - YES, both squads: `ja2-coop-coordination-together-ambush-641j838_`
    (surrender answered, 5 interrupt passes, a second wave), `-20wgwf_r` (a
    second wave) and `-ixctv4ip`.
  - NO, the first squad alone: `ja2-coop-coordination-alone-ambush-tajxbcp4`
    and `-a8oq5r7i`, both with the surrender answered and, on the way back, the
    Meanwhile scene skipped.
- Before the fixes: two runs looped on the missing box, and
  `ja2-coop-coordination-alone-ambush-68_ux_nt` stopped on the Meanwhile scene
  while a merc's line ended.

The ambush is a real fight with real dice. In one run of six the army killed
both mercs of the lone squad before the host could seed the win, and the probe
reports that as a failure ("native starter victory failed to resolve").

Stock behaviour worth knowing: when the last enemy falls and the army knows of
the mercs, waiting troops from next door enter at once
(`AddPossiblePendingEnemiesToBattle`). Combat mode ends first, so for some
seconds the fight looks won while wounded mercs go on bleeding; then it starts
again. The sector counts as secured only after the last wave.

Ratchet: new rules pin the held controller on all three decisions, what it
closes, the retaken lock and its order, and the test cases. Two plants in a
scratch copy, each caught: the old empty view in the surrender branch, and the
lock taken over from another owner.

## Wall 1: the army attacks a sector where a merc is on assignment

The wall (`coop-artifacts/designs/walls/REPRODUCTION.md`, wall 1): a merc
trains militia in a town (or doctors, heals, repairs) and the army attacks that
sector. The battle decision said "not supported yet" for good. No
time could run and nothing could be saved, so the campaign was over.

What the players see now is stock's own flow. The merc counts as a defender and
the pre-battle panel opens with Go To Sector and Retreat.
- Go To Sector: the assignment ends and the merc joins a squad in that sector,
  or gets a new one. They fight like everybody else.
- Retreat: the same, and then they leave. A merc who landed in the sector has
  no way back; stock sends them through the first open side (north, east, west,
  south). The army goes after them, five minutes behind.
- A half-finished militia session keeps its progress and its paid fee. Ordering
  the training again costs nothing.

Server ("Strategic/PreBattle Interface.cpp"):
- Preparing, entering and retreating refused every merc on an assignment. They
  now leave out exactly the mercs stock leaves out of a battle: in transit,
  captured, dead, on a mini event, on a rebel command mission. A dead merc who
  still lies in the sector used to block both answers too.
- The retreat checks every group's way out before anything changes. Then it
  regroups, as stock's retreat does first, and only then lists who leaves:
  a merc's own group ends when they join a squad.

A crash in stock's code, fixed on the way ("Strategic/Strategic Movement.cpp"):
`RetreatGroupToPreviousSector` picks a side for a group without a previous
sector and calls itself. After that inner call had moved the group, the outer
one went on with no direction and aborted the game ("attempting illegal move").
Single player has the same fault, from reading the code: the panel picks a side
only for the first such group, so a second one crashes the retreat.

Still refused, by name, before anything changes:
- A vehicle or a spy as the group that answers for the sector. Co-op has no
  vehicles and cannot send spies.
- A sector with every side closed: no retreat.

Only unconscious mercs in the sector: stock goes to autoresolve there. Co-op did not
have that for mercs at the time and held the campaign for ever; it does now, see "The
army came where every merc was unconscious".

Tests:
- `native_coop_on_assignment_battle_tests` (new, real squads and groups): a
  trainer who landed there, a sleeping patient, a trainer with a squad, a squad
  with a dead merc beside it, two squads of which one landed there; and a
  captive, a spy, a vehicle and a closed sector, refused with nothing changed.
  Go To Sector passes every merc check and stops at the fixture's missing map;
  the retreat is checked for group, squad, side, minute and arrival event.
- `full_engine_coop_installed_training_attack.py` (new, seeded: the test host
  makes Drassen player-held, puts the mercs in D13 and sends three soldiers once
  the training has made progress; the players order the training, pay, run the
  clock and answer). Runs of 2026-12-15, evidence under
  `coop-artifacts/probe-evidence/`:
  - Go To Sector (`ja2-coop-training-attack-enter-j7j5ot0j`): $750 was paid, the
    army came at minute 1922 with the session at 3%. The trainer and a squad mate
    fought on one squad, won (seeded victory) and went back to the map. The
    training was ordered again for nothing, still at 3%. Clean stop checkpoint.
  - Retreat (`ja2-coop-training-attack-retreat-voty4ugk`): a trainer alone who
    had landed there left on a squad and reached C13, with the army on its way
    from D13 to C13. Clean stop checkpoint.
- Rerun on the same binaries, all passed: paid militia in Drassen, the
  coordinated attack answered NO, and the retreat from A10.

Negative controls, with the old refusals back:
- alone (`ja2-coop-training-attack-retreat-ys8c5ioh`): "native pre-battle
  remains pending", no decision the players can answer, the final save refused;
- with a squad mate (`ja2-coop-training-attack-enter-iih202pi`): the panel
  opens, but Go To Sector does nothing;
- natively the trainer, the patient, the trainer with a squad and the two squads
  fail; with the dead no longer left out, the case with a dead merc fails;
- without the `return` in stock's retreat, the two-squad case aborts.

A probe fixed on the way: `full_engine_coop_installed_campaign.py
--battle-choice retreat` had failed since 2026-12-13, also without this change.
It ran the five-minute walk home at 60 minutes a second, missed that the clock
had run, and pressed again, into the pursuing army. It now uses the five-minute
speed (three runs, three passes).

Ratchet: the rules pin stock's list of mercs who stay out, the two refusals co-op
adds, no `ON_DUTY` gate in the three steps, the regrouping before the departures,
stock's first open side, the `return`, the native cases and what the seeding hook
may not do. Seven plants in a scratch copy, each caught.

## Stopping the server while a merc talks

A save cannot hold a line of dialogue. Stopping the server (Ctrl-C) while a merc
said one, for example right after a squad arrived, failed the final save
("checkpoint not eligible; reason=dialogue active", exit 2). The next start went
back to the last save.

Now a stop on the map waits for the line to end, usually a few seconds, and then
saves. No time passes meanwhile. The wait ends after 60 seconds at most, and a
second Ctrl-C stops at once, both with the last save as before. A stop in a won
sector, which first returns to the map, waits there in the same way.

A box with a single button (a battle's outcome, a lost sector, a scene to skip)
holds a save in the same way, and leaves nothing to decide. A stop presses that
button itself, as a player would, waits until the consequences are in (a skipped
scene can send an army), and then saves. The same 60 seconds and the same second
Ctrl-C end that wait.

A decision the players still owe on the map (to fight or retreat, for example)
does not end by itself, so a stop does not wait for it. Since 2026-12-16 it goes
into the save, see the next section. Not changed: an open surrender offer is not
saved, and the final save is still refused then.

Tests:
- `coop_secured_sector_stop_tests`: the wait, its deadline, the second signal, a
  failed server, and no wait anywhere else than on the map.
- `full_engine_coop_installed_training_attack.py --answer retreat
  --stop-while-talking` (new option): the server is stopped during the trainer's
  arrival line in C13.
  - `ja2-coop-training-attack-retreat-l6okdnvf`: it waited for the line, saved
    minute 1927 and exited cleanly.
  - Negative control, the server from before this change
    (`ja2-coop-training-attack-retreat-ot8a56pg`): "reason=dialogue active", exit 2.
- `full_engine_coop_installed_militia_battle.py --stop-at-notice` (new option): the
  server is stopped while both players see the outcome of a militia battle.
  - `ja2-coop-militia-battle-xv4d8hyf`: it closed the box, waited, saved checkpoint
    3 on the map and exited cleanly.
  - Negative control, the server from before this change
    (`ja2-coop-militia-battle-zgu09w2j`): "reason=dialogue queue not drained", exit 2.
  - Not yet seen on an installed server: a stop with a scene open.

## Stopping the server while a decision is open (6.5)

An evening often ends at the pre-battle panel: the squad ran into the army, and
the players want to fight that tomorrow. Stopping the server there failed the
final save ("checkpoint not eligible; reason=dialogue queue not drained", exit
2), and the next start went back to the last save, up to ten minutes earlier
and before the trip.

Now the stop saves the open decision with the campaign, and the next start asks
it again: the same question or panel, in the same sector, at the same second,
with the clock standing still. This holds for everything that can wait for an
answer on the map: stock's "noticed someone" box, the simultaneous arrival, the
reinforcements from next door, and the pre-battle panel (a battle, an ambush, an
attack on the militia, also several in one minute).

- A prepared battle comes back as it was prepared. Stock rolled its dice then
  (ambush or not, who retreats, who deploys), changed morale and woke the mercs.
  The save holds the outcome, so the resume repeats none of it, and stopping and
  starting again cannot turn an ambush into something better.
- The decisions are one optional section of the save (`ARRV`,
  `Ja2/DedicatedCoopArrivalSaveState.h`). A save without open decisions is the same
  as before. A server from before this change refuses a save that has the section.
- At the start each decision must still fit the loaded campaign: the group stands
  in that sector at that second, and a prepared battle counts the same mercs.
  Otherwise the server stops with "the saved arrival decisions do not fit the
  loaded campaign".
- Only the last save of a stopping server does this. The saves during play (every
  ten minutes, on a pause, after a battle) still wait until the players answered.
- Not saved: an open surrender offer, and a battle that failed to prepare.

Tests:
- `native_coop_arrival_saved_*`: fifteen of the arrival tests again, each stopped and
  resumed before the answer, where it applies also before the preparation. The
  saved bytes make a round trip, damaged bytes and a campaign that does not fit are
  refused, and the resume draws no random number.
- `full_engine_coop_installed_decision_resume.py` (new): two players win A9 and travel
  towards Drassen. At the first battle (B11) the server is stopped and started again,
  twice. Both players see the same panel each time: sector, enemies, mercs, buttons
  and time.
  - `--answer enter`, `ja2-coop-decision-resume-s1wgr542`: then they enter B11, win it
    (seeded) and return to the map.
  - `--answer retreat`, `ja2-coop-decision-resume-tjnpqzsu`: then the squad retreats.
  - Negative control, the server from before this change
    (`ja2-coop-decision-resume-8lbzoe6q`): the final save is refused, exit 2.
- `full_engine_coop_installed_coordination.py --resume-while-asked` (new option): the
  server is stopped while both players see stock's question about the simultaneous
  arrival. The resumed server asks it again, and YES plans the arrival for the squad
  (`ja2-coop-coordination-together-asked-again-vgzca9_r`), NO starts its battle
  (`ja2-coop-coordination-alone-asked-again-doh23brw`). Both battles are entered and won.
- Only tested natively: the "noticed someone" box and the reinforcement question.

## The server froze after about a dozen sectors

On the tour of the towns the server stopped answering at the end of the battle in
Alma's I13, the twelfth sector: it counted for ever. Two faults together:

- **Slots stayed behind.** Everybody in the sector takes a slot in one list. Stock's
  removal (`TacticalRemoveSoldierPointer`) marks a person inactive and then deletes them;
  the delete looked up their identity, and that lookup only finds active people. So
  nobody's slot was ever given back, and every sector added its people to the list: 108
  slots for 36 people in the fifth sector. The delete now takes the identity from the
  record itself (`GetJa2TacticalRecordId`). The same lookup kept the delete from taking
  the person out of squads, vehicles and strategic groups, where other code usually had
  done it already.
- **An 8-bit counter.** When somebody dies, everybody forgets them as a target
  (`RemoveManAsTarget`). Stock counts the slots there in 8 bits. From 256 slots on that
  count starts again at 0 and never ends. It now counts far enough, since a big battle
  alone can come close to that number.

The first fault is not stock's: it came with the retired actor arrays
(2026-07-29) and is in the single-player game and the alphas from then on as well. Other code that walks the
list only got slower. clang-tidy's `bugprone-too-small-loop-variable` found no other
loop over people with a counter that is too small.

Tests: `native_campaign_aim_arrival` removes a landed merc as stock does (no slot stays;
with the old lookup one does) and lets three hundred people forget a dead one (with the 8-bit
counter the test never ends). The tour checks in every sector that it uses no more
slots than the fullest one so far had people.

## A fought battle: what it found

Every battle probe so far ended its fight with a seeded victory. A new one,
`full_engine_coop_installed_fought_battle.py`, plays the starter battle in Omerta
for real, with the shipping server: two clients walk, look, shoot, reload and end
turns for their own mercs, on what they are shown. It found these faults, which a
playtest would have met too.

Three of these battles were won so far, in 45 to 79 turns and 7 to 10 minutes,
with one or two of the four mercs down: `ja2-coop-fought-battle-ob3iadt3`,
`-mov8mqp9` and `-q8dhrf0o`. The test players are poor shots and have no plan, so
they also lose (`-3x37h04r`, `-jqygvwa3`); a lost battle is reported as lost. One
battle of one sector says nothing yet about larger ones.

`--stop-at-turn N`, `--stop-after-a-death` and `--stop-in-real-time` stop the
server once during the fight. It saves the battle, a new server resumes it, both
players come back and fight on. `-dlbnc110` was stopped in turn 14, with a body on
the ground, resumed, and won in turn 54. `-j82jgpgp` was stopped in turn 7,
resumed, and fought to its end in turn 62, which the players lost.

### The server stopped when a merc stood on a plain item

The list of items on a merc's own tile refused an item without a status kind: a
can, a letter, camouflage, or a fallen merc's belongings. The refusal failed the
merc's whole private inventory, and the server exited with "native inventory
capture failed". Such items are valid in a pocket and now also on the ground, in
the server and in the client's pickup panel. They have been admitted since
2026-11-24, so every build since then has this fault.

If a capture ever fails again, the log names the step, the merc and the tile.

Tests: `authoritative_ground_pickup` puts an item of each class under a merc;
`coop_inventory_protocol` and the client's inventory panel take a plain item.
With the old rule both native tests fail. Evidence: `ja2-coop-fought-battle-sjw533di`
(a merc stepped on a dead one's tile in turn 130).

### A merc who stopped on the way took no new order

A merc who stops with route left (an enemy comes in sight, an interrupt, no
points) keeps the route and a frozen walking pose. Stock takes a new order then.
Co-op did not:

- a new walk was refused ("unconsumed path"), and so was one for a cowering merc;
- an order that turns the merc (shoot, throw, strike, turn, change stance) made
  them walk the old route on. The shot never came, and the battle waited for it
  for good;
- a merc who had finished a crawl and was told to shoot or turn another way did so
  lying in the crawling pose, without getting up. That shot never came either, so
  crawling and then shooting froze a battle every time.

Now a new walk replaces the old route, and the other orders end it first with
stock's own stop, which costs no points, also when only the crawling pose is
left. The same goes for what a battle leaves
behind: it can end while a merc still has steps of an old route, and that merc
then refused every walk in real time.

In real time two more mercs stop for good: one who walks until out of breath,
falls and gets up again, and one whose route is longer than the thirty steps it
stores and finds no further way there. After a quiet battle the whole squad can
end like that, and then nobody could be told to walk any more. They take a new
order now, as in stock.

First aid, a pickup and moving items were still refused for such a merc, and so was
another destination for a merc walking in real time. Both are gone: see "A merc on the
way took no other order".

Tests: `native_coop_move_preflight` halts a real walk and then gives each order.
Without the change the turn order alone walks the merc two tiles on, for 10
points. Evidence: `ja2-coop-fought-battle-xuxmxxwx` (walks refused) and
`-23dcfhlo` (a prone merc told to shoot crawled three tiles instead), and
`-77jfj0sr` (two mercs refused 4944 walks after the battle went quiet),
`-o8o6nthu` and `-ye1mhoix` (a shot at the end of a crawl), and `-dpvuaadc`
(three mercs stuck in real time).

### An interrupt that nobody resolved froze the battle

In stock the merc the player has selected resolves an interrupt raised by
turning, kneeling, reloading and the like. The server has no selection, so such
an interrupt could stay pending, and every order was refused. Now the merc who
paid for the action resolves it.

An interrupt can also miss the point where stock resolves it: a merc collapsed
out of breath in the middle of a step. When the merc who raised it has not moved,
turned or changed pose for 3 seconds, the server settles it and logs "interrupt
left pending".

Evidence: `ja2-coop-fought-battle-mjfktvyk` (frozen in turn 49) and `-77jfj0sr`
(the collapse).

### The start of the players' turn skipped stock's own work

The server does not run stock's `StartPlayerTeamTurn`, which is mostly interface.
Three things in it are not, and now run on the server too:

- the count of quiet turns: after two turns without contact, stock returns to
  real time. In co-op a battle never did, so players had to end turn after turn;
- the release of the enemy turn's interface lock, which also locks the clock
  ("native pause lock held", reason 16);
- dropping an interrupt left over from the start of the turn.

That lock also came from other places in a battle (an enemy's interrupt, a shot)
and was not always released, which held every save until the next turn. The
server has no player's interface, and the clock stands still in turn-based combat
anyway, so it no longer takes the lock there. Outside a battle it stays stock's.

Tests for both: `native_coop_remote_attack_completion`.

### An attack that never came froze the battle

Both players wait for an attack until it ends, and nothing else can be ordered or
saved meanwhile. Stock can drop an attack before its first round, and takes the
next order as if nothing happened. The server went on waiting, for good, when:

- an interrupt came while the merc still rose, knelt, turned or raised the weapon
  for it, or an enemy came in sight then. The attack now ends as "interrupted"
  and the players give their next order;
- the merc could not begin it at all: collapsed, out of breath, in deep water, in
  the middle of a climb or jump, or straight below the enemy. Such an order is
  refused now, as by stock's cursor;
- a burst or a shot of somebody else ended just then. It was booked as the end of
  the waiting attack, which was then fired all the same. The end of an attack now
  belongs to whoever began it. That includes a grenade's, which was booked on
  whichever merc the server had selected, with the wrong suppression.

A hit that knocks the weapon out of the attacker's hand before the first round
used to stop the server; it ends the attack. For anything not foreseen here there
is a net: when the attacker has not moved, turned or changed pose for 3 seconds
and nothing is in the air, the server ends the attack and logs "attack left
pending".

Tests: `native_coop_remote_attack_completion --attack-lifecycle`,
`native_coop_move_preflight`. Evidence: `ja2-coop-fought-battle-u5u9uyc_` (a
collapsed merc was told to shoot) and `-_eqb7iz7` (a shot ended on paper).

### What a dropped throw, jump or turn left behind

- A throw takes the grenade out of the hand when it is ordered. Interrupted before
  the throw, it stayed "in the air": the merc could not shoot, throw, strike or be
  saved. It goes back to the hand, or to the pack when there are more of them in
  the hand. Stock lost it in that last case.
- A merc who turned for a throw or a climb that was dropped counted as turning
  from then on, and refused every walk.
- A fence jump at the end of a walk, or one stopped by an enemy in sight, left the
  merc locked for the rest of the battle.
- An interrupt raised by an enemy's last step, in their own interrupt, held the
  players up for 3 seconds after it.
- A turn order was carried out without the points for it.

Tests: `native_coop_remote_attack_completion`, `native_fence_path_start`,
`native_coop_move_preflight`.

### The server opened screens that nobody can click

- When every merc was down and militia still fought, stock goes to the autoresolve
  screen. The server went there and never came back. Now the militia fight on in
  the sector, and the server ends the players' turns, each after two seconds,
  since nobody can give an order. It logs "no merc can act".
- A merc who reached a door that had been closed and locked on the way opened
  stock's door menu on the server, which stops the clock. Now they stand at the
  door, where their player has the door orders.

Tests: `native_battle_resolution`, `dedicated_coop_tactical_host`,
`native_coop_move_preflight`. Not yet seen on an installed server.

### Enemies were cut off in the middle of a burst

Stock ends an enemy's turn after 30 seconds, by the clock on the wall, for the
case that they got stuck; a player can also press Esc. A busy server needs longer
for a long turn. It then cut a burst short, and its last bullets landed in the
players' turn. On the server the 30 seconds now start again whenever the enemy
moves, turns, pays points or fires, up to two minutes in all.

Many of these limits were real, though: an enemy who wanted to punch a fallen merc
from beside their legs never began, and stood still for the 30 seconds in every
turn (see "Someone who lies down covers more than one tile").

Test: `native_ai_deadlock`. Evidence: `ja2-coop-fought-battle-_eqb7iz7`.

### An order sent again lost what came after it

When the client sends an order again by itself ("The client sends a command again
when it was only behind"), the new try gets a new number. The client showed that
number as a new order. A locked door's menu, and the walk to a patient, an item or
an exit, wait for the answer to the number they know, so the menu never came and
the merc walked up and did nothing.

The order now keeps the number it was first sent as, while it is outstanding and
in its answer. A refusal that is followed by another try is not shown. The last
one is, also when the try could not be sent because the merc was handed over.

Test: `full_engine_coop_client_tests`. A probe that takes a later number for this
order's answer too still works; the number just no longer changes.

### Orders got lost while another merc walked

While any merc walks, the server publishes a new state many times a second. It
refused every order that was given on a state before the latest change, the client
tried three more times within a fraction of a second, and then the order was gone
without a word. So one player could hardly do anything while the other's merc
walked.

An order now stands when the player had seen a state from the same turn, interrupt
and world; the checks of the order itself look at the live state anyway. A
last refusal is now shown like the others ("Command rejected: state catching up;
retry").

End Turn and the pass of an interrupt keep the old rule, since nothing else
keeps them from ending the turn in the middle of a walk. Stock ignores D then too.
An order that arrives after its turn has ended is refused as "turn mismatch" and
not sent again, so it cannot end the next turn.

Tests: `full_engine_coop_tactical_server_tests` and
`full_engine_coop_client_presentation_command_feedback_tests`.

### An interrupt for a merc who is not selected looked dead

The banner said "Interrupt: your merc may act", but the client kept the selected
merc. If another one had the interrupt, every click and D did nothing, and the
enemy's turn waited. The same happened after the first of two mercs had passed.

As in stock's `StartInterrupt`, a new interrupt now selects the player's first
merc who may act, with the camera on them. When the selected one has passed, it
goes on to the next. A merc the player then picks stays selected, and D passes for
one who may act. Somebody else's interrupt changes nothing.

Each merc still passes on their own; in stock one D ends it for the whole team.

Test: `full_engine_coop_client_controller_tests`.

### Someone who lies down covers more than one tile

Stock punches, stabs and treats a lying body at the tile beside the merc, which
is often not the body's own. The native strike and the native first aid refused
every other tile, so a punch from there was accepted and never came. They take
any tile of the body now, and a punch that cannot start is refused at once.

Test: `native_coop_remote_attack_completion --melee-approach` punches a fallen
enemy from beside their second tile. With the old test on the body's own tile the
order is refused.

### A prone medic who had to turn to a lying patient stopped the server

A prone medic who does not face the patient rises for the turn and lies down
again before the prone aid begins. The check after the start of first aid knew
only the way up, took the way down for a fault and stopped the server. It knows
both now. Two prone mercs were enough for this, and a fallen merc is always
prone.

Test: `native_integrated_first_aid --lying-patient`, every medic pose, facing the
patient or not. Without the change the prone medic who turns fails the world's
integrity.

### An unconscious or dying merc could not be bandaged

First aid asked the patient, like the medic, for an idle pose. Someone who
collapsed lies in the pose they fell in, so the merc who needed aid most was
always refused: the medic walked up and nothing happened. A collapsed patient is
now treated in any of the six poses a fall ends in. They still hold the walk or
the turn they were on when they fell, and that no longer counts either. A merc
who is still falling or being hit has to lie still first.

Tests: `native_integrated_first_aid --lying-patient` treats a dying merc in each
pose, from each medic pose; `native_coop_medical_input` and the client's
presentation test do the same for the client's own checks. With the old check
all three fail.

### First aid only worked from beside a lying merc's own tile

Stock treats someone who lies down from beside either their own tile or the next
one their body covers, and walks the medic to whichever is closer. The begin, the
price under the cursor and the walk-up knew only the body's own tile: there was no
number, the medic did not move, or stood beside the legs and could not begin. All
three now use stock's tiles, in stock's order.

The client does not have the body's structure, so beside someone lying down it
cannot tell whether a click begins the aid or a walk. It waits for the medic to
arrive after every aid click now, and stops waiting when the aid begins.

Tests: `native_integrated_first_aid --lying-patient` compares the begin with
stock's own search on every tile around a fallen merc, in all eight directions,
and treats one from beside the legs. Without the change it fails on each of these
tiles. The client's presentation and cursor tests cover the client's side.

### A merc who had just walked up to a door or a fence could not use it

In combat a merc keeps the last stride at the end of a walk (stock's
NO_STANDING_ANIM_ADJUSTMENT_IN_COMBAT). That pose counted as walking, so opening
a door, the door menu's actions and the climb or jump were refused until the merc
was told to turn or change stance, which is exactly what nobody does after walking
up to one. The end of such a walk counts as standing still now, and the stride is
ended, at no cost, before the merc opens, kicks or jumps. A merc who is still
walking is refused as before.

Not changed: moving, dropping, picking up, handing over, attaching and unloading
items are still refused for a merc in that pose.

Test: `native_coop_move_preflight` walks a merc up to a door, a locked door and a
fence and gives each order. Without the change all three are refused.

### A sneaking merc could not open a door

The door orders refused a merc in stealth mode, because stock rolls dice for a
quiet door and the order was written to use none. Sneaking up to a door and
opening it quietly is what stealth mode is for. The roll is stock's own now, made
only once the order has passed every check, and a door opened quietly is no noise
at all: nobody hears it and nobody interrupts for it. The door menu's actions go
through stock's own noise already.

Test: `native_coop_move_preflight` opens the same door plainly and sneaking; an
enemy who cannot see it hears only the first. With the old refusal the sneaking
merc opens nothing.

### After a punch, a kick or a stab a merc could not touch their items

A merc keeps the fists or the knife up after a strike, and a weapon fired from the
hip stays there. Those poses were taken for an attack still going on, so moving,
dropping, picking up, handing over, attaching, unloading and using items, first
aid and climbing were all refused until the merc changed stance. They are poses of
rest: the walk and the save took them for that already. When the item in the hand
changes, stock's own refresh of the hand lowers the pose, as it does for a raised
rifle.

Tests: `authoritative_inventory_swap` takes an item out of the hand and into it
from each of the four poses and sees the merc stand at ease after it; the drop,
pickup and transfer tests, which expected the refusal after a punch and a stab,
accept them now and refuse the knife's way up and down instead;
`native_integrated_first_aid` and `native_coop_medical_input` treat a patient from
each pose. Without the change all of them fail.

### A battle could not be saved once someone was down

The server saves a battle at a quiet moment of the players' turn, when nobody is
busy. In a real fight somebody nearly always was, for turns on end, so a stop
waited its two minutes and then saved nothing:

- whoever stopped with steps left, merc or enemy, counted as moving. They would
  not go on before their next turn or order. The stop now ends their way where
  they stand, as a new order does, and an enemy's move with it: they decide anew
  in their next turn, as stock has it when a battle starts;
- a merc who cowers, or lies unconscious or out of breath, counted as in motion.
  Those poses last, and the save carries them. Going down and getting up still
  hold the save up, for a moment;
- the pose a merc should take up after a hit stays noted when they cower or fall
  instead. It counted as a hit still going on;
- an enemy's turn that stock dropped to let them act left half of itself behind,
  which counted as turning until they next turned;
- a dead merc keeps their place in the team until the battle ends, on the last
  frame of the fall. They now hold nothing up;
- a body on the ground is drawn as an animation that stands still, and counted as
  one still running. So no battle could be saved any more after the first death,
  a merc's or an enemy's. The save has a table of its own for the dead, and they
  hold nothing up now either.

A loaded merc who cowers or lies there comes back on the same frame, like one who
stands. A battle saved with every merc unconscious, while the militia fights on,
resumes as well; it used to wait for a merc to control and then fail. If a stop
still runs out of time, its last log line now names who was busy and why.

Not changed: first aid that goes on from turn to turn, and smoke or a timed bomb,
still hold the save up.

Tests: `native_coop_move_preflight` (a real halted walk, and an enemy with a move
in progress), `native_tactical_checkpoint_readiness` (each pose and flag),
`native_load_idle_animation` (save and load of cowering, lying and dead mercs).
Evidence: `ja2-coop-fought-battle-_eqb7iz7`, turn 49: five busy, hazards 0x4080c.
Two of them were mercs who cowered and one an unconscious enemy; the other two
stood in an aim pose, most likely with a pose noted at a hit. For the dead:
`-dlbnc110` (`--stop-after-a-death`), stopped in turn 14 with a body on the
ground, saved and resumed. Negative control, the server from before that change:
`-y_66rvt6` gave up after two minutes with nobody busy ("animation tile active").

### A battle that fell back to real time could not be saved

After two turns in which nobody saw an enemy, stock drops the battle back to real
time. Only a players' turn can be saved, and the stop waited for one only while
turns were on. So a server stopped in between ended at once and kept the last
checkpoint: the whole battle was lost. The same held for a sector with enemies in
which no fight had begun.

The stop now waits in real time as well. Once no attack, first aid, line or
decision is under way and nothing burns, it starts stock's turn-based combat with
the players' turn, as stock's own key for it does, and then saves the battle in
the ordinary way. Whoever walks is halted by stock; a patrol does not hold it up.
If the last enemy falls first, the sector becomes secured and the stop returns to
the map as before. A second signal still stops at once, and two minutes is still
the longest wait. After the resume it is the players' turn; with no contact the
battle drops back to real time after two turns, as always.

Tests: `coop_secured_sector_stop` (each step of the decision),
`tactical_battle_checkpoint_policy` (what may be under way),
`native_coop_remote_attack_completion` (two quiet turns, then stock's combat
start, then a turn that can be saved). Found by reading the code after
`ja2-coop-fought-battle-_eqb7iz7`. Seen on an installed server in
`-lkc3a08d` (`--stop-in-real-time`): stopped after turn 15 in real time, the
server started the players' turn, saved the battle and resumed it. Two runs
before it failed on a body on the ground (the section above).

### The map did not say why a squad could not travel

After a battle that went badly, the travel order was refused and the map said only
"The squad cannot perform this action right now; review its state." Stock says who
holds the squad up and why, in an OK box: "Bull is too injured to travel!".

The server now sends stock's own sentence (its number in `pMapErrorString`) and the
squad member it is about in the refused order's detail
(`Multiplayer/CoopCampaignTravelRefusal.h`; no new message, no wire change). The map
of the player who gave the order shows that sentence in stock's OK box
(`FullEngineCoopClientMapTravelRefusal.h`). It covers everything stock checks here:
dead, too injured, too tired, asleep, a prisoner, on another assignment, in transit,
needing an escort, enemies in the sector. Enter, Esc, O, N or a click on OK closes it,
and nothing is sent. The box does not open over another one, nor when the squad has
changed since the order.

Different from stock: stock says it when the plot starts, and here the server says it
when the order is given, two clicks later. Refusals that are not stock's (a group that
is busy, no route) keep the general line, as does one the box could not show.

### An unconscious merc could not become a patient

The server refused every assignment for a merc below 15 life. Stock lets such a merc
become a patient, and a doctor treats nobody but patients. So a merc who was knocked
out could never be healed, and kept the whole squad where it was. The menu did offer
the Patient line. Only Patient is allowed now; the other assignments need someone
conscious, as in stock.

Tests for both: `native_coop_travel` (the sentence and the member for each of stock's
refusals), `coop_campaign_action` (the detail there and back),
`full_engine_coop_client_campaign_action_input` (`MapTravelRefusal`: one box per
refused order, the right merc, never over another box). Installed:
`full_engine_coop_installed_travel_refusal.py` (`ja2-coop-travel-refusal-cwv7tre4`)
leaves one merc unconscious after the seeded victory; the box names them to the player
who gave the order and to nobody else, OK sends nothing, the merc becomes a patient and
the squad leaves. Negative controls: the client from before (`-uep9k3ym`) never shows a
box; the server from before the second change (`-us46n9kz`) refuses the patient. Found
by `ja2-coop-drassen-leg-t3a1blgr`, the first trip to Drassen after a starter battle
that was really fought.

### A merc on the way took no other order

Two kinds of orders were still refused where stock takes them.

**Walking in real time.** A merc on the way to one tile refused a click on another until
they arrived, and a stance key stopped them where they were. In stock the new click wins:
the merc finishes the step they are taking and goes on from there, and a stance key
changes how they walk on. The server does the same now
(`TacticalActorRouteExecution::redirectable`). It plans the new way from the tile the merc
is stepping onto, as stock's own path request does for someone who moves. A merc in the
middle of a jump over a fence still finishes the jump first. In a battle's turn nothing
changes: there the walk ends first, as in stock.

**Halted on the way in a battle.** When an enemy comes in sight or the points run out, the
merc stands in the stride they stopped in, often until the next turn. Stock lets them
change what they hold, drop, pick up, hand over, unload, attach, use an item, climb, use
a door and give first aid from there; the server refused all of it until the merc got a
walk, stance or turn order. They may now (`restsInStride`, the four pose checks in
`Simulation Commands.cpp`). The rest of the old walk stays theirs, as in stock, except
that first aid, a door and a climb end it first: those begin at the middle of the tile.
The same goes for the last stride a merc keeps at the end of a walk in a battle.

Tests: `native_coop_move_preflight` (a new goal on both halves of a stride, walking and
running; crouching on the way, in a turn, and on a frame of the stride that does not
move), `authoritative_inventory_swap`, `_transfer`, `_ground_drop`, `_ground_pickup` and
`ja2_headless_authoritative_first_aid` (halted: yes, walking: no). With the old rules each
of them fails. Installed:

- `full_engine_coop_installed_running.py --turn-back`: a walking merc is sent back, crouches
  on the way and comes home crouched on both clients (four runs, `ja2-coop-running-8hjqit5v`). The
  server from before refuses the order back (`-ejne069d`); without the stance part the
  merc stops (`-bbien6_0`).
- `full_engine_coop_installed_fought_battle.py --items-on-the-way`: in a real battle a merc
  sent farther than their points reach changes what they hold on the next turn and changes
  it back, without walking on (`ja2-coop-fought-battle-89oqzs3o`). The server from before
  refuses (`-hzgmojo3`).

### The army came where every merc was unconscious

When the army reaches a sector where all our mercs lie unconscious, nobody can be asked
what to do. Stock says "None of your mercs are able to fight!" and opens autoresolve. The
co-op server kept the arrival as a battle that no player could answer, and the campaign
stood still for ever. It can happen to anyone: a squad now leaves its unconscious mercs
behind as patients.

The server settles that battle itself now, with the screenless autoresolve it already had
for militia. Stock's own rules decide:

- The enemy kills them, and the sector is lost. One merc alone always ends this way,
  unless militia hold the sector.
- From the fourth day on, two or three mercs can be taken prisoner instead.
- Militia in the sector fight for them.

Both players get stock's sentence and what came of it ("They were killed." or "They were
captured."), in the box that holds the clock until one of them answers OK. When the militia
won, it is the militia's box as before. One merc who can stand keeps the battle the
players' own, and a spy, a vehicle, a robot or an escorted person in the sector keeps it
unsupported, as before.

Two faults in the screenless autoresolve came up on the way:

- It called every attack an encounter. Stock calls an attack on a town or a SAM site an
  invasion, and gives the defenders their advantage only in an encounter. Militia in towns
  were therefore stronger in co-op than in stock. The panel and the server share one
  function for it now (`NativeGroupAttackEncounterCode`).
- It would have left one mouse area behind for every merc in such a battle.

Tests: `native_coop_on_assignment_battle_unconscious` (whose battle it is, for mercs
standing, down, dead, captive and spying; what an attack is called),
`coop_campaign_status` (the two new notices). Installed:
`full_engine_coop_installed_militia_battle.py --outcome mercs-killed | mercs-captured |
mercs-held`, with the fate of each merc read from the server, the box on both clients, the
clock running again, and the campaign saved and resumed.

- `mercs-killed` (`ja2-coop-militia-battle-fub2feua`): one merc against fifteen, killed.
- `mercs-captured` (`-1yn483fr`): two mercs on the fourth day, both prisoners in I13.
- `mercs-held` (`-9kv5apk6`): twelve militia beat ten attackers; the merc lies where they lay.
- Negative control, the same battle with the old rule (`-0wo24lra`): no notice ever comes
  and the server repeats that the decision waits for a player.

### A squad that reached the enemy with nobody conscious

The same battle the other way round. A merc can pass out on the road, from blood loss, and the
squad walks on. When it reached the army with nobody on their feet, the co-op server asked the
players about a battle it could not prepare. No answer was possible, the clock stood still for
ever, and stopping the server could not save the campaign. Stock settles that battle by
autoresolve too, whichever side arrived.

- The server now settles it itself, with the same box for both players: "None of your mercs
  are able to fight!" and what became of them. Militia in the sector fight for them.
- It is called what stock calls it: entering an enemy sector where a garrison stands, else a
  transport or an encounter. The panel and the server share that choice. Stock also rolls for
  an ambush here; co-op leaves that out, since it only matters to a squad that can fight.
- An unconscious squad that joins one that can fight is part of that squad's battle.
- After NO to "attack together?" the same rule holds.

NOT covered: an unconscious squad attacked by bloodcats on arrival. Stock has no autoresolve
for them; co-op still cannot prepare that battle.

Tests: `native_coop_on_assignment_battle_unconscious` (whose battle it is when our squad
arrives, with one merc standing, without an enemy, among bloodcats; what it is called; two
squads, one of which can fight). Installed, with a merc who passes out between A9 and B9:
`full_engine_coop_installed_militia_battle.py --outcome mercs-arrive`.

- `ja2-coop-militia-battle-eqxnu456`: one merc against fifteen, killed; both clients show the
  box, the clock runs again, and the campaign saves and resumes.
- Negative control with the old rule (`-zhof8tml`): "native pre-battle remains pending", as in
  the tour, and no notice ever comes.

### What the mercs say did not reach the players

Stock writes an NPC's words into the message list, but shows a merc's own words only in a
box on the player's screen. The server has no screen, so nobody ever read that somebody
needed sleep, was hit badly or saw trouble coming, on the map or in a sector.

The server now writes a merc's words into the message history as it does an NPC's
(`HandleTacticalTextUI`), and both players read them in the message lane and in the list
under the map: `Vinny: "I's think there's trouble around heres'!"`. Single player is
unchanged.

Not done: the box with the merc's face, and the voice.

Tests: `full_engine_coop_installed_use_item.py` requires the same spoken lines on both
clients after the first battle (`ja2-coop-use-item-nvpktvef`). Negative control: with the
server from before (`-722l9k70`) both lists hold none.

### After losing the whole squad, the next mercs' landing stopped the server

The players lose the first battle, hire new mercs with the money that is left, and run the
clock to their flight. The army holds Omerta and every sector around it, so there is no
free sector to land in. Stock then lands the mercs in the landing sector all the same,
among the enemy. The checked co-op landing called that a failure, and a failed landing
stops the server; the saved campaign would have stopped the same way at the same minute.

- No free sector around is no failure any more (`CheckForValidArrivalSectorImpl`): the
  mercs land where they were going, as in stock. Only a landing sector off the map is.
- Stock drops them by helicopter into the loaded sector, and the battle begins. On the
  co-op server nobody has a sector loaded then, so the landing brings the pre-battle panel,
  as a squad arriving on foot does (`DeferDedicatedCoopLandingBattle`). It comes with the
  last merc of the flight: asking stops the clock, and whoever was still in the air would
  have stayed there.
- Entering that battle was refused: the entry knew only mercs who come from an edge of the
  map. Mercs who flew in start in the middle, where stock's own sector entry puts them.

Tests: `native_coop_arrival` (the battle waits for the rest of the flight, a landing without
enemies brings none; negative control: without the wait four fixtures fail),
`native_campaign_aim_arrival` mode 3 (the enemy holds everything around).
`full_engine_coop_installed_after_defeat.py` loses the starter battle (seeded), answers the
box, hires through the laptop and runs to the landing: three mercs win A9 back
(`ja2-coop-after-defeat-24bi570h`), five do (`-g1rlqrfg`), three retreat instead
(`-s3lk5zuc`). Negative control: the server from before stops at the landing with exit code
2 (`-bnhc3z0y`). The ordinary landings still pass `full_engine_coop_installed_aim_landing.py`
on every path.

### 14 sectors could not be shown

Four of the game's maps have dozens of objects where another one already stands, ten more
have a few. The native loader leaves such an object out and goes on. The co-op client
refused the whole map instead, so both players sat in front of an empty screen with a battle
waiting on the server, in C7, C8, E6, G5, G16, H15, I12, I15, I16, J4, K5, K10, K13 and M14.
The tour found it at G5 (`ja2-coop-tour-r1axwkwo`).

The client now leaves the object out too
(`FullEngineCoopClientPresentationStaticGeometry`), so its sector is the server's.

Tests: `full_engine_coop_installed_maps.py` reads and builds every map file a sector can
have, the way a battle does: all 261 of the installed 1.13 maps (`ja2-coop-maps-pf6hve2s`).
Negative control: the client from before refuses exactly those 14 (`-6nn9slnp`). Nothing is
painted in this test.

### The stairs into the enemy were refused

Stock loads the level below at once when a squad takes the stairs, enemies or not, and
the battle begins there. The co-op server refused stairs, trapdoors and tunnels that led
to enemies. Tixa's dungeon and Orta's cellars could not be freed, and the campaign could
not be won: when the squad fights its way through the palace, the queen runs down the
stairs to her bunker, and nobody could follow her.

The squad now walks into the level below and the battle begins, without a pre-battle panel,
as in stock (`EnterDedicatedCoopSector` with `byExit`). Entering an enemy sector from the
map, over its edge or by an NPC's action still needs stock's arrival decision.

Tests: `native_coop_exit_grid` (enemies below do not stop the squad, an NPC's action into
them is refused). `full_engine_coop_installed_stairs.py`: Tixa down, won and up again; Orta
down, won and back to the map; in the palace the queen leaves by the stairs, the squad
follows, wins below and kills her, both clients show the won campaign, and the server saves
and stops (`ja2-coop-stairs-8xvy5ezl`, `-k4qnd857`). The battles are won with seeded
victories, against at most six soldiers on each level, and the test host puts the squad in
the sector and a merc on the stairs. With `--resume-below` the server is stopped in the
battle below and started again, and the battle goes on (`-hvgixegn`). Negative control: the
server from before never accepts the stairs in Tixa (`-ja68gzts`).

### A squad that died before the fight began stopped the server

Stock clears "last battle won" only when combat mode starts. Mercs who all die before that
(a mine, gas, blood loss) in a sector with enemies left the last battle's victory standing,
and the server refused the defeat as invalid and stopped. A lost battle clears it now
(`CheckForEndOfBattle`), in single player too, where only Elliot's report to the queen
reads it.

Tests: `native_battle_resolution`. `full_engine_coop_installed_stairs.py --lose-below`: the
squad takes the stairs into Tixa's dungeon and dies there, a player answers the defeat box,
the other one hires a merc, and that merc lands in Omerta (`ja2-coop-stairs-8ael9xq5`). The
server from before stopped at the defeat (`-4tleolhs`).

### A click on the map plotted the patient's route

With a squad and a patient in one sector, a click on that sector could start the route for
the patient. Stock asks in a box who moves; the co-op map has no such box yet. It now takes
the selected merc's squad, else the first real squad, and a patient last
(`FullEngineCoopClientMapPlot`).

A client that connects again has no merc selected. It starts with the first real squad too,
where it took the first group before, a patient or a dead merc left behind
(`ja2-coop-tour-2wgcpm2t`).

Tests: `full_engine_coop_client_campaign_action_input`. The tour had stopped on the click in
G11 (`ja2-coop-tour-rk5cr0mi`).

### A squad that entered Balime could never travel on

Stock refuses a travel order from Balime (L12) while the merc stands in the museum and
somebody on the team has its chalice, as long as Eldin lives. The co-op server unloads the
sector before anybody can travel, so it could not tell the room, and refused every order from
L12 without a reason (`ja2-coop-tour-7d9lwzaz`).

Off the loaded map a merc now stands in no room, as in stock. The server asks the rule one
step earlier instead, when a player wants to go back to the map: the mercs stay, and everyone
reads stock's "You must leave the museum first!" (`RefuseToLeaveMuseumWithChalice`). A return
nobody asked for, such as stopping the server, does not ask.

The server's log now names every refused travel order with its reason.

Tests: `native_coop_travel`. The tour went from Balime on into Meduna
(`ja2-coop-tour-l9679on7`), and out again the way it came (`-kldyh6kd`). The refusal in the
museum itself has not been seen on an installed server.

### Every sector, one after the other

A tour finds faults only along its road. `full_engine_coop_installed_sectors.py` lets the
test host put the squad in one sector after the other with the single player's own teleport
(Ctrl+T on the map), and both players enter it: a battle from the pre-battle panel, a quiet
sector with the Tactical button. Every sector of Arulco with a map must be shown to both,
left again and saved. At most twenty soldiers wait in one and none come from next door. The
palace is left to the stairs probe.

The round is complete (2026-12-16): of the 255 sectors beside the palace 54 have no map, and
both players entered the other 201, 71 of them with a battle, among them the bloodcats'
lair in I16 and the two tanks of M3. The battles are won with seeded victories; the tanks are
blown up by a shell first. It took seven runs, because each fault it found was fixed before it
went on: the townspeople, the refusal box and the ambushes of the next sections.
(`ja2-coop-sectors-wu_0ibc4`, `-f8e7sbnj`, `-lao4xu17`, `-sd26_2pb`, `-czxauygq`, `-r_qr83qg`,
`-wdq2y_ka`.) Sectors passed early on were not entered again with the last build.

### A bloodcat ambush was won before it began

Bloodcats count as neutral until one of them sees somebody. The server asked stock's count
of enemies, which leaves them out, and stock's "last battle won", which is still the last
battle's. So after an ambush on the road the sector was secured at once: both players stood
in a quiet sector with three cats about to attack.

A battle against nothing but bloodcats now lasts while one is alive
(`DedicatedCoopRuntime`, `bloodcatBattle`). Cats that belong to a civilian faction, such as
Kingpin's in San Mona, never attack by themselves and don't count.

Tests: `full_engine_coop_installed_sectors.py --ambushes --sectors "D4 F3 B4 A15"` makes the
cats attack in each (stock's own `gfAutoAmbush`), and each is a battle that has to be won
(`ja2-coop-sectors-x_rdbuby`). Negative control: without the rule D4 is secured at once
(`-73wumq7y`). The tour had stopped on this in D4 and F3.

### Two townspeople in San Mona stopped the server

Entering D5 stopped the server. Its map gives two townspeople "one piece of nothing" in a
hand: item 0, count 1. Stock takes that for an empty hand (`OBJECTTYPE::exists`); the server
took it for damaged data, would not describe the person to the players, and stopped. It
follows stock's rule now. When a person cannot be described, the server's log says who and
why ("[tactical] the person in slot ... cannot be shown").

Tests: `ja2_headless`. The sector probe stopped at D5 before (`ja2-coop-sectors-x01pw4yw`).

### A second refusal after a save did nothing

Asked to bandage without a medical kit, the server refuses and the client opens stock's
box. Every refusal is told once, by its number. After each save the clients connect again,
and their numbers started over, so the next refusal had the number of the last one and no box
came. The same could happen to "too tired to travel". The numbers go on counting now.

Tests: `full_engine_coop_client`. The sector probe found it at E11
(`ja2-coop-sectors-lao4xu17`).

### A squad could not leave while an enemy group came the other way

With an enemy group under way from the next sector to the squad's, the server refused the
order to go there. Stock lets the squad go and has the enemy group arrive a few minutes after
it, so that the two meet. Later legs of a route already did that. The first one does too now
(`DelayEnemyGroupsIfPathsCross`).

Tests: `native_coop_travel_commit` (the group from the other side arrives just after the
squad, one on another road keeps its time; negative control: without the call the first
fails). The tour found it at G12 (`ja2-coop-tour-8tylp2z9`).

### The dead kept a squad in the sector it had won

After about twelve battles on one trip the squad could not leave H12. The sector was secured
and everybody in it was dead, yet stock still counted fifteen enemies there, and stock lets no
squad leave a sector with enemies.

This is a fault of 1.13 itself. Stock gives every soldier on the map the number of the army
group they came with, and takes them off that group when they die. It went through the soldiers
only once for all groups together. Soldiers are placed by kind, all regulars first and then all
elites, so with two or more groups in one sector the later groups found nobody of a kind that
had already been passed. Those soldiers counted as the garrison's, and their own group stayed
at full strength after their death.

Every group now looks at every soldier who has no group yet
(`AssignPlacedEnemiesToTheirGroups` in `Strategic/Queen Command.cpp`).

Tests: `native_battle_resolution` (a garrison and two groups of a regular and an elite;
negative control: the old rule leaves dead soldiers counted). `full_engine_coop_installed_own_sector.py`
does it in the installed game with 26 enemies (`ja2-coop-own-sector-tdxklkdl`; with the old rule
five dead still count and the squad's next order is refused, `-nqu2_s1i`). The tour had stopped
on it in H12 (`ja2-coop-tour-jsh39woo`) and stood still in G12 (`-hijn47xu`).

### A squad among the enemy could not fight

A squad can find enemies in its own sector on the map, as after the fault above. It may not
leave, and the server also refused stock's Tactical button, so that squad was stuck for good.
Stock enters the sector and the battle begins; the server does so too now, above and below ground.

When nobody in the sector can be commanded, for instance because the whole squad is unconscious,
the server used to load the sector and stop. It refuses that now before it loads anything.

Tests: `full_engine_coop_installed_own_sector.py`: an unconscious squad is refused, a squad among
26 enemies may not travel, enters the battle, wins it (seeded) and travels on. Negative control:
without the check the server stops at the button (`ja2-coop-own-sector-63abb491`). A squad that is
only being treated or training takes the same refusal, but that was not tried separately.

### Hired mercs came without their equipment

Stock's call to an AIM merc starts with "Buy Equipment" chosen, unless there is nothing to pay for.
The co-op panel started without it, so a player who did not notice the line "G: add starting
equipment." got mercs with empty hands. It starts with the equipment now, for every merc and at
every opening of the laptop; `G` leaves it out. When the money only covers the contract without it,
the panel says so.

Most mercs could not bring any. Half of the kits in 1.13's `MercStartingGear.xml` name an item
without its condition or its quantity. Stock's `DistributeInitialGear` reads that as a whole item and
as one of it, but the check that guards a paid kit ran first and refused the whole kit. It applies the
same reading now; an impossible condition or quantity is still refused. On the installed data 47 of
the 48 mercs on offer bring their equipment, where it was 21; the last one owns none.

Tests: `full_engine_coop_client_campaign_hire_input`, `native_campaign_aim_hire`, and
`full_engine_coop_installed_after_defeat.py`, which now also wants a weapon in the hands of everyone
whose equipment was paid for (`ja2-coop-after-defeat-e0rfka4s`: three of three). With the old default
the first test fails; the old check gave the three cheapest mercs no equipment
(`-sb0iax_v`). `full_engine_coop_installed_hiring.py` was adapted but not run: the campaign it starts
from is gone.

### A contract that ended on the road stopped the campaign

An ended contract holds the clock until the players extend it or let the merc go. On the road the
server refused to let anybody go, so when that merc would not stay either, the squad could not
arrive and nothing could be decided any more. The long tour with two hired mercs ran into it on day 8
(`ja2-coop-tour-k34mhxy8`). Stock's contract menu works on the road; the gear stays in the sector the
squad left. It does now.

Dismissing a merc who had landed in a quiet sector stopped the server: nobody had ever stood on a tile
of that map, and the gear had no place to go. It now lies near the middle of the map, and loading the
sector looks for a free tile there.

Test: `full_engine_coop_installed_road_contract.py` (`ja2-coop-road-contract-pj6jffui`): a hired merc
who landed in quiet A9 is dismissed there, another merc on the road to B9, the gear of both lies in A9
and the other three arrive. Negative controls: with the old refusal the dismissal on the road fails
(`-4xb478cx`); without a tile for the gear the server stops (`-eda0askz`).

### A scene in the same minute as a battle stopped the server

A cutaway scene ("Meanwhile.....") and the squad's arrival among the enemy can come due in the same
minute. The server then offered the players both at once, which its own rules for the campaign status
forbid, and stopped. It happened on the long tour, in F8 (`ja2-coop-tour-pp4ek16w`). A
sector lost in the minute of a scene did the same.

Stock says in `AreInMeanwhile` which goes first: "Meanwhile scenes have precedence over a new battle if
they occur in the same second." The players see and skip the scene first now; the battle is prepared
and the notice shown after it. Nobody leaves a sector while a scene waits for its Skip.

Tests: `native_coop_meanwhile`; `full_engine_coop_installed_sectors.py --scenes`: a scene in the
minute of four arrivals, three of them among the enemy; `full_engine_coop_installed_militia_battle.py
--outcome town-taken --with-scene`. Without the fix the server stops in both.

### A merc who went home unasked stopped the server

Some people leave by themselves. A local recruit who has had no pay for three days quits at midnight;
that worked. Somebody who can't stand a colleague any longer quits within the hour, and stock then
asks in a box where the gear should stay. The server had no answer to that box and stopped. It leaves
the gear where the merc is, as when the players dismiss someone.

A server that went on from a save and had loaded no sector yet would also have hung for ever looking
for a random tile, for instance for the body of a merc who dies on the road: without a map no tile
lies inside its edges. It takes the middle one then.

Tests: `full_engine_coop_installed_quitting.py`: an unpaid recruit and a merc who can't stand a
colleague go home, the clock runs on each time, and the last one's gear lies in A9; before, the server
stopped at the second. `native_battle_resolution` has the tile without a map.

### An unpaid recruit who is out cold never left

An unpaid recruit says a line, and leaves once it is said. Somebody who is out cold or gassed says
nothing, and then stock queued the leaving neither: they stayed on the team, and the pause that stock
takes for the leaving locked the time for good. They leave without a word now. Single player has the
same fault.

Test: `full_engine_coop_installed_quitting.py --reasons 2`; pay day comes five minutes after the merc
passes out (an earlier run waited until midnight and proved nothing: the merc had come round by then).
Negative control: the time stays locked (`ja2-coop-quitting-klwkosp2` and `-2gy4jya5`).

### A merc who went home while the players stood in the sector

The same people can leave while the players are in a quiet sector with them, and two more things went
wrong there:

- Somebody who can't stand a colleague left through stock's box. Stock hands the selection to the next
  merc only while the sector is the current screen, and then the box was, so the one who had left
  stayed selected and the next frame of stock's cursor code crashed the server. The selection moves on
  from a box over the sector as well now. Single player has the same fault.
- For a recruit without pay, stock switches to the map screen by itself. The server then stood on the
  map with the sector still loaded and the clock locked, and the players' way back to the map never
  finished. In co-op only that shared way leads to the map now; the recruit leaves from the sector.

Tests: `full_engine_coop_installed_quitting.py --in-sector`, for all three. Negative controls: the server
crashed at the first (`ja2-coop-quitting-n54icf47`), and at the second the way back never finished
(`-syub13q9`). An AIM contract that ends in a loaded sector takes the players to the map
(`full_engine_coop_installed_peaceful_clock.py`).

Each box over a loaded sector also made stock draw the sector once more from inside the box. The
server's screens refuse that, and every box left an error line in the log. A dedicated server draws
nothing and skips it.

### A merc shot dead while ducking lived on at zero health

The long tour stopped in G14: the squad could not travel, because "Gary is dead!". Gary was: no
health left, still crouching, still in the squad, and no body (`ja2-coop-tour-tcoxkhnu`).

A frightened merc cowers. Hit while cowering, the merc ducks down again, and stock lets nothing
interrupt that half second. The next bullet of the same burst took the last health, but the fall was
refused, and with it everything that follows: the body, leaving the squad, the history. Stock finishes
off an enemy in that state when the battle ends; a merc stayed that way, and a squad with such a member
can never travel. Somebody who is shot down stops ducking now, and falls. Single player has the same
fault.

Tests: `native_animation_route_cursor` (dead or knocked out, they fall; after a graze they go on
ducking, as in stock); `full_engine_coop_installed_own_sector.py` shoots a ducking merc dead in the
battle, and the squad must travel on without that merc. Negative control: stock answers that the
merc is dead, and the squad stays (`ja2-coop-own-sector-gnzogfkp`).

### Stopping the server in a battle lost it on some maps

Stopping the server in a battle saves the battle. In Alma that save was refused, and the campaign went back
to the last one on the map (`ja2-coop-sectors-aci7779e`). Saving a sector first works out which items in it
can be reached. Some maps (Alma, Tixa and others) have a part that is cut off, with an arrival point of its
own, and on those the game also looks for a path to it. That search drew thousands of the campaign's random
numbers, and a dedicated save that touches them is refused. It draws from a private stream now, like the rest
of that work. The battles saved before were all in A9, which has no such part.

`full_engine_coop_installed_sectors.py --sectors H13 --stop-in-battle` stops the server in the battle of any
one sector, resumes it with everybody in their places and saves it again: H13 (`ja2-coop-sectors-jm35mdkk`),
I13 (`-y3b3phix`), J9 (`-odzcrvrw`), and D2 with the whole squad in the water (`-7h7cz4g3`). Negative control:
without the fix the server ends with an error in H13 (`-aqta4oli`).

### A merc who stopped in deep water could not move again

In deep water nobody stands: a merc who stops there treads water, and that costs breath until they drown.
The server's list of poses an order may start from did not have it, so every walk was refused. Four mercs
trod water off D2 for twenty minutes and 6500 orders (`ja2-coop-sectors-mkdd4ccf`). They swim now
(`-2n2gi78o`), and a battle can be saved while somebody is in the water. The probe had put them in that sea:
west of D2 nobody can travel. A visit starts from a side that can be travelled now. An order to run is taken there too, as in stock: they
swim, and run where it is dry. Crouching and lying down stay impossible in water, as in stock.

Tests: `native_coop_move_preflight`, `native_tactical_checkpoint_readiness`.

### A refused stance was silent

A merc with too few points to crouch just stood there, and the player was not told. Stock answers such a key
with "Not enough APs!", and with a line of its own where there is no room for the stance (or in water). The
server names the two reasons now, and the client shows stock's lines.

Tests: `native_coop_move_preflight` (each reason), `dedicated_coop_tactical_host`, `coop_tactical_protocol`,
`full_engine_coop_client_presentation_command_feedback`.

### A merc who strayed off their tile and turned back stopped the server

About a quarter of an hour into a fight in H13 the server ended with "snapshot actor presentation invalid"
(`ja2-coop-sectors-lhm_6uk3`). Stock never puts a walker back on the middle of a tile: the lines that did are
switched off in `Overhead.cpp`. On a long walk with many turns people drift off their line (10.4 units was the
most in 300,000 recorded poses; a tile has 10), and one who collapses out of breath lies where they were. When
such a merc walks off the other way, they get the next tile of their path at once, and their body can be two
tiles behind it. The snapshot allows one, so the server took its own merc for damaged data. It shows the body
at the nearest place the snapshot allows now, a step or less off for a moment.

Test: `ja2_headless` (two tiles off in three directions; fifteen tiles off is still refused).

### Players of two releases refuse each other

The co-op admission compared protocol 1, the runtime fingerprint and the game data, and none of them changes
with a release: an alpha3 client could join an alpha4 server. Both sides now fold the release label into the
fingerprint they compare (`Ja2/CoopAdmissionFingerprint.h`), so a client of another release is refused at
admission and says why. A client whose saved seat comes from the same campaign on an older release treats it as
a stale seat, as after any restart, and joins again; another campaign or other game data is still refused.

Tests: `full_engine_coop_client_campaign_scratch` (the label, the upgraded server). Installed: a test client
whose label differs is refused by the server.

### The slot check counts the slots that are held

The fight in Cambria (G9) ended with "a sector with 16 people uses 29 slots": the test compared the highest slot
ever used with the people seen so far. In the next run Cambria again went up to slot 29 with 16 people there, and
exactly 16 slots were held, each by a living person: a gap left by people its loading took away, not a leak.
The test host now also says how many slots hold somebody, and the check wants each of them to name a living
person, plus no slot near 256 (`ja2-coop-sectors-8o57xrj8`).

### A bloodcat that could not walk backwards stopped the server

In N5 bloodcats fought beside the army. Under suppression fire one was told to walk backwards, which a bloodcat
has no picture for ("Invalid Animation File for Body 20, animation WALK BACKWARDS"). Stock's
`SetSoldierAnimationSurface` then clears the stored picture and leaves the animation as it was (`BLOODCAT_RUN`)
until the next one begins; stock draws nobody meanwhile. The server took the missing picture for damaged data
and stopped (`ja2-coop-sectors-cag5bozi`). It now shows such a person in the animation they are still in, with the
body's picture for it read from stock's tables. A capture does not call `DetermineSoldierAnimationSurface`: that writes
screen messages and its cache (the first version did, and the Linux memory-check build failed on it).

Tests: `ja2_headless` (a cleared picture is shown as the animation's own; without the fix the capture fails), `ja2_headless_authoritative_render_capture` (an animation the body lacks still rejects).

### A line that ended under the "battle lost" notice stopped the server

In the Meduna palace (P3) the last merc fell in real time, just after combat had ended. Stock's death timer raised the
loss box, which the server holds as a shared notice; the rest of that native frame ran on, and a merc's line that ended
then un-paused the game (Dialogue Control: `fWasPausedDuringDialogue`). The campaign status requires the pause while the
players owe an answer, so the server stopped: "invalid or regressing campaign observation"
(`ja2-coop-sectors-7vpgs84d`). Stock's box takes over the screen, and nothing under it runs. Now the server takes the
pause back after the frame, before it publishes anything, for an unanswered battle notice or surrender offer
(`HoldDedicatedCoopBattleNoticePause`, `HoldDedicatedCoopSurrenderPause`); from the next frame on native frames wait
anyway. A refused campaign observation now also prints all its fields, since the stop itself named no rule.

The exact moment did not come back in a second fight, so the cause is the one the log shows (the pause toggling under
the dialogue, then the notice, then the stop in the same frame) and the native tests reproduce: an un-pause under the
unanswered notice or offer is taken back once, and an answered one holds nothing.

Tests: `native_coop_battle_notice`, `native_coop_surrender` (both fail without the hold).


### A battle could not be saved while a hired merc was on the way

Stopping the server in a battle saves it at a quiet moment of the players' turn. With an AIM merc hired but not yet
landed, that moment never came: the stop waited its two minutes, saved nothing, and the campaign went back to the last
save on the map (seen in wall 4's first battle run: "busy actors=2 (first slot 4, hazards 0x40024)", slot 4 the
merc on the way). The save looks at everyone on the team, also those away, since it carries their state too. A merc on
the way still has the reserved tile 0 they were made with; stock sets "no tile" only when it puts them on a map. A
reserved tile belongs to the loaded map, so it now counts only for someone who is on it.

Tests: `native_tactical_checkpoint_readiness` (an away merc with tile 0 holds nothing up; one on the map with a
reserved tile still does; without the fix the first fails). Installed:
`full_engine_coop_installed_battle_resume.py --pending-hire`, where the test host hires a merc during the starter
battle who lands a day later (`JA2_COOP_ENTRY_AIM_LANDING=battle-pending`), then the server is stopped in the battle,
saves it and resumes it (`ja2-coop-battle-resume-ciki83o5`, the merc in slot 4). Negative control, the old rule: the
stop waits and gives up, "busy actors=1 (first slot 4, hazards 0x40020)", and the server ends with 2
(`-cuufwhpe`).

### Battles below fought out

The stairs probe had only won the battles below with seeded victories. With `--fight-below` the two players fight
them out themselves, with the sector probe's tough squad (the surface above is still won seeded). Under Tixa the
battle went 92 turns and under Orta 52 (`ja2-coop-stairs-lf74o3lj`, `-eprl4jw4`), with no fault on the server; both
were lost. The probe's players are the weak side there: they kick at locked doors that do not give (334 refused as
locked in Orta, 306 kicks), set off a trap, and walk into fire. The server refused walks only for the usual reasons
(no way there, the merc still turning or crouching, an enemy's turn or an interrupt under way).

### A save with a landing behind the clock could not be resumed

Stock's auto-bandage moves the clock on by the time it took, at its end, without running what fell due meanwhile;
the next tick runs it. A server stopped during auto-bandage goes to the map with the clock held, so a merc's landing
that fell inside that time was saved behind the clock. The resume refused such a save outright ("starter mission
preparation failed; stage=mission.inspect; reason=ineligible"), so the campaign could not go on from it. The resume
now takes the landing as it was saved, with every other proof as before. When the time leader runs the clock, stock
runs the landing, and the server books an overdue landing again for the next minute, as it does in a running game.

Tests: `dedicated_coop_mission_bootstrap` (an overdue pending hire is eligible; with the old rule it fails) and
`ja2_headless_dedicated_coop_resume_classifier` (a real native campaign with the landing a minute overdue resumes as an
established strategic campaign). Installed:
`full_engine_coop_installed_aim_landing.py --path map --resume-before-landing --overdue`: once the landing waits on
the map, the test host moves the clock three minutes past it without running events
(`JA2_COOP_ENTRY_AIM_LANDING_OVERDUE=1`, `WARPTIME_NO_PROCESSING_OF_EVENTS` as stock's auto-bandage), the server
stops and saves (minute 1865, landing booked for 1862), the resumed server books it again for 1866 and the merc
lands there once, with stock's contract end (`ja2-coop-aim-landing-map-overdue-6ynt2ndt`). Negative control, the old
rule: the resumed server stops with the refusal above, exit 2 (`-kktalook`).

### A save with a squad's arrival behind the clock could not be resumed

The same cause for a squad on the road: an arrival that fell inside the time stock's auto-bandage skipped was saved
behind the clock, and the resume refused the save (`DedicatedCoopEstablishedGroupConsistent`). It now takes the
arrival as saved; stock runs it at the first tick once the time leader runs the clock.

Tests: `dedicated_coop_mission_bootstrap` (an overdue arrival is consistent; zero and overflowing ones still fail)
and `ja2_headless_dedicated_coop_resume_classifier` (a real native squad a minute overdue resumes as an established
strategic campaign). Installed: `full_engine_coop_installed_coordination.py --answer together --resume-while-waiting
--overdue`: both squads wait on the road for minute 1960 after YES; the test host moves the clock to 1963 without
running events (`JA2_COOP_ENTRY_ROAD_OVERDUE=1`); the stop saves minute 1963; after the resume both squads arrive
at the first tick (minute 1963) and enter B9 together, 4 mercs, and win
(`ja2-coop-coordination-together-resume-overdue-1c_loy1c`). Negative control, the old rule: the resumed server stops with "starter mission preparation
failed; stage=mission.inspect; reason=ineligible", exit 2 (`-8yq3bt6q`).

### The fight fixture's refill kept the breath spent

The test host (`JA2_COOP_ENTRY_TOUGH=1`) makes the probe's mercs fit again at the start of each of their turns. It
set breath to the maximum but kept stock's breath reduction, from which every stock deduction recomputes breath. Over
a long battle the first shot of a turn then took the merc down to a few points, the next turn began with fewer AP,
and hits all but stopped: M10 ran 196 turns, 535 shots, 7 hits, and timed out
(`ja2-coop-sectors-mekjlhyg`, breath down 67 per shot in the median). The refill now clears the reduction too, as
stock's own full restore does (`Tactical/Turn Based Input.cpp`). The same battle was won in 27 turns, one breath
point per shot (`-_7jr2kbo`). A fixture fault: the game was never affected.

Fights on the same build, no server fault: H8 Cambria won (`-llnorkk1`); K14 won, E4 quiet; I13 Alma timed out
with three enemies behind doors the test player cannot open; G2 ended in a standoff with the last enemy out of rifle
range and no stock path to it from where the mercs stood (`-zw31ndsh`). Both are test player limits.

### Skipping a scene in a won sector stopped the server

Players stay in a won sector with the clock running (1.1). Stock starts its scenes there: the first one a few
minutes after the players' first won battle, the next ones after later events. The server reported the won sector
("secured sector") whenever it was in peaceful tactical play, then turned the phase to Transition once a player had
skipped the scene, until the skip was done. A secured sector belongs to the Tactical phase only, so that status broke
a rule and the server stopped ("campaign observation refused ... phase=4 ... secured=1"; "campaign synchronization
failed"). The same happened when the server was stopped with such a scene open: the stop skips it. So in a real
campaign, skipping the first-battle scene in Omerta would have ended the session. The status now carries the secured
sector only with the Tactical phase; it comes back once the skip is done (the ledger takes the sequence, a unit test
in `coop_campaign_status`). Found by the stairs probe fighting the J9 basement: the battle won, the first-battle
scene came up, the probe stopped the server and it failed (`ja2-coop-stairs-_lw4oole`).

Installed: `full_engine_coop_installed_peaceful_clock.py --scene`: after the A9 victory the clock runs, the test host
starts the flowers scene in the won sector ("scene-trigger.txt"), a player skips it in stock's box, both clients show
the same secured sector again, the clock runs on (111621 -> 111626 in 5 s), and self-aid and the ended contract's
return to the map follow as before (`ja2-coop-peaceful-clock-nx4txxtz`). Negative control, the old status: the server
stops at the skip with the refusal above, exit 2 (`-mpetn84l`). The stairs probe now skips a scene that is up before
it takes the stairs, as a player does.

### Single-player test: one stall seen, now explained when it comes again

Once (`ja2-single-player-06ntu0lw`) the single-player test's game stayed on the players' turn 10 for eleven minutes:
nobody busy, every merc at full points, one enemy left, nothing pending, and no turn change, though the test presses
stock's D whenever it has no order to give. Two reruns on the same build passed. Stock's D ends the turn only with
nothing held on the cursor, the panel buttons on and the panel's Done button enabled
(`Tactical/Turn Based Input.cpp`), so the test's status line now prints those three and whether it gave an order.
Its refill also clears the breath spent now, as the co-op fight fixture's does.

### Fight fixture: a merc who dropped the rifle gets a fresh one

Stock makes a hit merc drop the gun in hand now and then (`TacticalActorDamageResolution.cpp`, chance from damage
and breath loss against strength). The test players do not pick it up again, so in I14 two unhurt mercs stood
unarmed while the enemies, out of ammunition, kicked them: nobody could win (`ja2-coop-sectors-kzx30v5o`). The fight
fixture now puts a fresh rifle in an empty hand at the start of the players' turn and says so ("re-armed"). Picking up
in combat is proven by the drop probe.

Fights on the fixed fixtures (2026-12-19), all with five soldiers and no server fault: won in H1 (`-k7_irchc`), F8,
G9, L11 (`-rzscxy9g`), B2, D15, I8 (`-j0naublo`); C6, D5 and I6 hold no army. I14 and H14 end in standoffs the test
players cause: an enemy on a roof, cells the player picks but cannot reach, and in H14 a lock too strong to kick
(stock's `AttemptToSmashDoor`; a player would pick it or blow it) (`-ouxso0ef`, `-0trijnex`).

### A week more of the campaign, answered as players would

`full_engine_coop_installed_campaign_driver.py --counterattack --days N` goes on after the counterattack: the clock
runs N more game days, and what comes is answered as players would. A battle is entered and won (seeded), a scene
skipped, a battle notice acknowledged, and ended contracts decided in stock's contract menu: a week if the bank holds
it, else a day, else the merc is dismissed; a merc whom stock lets go (`WillMercRenew`) is dismissed. Any other
decision stops the run and says what it was: that would be a wall.

Six days (`ja2-coop-campaign-driver-5lt0jp5c`): from hour 93 to 238 the queen attacked the airport six more times
(all beaten), the starter contracts ended at hour 199: two mercs were kept for a week ($2,500 and $2,700), two would
not stay and were dismissed (one medical deposit, $300, came back), and the server stopped with a clean checkpoint. Nothing else
came up, and the server log holds no refusal or stall.

Fourteen days (`ja2-coop-campaign-driver-t_22xlqp`): from hour 94 to 431 (day 18) eight more attacks on the airport,
all beaten; contracts ended at hour 199 (two kept a week, one let go by stock) and again at hour 367 (the two kept
again); a clean stop and a clean log.

`--onward "F8 H13"` goes on from there: the squad travels on to each sector in turn, wins every battle on the way,
and ended contracts met on the road are decided as in the soak. After two days of soak the squad went from the
airport to Cambria (battles in F9 and F8) and on to Alma (F8 is left by G8, G9, G11, G12, H12 and H13, a battle in
each); in H12 Vinny was too tired to go on, stock refused the trip, the squad slept there, and went on at hour 144
(`ja2-coop-campaign-driver-okd_n89z`). A clean stop.

Further on (`ja2-coop-campaign-driver-6tzoazmj`): four days of soak, then the airport to Cambria, Alma and Balime
(L11), twelve battles on the way; six militia battles elsewhere came to both players as stock's notices; one round
of contracts on the road (stock let one merc go, three kept a week); the squad slept twice when a merc fell asleep,
and reached Balime at hour 203.

### Stopping for the night and going on from the save

`--resume` stops the server after all that, starts it again from the save in the same state directory (the test host
in its `resumed-victory` mode, so a battle can still be won seeded), and both clients join again with their own
identities. The campaign must come back under a new session at the saved minute with the players' squads where they
were (sector, on the road or not, who is in each); then one more day is played as in the soak. After a day of soak the
campaign came back at hour 119 with the squad of five in D13, and in the next day the queen's attack on the airport
was beaten (`ja2-coop-campaign-driver-yuw3zrr1`; both servers' logs are kept). A clean stop.

All of it in one campaign (`--counterattack --days 7 --onward "F8 H13 I8 L11" --resume`,
`ja2-coop-campaign-driver-kpvwkb79`): seven days at the airport (six attacks beaten, the contracts ended at hour 199:
two mercs left), then Cambria, Alma, the SAM site I8 and Balime, the squad sleeping twice when a merc was too tired;
stopped and resumed at hour 298 in Balime, and the next day the queen's attack on Balime was beaten. A clean stop.
The first try stopped in the probe (`-374ut0bl`): after a rest the squad was ordered on while the clock still ran, the
control revision moved by one between the probe's look and its confirming click, and the probe wanted the exact one
it had looked at. The server had applied the order. The travel helper now takes a later revision there, never an
earlier one; every other order still needs the exact one.

### The campaign's battles fought out

`--tough` (with `--fight-battles N`) has the fight fixture's squad fight the driver's battles: the starter mercs with
a rifle and a veteran's skills, patched up at the start of each turn, as in the sector fights. The real starter
squad loses such battles to the test players' poor tactics (B11 with seven soldiers, `-svv_0xuk`), which says
nothing about the server. With it the trip to Drassen and the queen's attack were all fought out in one campaign:
B11 (6 down in 17 turns), B13 (18 in 71), C13 (6 in 21), D13 (7 in 41) and the attack on the airport (3 in 13), no
merc lost, a clean stop and a clean log (`ja2-coop-campaign-driver-7e5wsn02`).

The same campaign with more to do (`--days 3 --onward "F8 H13" --resume --fight-battles 20 --tough`,
`ja2-coop-campaign-driver-krfq2uxv`): the four battles to Drassen, the attack at hour 68 and one more at hour 157
were fought out and won; on the way to Cambria the four mercs left lost F9 to ten soldiers and the reinforcements
that came (19 seen). The test players' tactics lose such a fight; the server's log is clean.

### A merc who fidgets takes a walk order

Stock plays a random fidget for the mercs the player has not selected: a stretch, a head turn, the big guy's stone.
The next order cuts it off. The server selects nobody, so every merc fidgets now and then, and its move admission
refused a walk order for as long as the fidget lasted: the player's click did nothing. Of about 2,070 such refusals
in the kept fight logs about 1,900 were fidgets (`ANIM_MERCIDLE`). A player's merc who fidgets now takes the order,
as in stock; getting up, raising a rifle and the other transitions still wait for their end, as before.

Evidence: native `native_coop_move_preflight_tests` (refused with the change off); installed fights in G9 and I14
(`ja2-coop-sectors-6zw6pa9t`), both won, with no fidget among the refused moves and I14, a standoff twice before, won
in 94 turns.

### Fight fixture: a lock that holds against the boot is picked

Each merc of the fight fixture's squad carries a locksmith's kit, and the test player picks a lock that four kicks
did not open (stock refuses the pick to a merc without a kit; the player then goes back to the boot). The stock
door menu's pick is proven on the server by `full_engine_coop_installed_door_actions.py`.

A small hitch of these fights, explained since: once or twice in a fight stock's before-shot interrupt
(`BEFORESHOT_INTERRUPT`) stayed pending and the players' orders were refused until the server settled it after 3
seconds ("interrupt left pending"). It came from a prone merc who had to turn to shoot: see "A prone merc who had to
turn to shoot held up both players" below. A movement interrupt could be left too, by a merc who collapses in mid-step;
the server now settles that one at once (see "A merc who goes down in mid-step no longer holds up the players for 3
seconds" below).

### A merc who bled to death stopped the server

At the start of a real-time turn stock lets each bleeding merc drop blood where they stand. A merc who bled to death
in that same pass had just been taken off the map (their tile is `NOWHERE`), and stock's `InternalDropBlood` read the
terrain of that tile one line before its own "blood nowhere" check. On this port `GetMapElement` takes the tile as an
unsigned number, so `NOWHERE` read some four billion tiles past the map and the server stopped (seen in the palace,
P3, after its battle). The check now comes first, for every caller.

Evidence: native `native_drop_blood_tests` (off the map, on the ground, on a roof, in water; with the change off it
stops the same way, exit 139).

### An army in the palace sector stopped the server

When players stand in the palace (P3) and an army group arrives, the server takes everyone to the map and the
battle is entered from there (walls 3/3n). Entering it stopped the server: stock adds an army group's leftover
soldiers to a battle from the edge the group came from, or else the one it heads for, and the strategic AI keeps a
group waiting in the palace with neither. For that case stock had `Assert(0)` ("Where did it come from?"); 1.13's
fix (a random edge) covered the two neighbouring cases only. Asserts are live in this build (single player would show
the error screen), and on the co-op server an assertion ends the run. The edge choice is now one function,
`PendingEnemyGroupInsertionCode`, with the random edge for all three cases.

Evidence: native `native_pending_enemy_edge_tests` (each stock edge, and a random one of the four for the three cases
with none; with the assertion put back it fails on the group with no orders).

### The palace's stairs: an exit walk stopped one tile short

The queen does not stand and fight: once she is hostile she runs through her door to the stairs and down to the
palace's basement (P3, level 1), as in stock. The squad could not follow her. The stock exit menu's OK walks the merc
onto the stairs on stock's exit-walk route (11.26b), which ends on the exit tile; but the stairs are a structure that
blocks an ordinary step, and the merc stopped on the tile next to them. Stock's own exit walk takes that last step
through its wait: its mercs carry a wait marker (`waitAction` 1), the blocked step waits, and the wait looks again with
the exit-path flag (`gfPlotPathToExitGrid`) set, which lets the merc onto the stairs at the tile's terrain cost. The
co-op walk has no such wait, so on the co-op server the last step of a player merc's route that ends on an exit tile
is now costed and checked with that flag set (`HandleGotoNewGridNo`). No other route can end on an exit tile, so
nothing else changes, and single player and stock's own exit walk keep their wait.

Evidence: native `native_exit_step_tests` (a step onto stairs at the end of a co-op exit walk is taken at the flat
cost; a route that would only cross them, stock's walk with its marker, a structure with no exit and single player
all stop as before; with the change off the merc stops in front of the stairs). Installed: the P3 finale walks a merc
from the queen's rooms onto the stairs and the server takes the squad down ("exit-grid traversal accepted to
(3,16,1)").

### Test players: an order let go for a fresh picture

When a merc goes down (or the owners of the mercs change) the server sends the player a fresh picture and ignores an
order still on its way until that picture is taken; the client then lets the order go, unanswered, since the server
never ran it. The fight player waited for its answer and failed with "never got its answer" (five kept runs). It now
takes such an order as stale and gives the next one.

Four more gaps of the fight player, found in the palace's battles:
- It fired past a teammate standing on the line to the target, and stock's bullet may hit whoever stands there. It
  now leaves such a target to a merc with a clear line.
- The merc nearest a door could not open it when a teammate stood on the one tile stock wants the opener on. The
  next nearest (up to three) now tries.
- A line an NPC opens stock's talk panel with (Elliot's in the palace's basement) holds the game, as in single
  player, until a player closes it. The fight player never did, and the turn stayed open. It now closes the panel
  with Done once the line is spoken, as the player who may.
- An enemy who interrupts may offer the players a surrender (stock's YES/NO box, 11.25) and waits for the answer.
  The fight player only looked for that box in the enemies' own turn, so the interrupt stayed open. It now answers
  "fight on" there too.

Evidence: unit tests in `tests/test_full_engine_coop_installed_fought_battle.py` (an order let go is stale; no shot
past a teammate; a surrender offer is answered in an enemy's interrupt and not looked for in the players' own); the P3
finale runs that stopped on each (kept as `ja2-coop-sectors-*` under `coop-artifacts/probe-evidence/`).

### The finale probe: into the palace, after her down the stairs, and the campaign won

`full_engine_coop_installed_sectors.py --sectors P3 --finale` (and the campaign driver's `--finale`, after an
`--onward` trip that ends in P3) plays the end of the campaign on the installed game with two players. After the
palace sector's battle (seeded, as every probe battle is unless fought) the players enter the palace from the map, a
player shoots at the queen with the stock fire cursor, and from there it is the game's: hostile, she runs through her
door to the stairs and down to the basement, the squad follows her through the stock exit menu, finds her there and
shoots her, stock's death handling runs on the server (9.3), and both clients show the campaign won. On the way the
probe answers what players answer: the campaign's scenes are skipped, an army that reaches the palace while the squad
stands there is fought from the map (walls 3/3n), the mercs who bleed are bandaged, and the fight player fights
whatever battle comes up and searches for her while nobody sees her.

What the test players cannot do the test host does, opt-in (`JA2_COOP_ENTRY_OPEN_PALACE`, set by `--finale`, with
the tough squad of `JA2_COOP_ENTRY_TOUGH`), as the seeded victories do for every other battle; none of it touches
the server's code:
- The palace is mined by its map (207 blow-up action items) and its doors are locked; her basement has 26 more mines
  and seven locked doors between its stairs and her. Out of a battle the fixture clears the mines and unlocks and
  disarms the doors, as a squad's demolitions expert and locksmith would (kicks and picks are proven by
  `full_engine_coop_installed_door_actions.py` and the fight fixture). Without it the fight player got one
  basement door open in twenty minutes and then made no progress for ten more, the other six still locked and two
  mines flagged on the way (stock's player path crosses neither).
- Her rooms join the grounds by no tile, only by her stairs down (a player gets in over a roof or through a wall blown
  open). Once no enemy is left the fixture sets each merc who cannot reach her down in her rooms, at least three
  tiles from her.
- The basement is held by fourteen of the army's elite in the dark, and Elliot, in her service, turns on intruders
  after his line ("Life is a bitch!"). The test players saw two of the fourteen in thirty-three turns and lost the
  squad, and Elliot's first turn took two mercs before they moved. The fixture puts down everyone there who stands
  against the players, whenever no shot is under way, except her.
- She is a psycho (stock's disability, forced into bursts now and then) with a marksman's eye (90), and in the
  basement she fights armed: her bursts took the squad, four tough mercs, while it hit her four times. At the same
  times the fixture takes every weapon and explosive she carries, so that she flees, unarmed.

Diagnostics for these runs (opt-in, `JA2_COOP_ENTRY_BOMBS`): the palace's army groups and her profile's sector, the
doors next to each merc with the server's checks for opening them, each exit walk's last steps, and the basement's
doors, flagged mines and whether stock's player path reaches her.

Seen on the way and left as is: she reaches the basement healed. The hits she took above stay with the soldier
of the palace's level, and the basement's map makes hers anew from her profile's life, which stock does not lower for
a wounded NPC who leaves the level. A civilian's AI steal from a merc's hands (SANDRO's `AI_ACTION_STEAL_MOVE`) holds
its turn until stock's deadlock breaker ends it ("Aborting AI deadlock", `gubDeadLockDelay` seconds). The steal code
is stock 1.13's line for line (1.13 itself left the attack count out and the end to the animation), so single player
waits the same; it is a pause, not a stop. (Fixed since: see "An enemy who stole a gun held everyone up".)

Evidence: `ja2-coop-sectors-cty9jo_p` (`--sectors P3 --finale`): the palace sector's battle (seeded); in the palace the
fixture cleared 207 mines and 7 doors and set the four mercs down in her rooms; one shot at her tile with the fire
cursor made her hostile, she ran down her stairs and the squad followed through the exit menu (the stairs' step,
above); in the basement the fixture cleared 23 mines and 11 doors, put down the fourteen guards and Elliot and took
her gun; the fight player searched, found her and fought her battle (17 turns, no merc lost) until she died; stock's
death handling ran on the server, both clients reported the campaign won, and the server stopped with a clean
checkpoint. The runs that stopped on the gaps above are kept with it (`coop-artifacts/probe-evidence/`).

The whole campaign in one run (`ja2-coop-campaign-driver-klei3f9a`, `--counterattack --onward "F8 H13 L11 P3"
--finale`): the starter battle, Omerta's story (the letter, Miguel, Ira), the trip to Drassen and its two attacks
beaten, then on through F8, H13 and L11 to the palace, where she died after a 24-turn battle in her basement with no
merc lost; both clients reported the campaign won and the server stopped with a clean checkpoint. Every battle on
the way was won by the test host, as in the driver's other runs.

### A player who started before the server was turned away

The server hashes the installed data before it listens, about 40 seconds on the test Mac. A client started in that
time got "connection attempt failed" and ended. It now says "no server there yet" and tries again every second, for
at most three minutes (`Ja2/FullEngineCoopClientServerWait.h`); Ctrl+C still ends it. Only a refused connection is
tried again: a server that answers wrongly ends the start at once, as before.

Tests: `full_engine_coop_client_bootstrap_transport` (which results wait, and for how long). Installed: the process
smoke starts its first client before the server.

### A merc who goes down in mid-step no longer holds up the players for 3 seconds

An action raises an interrupt that stock resolves when the action ends. A merc who collapses or is badly hurt halfway
never gets there, and the server's safety net only settled it after 3 seconds. It now settles it at once
(`IsJa2PendingInterruptActorOut`); a merc on their feet still gets the 3 seconds. The log line now also names the
merc's animation and action points: an interrupt before a shot (kind 5) has been left pending too. Its
cause and its fix are in "A prone merc who had to turn to shoot held up both players" below.
All saved battle logs together hold 5 of the first kind and 11 of the second; the logs read of the second show it just
after the merc's own shot has hit.

Test: `native_coop_remote_attack_completion`. Two battles fought after the change (D2, H13) were won, but neither
case came up in them.

### An ordinary save could be refused the next day

The server saved the campaign, stopped cleanly, and refused the same save at the next start: "starter campaign state
rejected: ineligible", exit 2. It happened with everybody on an assignment, with a doctor, a patient, a trainer or a dead
merc at home while the squad travelled or a hire was on the way, with everybody dead, with nobody hired, and with prisoners
of a later capture. The resume let only rosters through that it could prove in full, and the stop never asked. Builds up to
alpha5 have this; the save itself is intact, and a newer server resumes it.

A running campaign is never refused for its roster now. What the strict checks do not cover
(`EstablishedUnprovenCold`) resumes like a travelling squad: paused on the map, no sector entered by itself. The server
prints the counts ("resumed paused on the map: mercs=4; in a squad=3; ..."). Still refused: a brand-new campaign that
contradicts itself, a save with a sector loaded that is not a battle, and a damaged list of people or events.

Tests: `dedicated_coop_mission_bootstrap` (every one of these states), `ja2_headless_dedicated_coop_resume_classifier`,
`native_coop_pending_hire_death`. Installed: `full_engine_coop_installed_duty_resume.py`, with one merc training and the
others on the road, and with `--everybody` training.

### A hidden .DS_Store file kept a player out

Every file under `Data` and `Data-1.13` counted as game content, also the ones the operating system puts there by
itself: Finder writes `.DS_Store` into a folder somebody opens, Explorer may add `Thumbs.db` and `desktop.ini`, and a
Mac that copies to some other disks adds a `._` file next to each file. Two players with the same game then had
different digests, and the client ended with "SGP startup rejected by co-op installed content manifest": the reason it
recorded ("installed content differs from server") was never printed, nor which file. The
campaign keeps the digest it was started with, so a server whose `.DS_Store` had changed since then refused to resume
it. The probes never showed this, because all their processes share one install.

These files (the three names and `._*`, in any folder and any case) are now left out of the digest, on the server and
on the client alike (`IsOperatingSystemFile` in `Ja2/DedicatedContentManifest.cpp`), and one in the campaign's own
profile folder is no writable shadow either. Other names with a leading dot count as before: the game has sound
folders called `.45 ACP`. The manifest's schema number stays, so a campaign from an install without such files goes on.

A refusal for other game files can now be sorted out by two people. The manifest also keeps, for each top-level folder,
the number of files and a digest of their paths and bytes, from the files it reads anyway. The server prints this list
once, when it starts: the client compares and refuses by itself, so the server never hears of it. A client prints its
own list only when it is refused, with the server's total check, which it has from the server's first answer. Nothing
changes on the wire.

**Campaigns from older builds** that were started with such files have them in their digest. The server makes that older
digest in the same pass over the files, and a resume that finds neither today's digest nor another campaign tries it
once (`DedicatedCampaignBoot::openCampaign`). The campaign then keeps its older digest and the server says so; it goes
on as long as those files stay as they are, which was the rule before. A new campaign never takes the older digest, and
clients hear only today's. A client's stored seat no longer has to match in this digest, only in the campaign: the
client has just compared its own game files with the server's, and the seat of an earlier server is discarded anyway.

The same files in a player's own co-op folder refused that player at the next start ("client-state.prepare"), because
anything unknown there does. They are skipped there too now (`Ja2/OperatingSystemFiles.h` holds the one list).

Files the game writes itself do not get into the digest, so nothing changed there: the game writes through its
writable profile, whose bytes are never hashed and which both co-op modes replace with a private one, the exclusive
folders (`Temp`, `ShadeTables`, the saved games) and the two root logs were left out already, and the logs it writes
without the profile land beside `Data`, not in it. In the test Mac's install, in use since April, the only files under
`Data` and `Data-1.13` newer than the installation are four `.DS_Store` files.

Tests: `dedicated_content_manifest` (a real folder tree with and without these files has one digest, also with one in
the campaign's folder; a changed map, a changed `.45 ACP` and a `Thumbs.db.txt` still change it; the list per folder,
its text, that a changed file shows in its own folder only, and the older digest); `dedicated_campaign_boot` (a campaign
with the older digest goes on, other game files are refused); `full_engine_coop_client_campaign_scratch`. Installed:
`full_engine_coop_installed_duty_resume.py --earlier-build DIR` plays the first evening with an older build on an
install with `.DS_Store` files and goes on with this one. Not tested: two installs that differ, and the lists in two
real terminals.

### The server stopped when Sergeant Krott or Daryl asked, and said no to everybody else in silence

Two story boxes had no answer in the table of 10.2, so each ended the session for both players with
`campaign.native-prompt`: "Spare Krott?" in Alma and "Agree to marry ...?" when Daryl meets a woman. All other
requests (a paid recruit, an escort, the hospital, boxing, Angel's vest, Dave's vehicle, Waldo's repairs) were declined
and only the server's log said so: the players saw the person react as if they had said no, or, for an escort, saw
nothing happen.

- Krott's box is answered YES. In the installed `121.NPC` he offers "a proposition" for his life. YES runs his record 7
  ("It is a deal"): he fetches the rocket rifle from the cabinet and gives it to the merc. NO runs record 6, which sets
  the fact that makes him keep the rifle and turn hostile (record 11, `NPC_ACTION_BECOME_ENEMY`). YES costs nothing.
- Daryl's box is answered NO: YES takes the woman off the team. He does not ask her again.
- For every request it declines the server writes one line in the message history of both players, once per box, with
  the person's name and stock's own question: `Not possible in co-op yet, so the server said no to Darren: "You want to
  fight?"`. For Krott the line says what was agreed. Notices and boxes answered YES or OK for other reasons give none.
- The lie to the queen (asked only in her interrogation, a scene co-op skips) and any unknown box still stop the server
  by name.

Tests: `native_coop_native_prompts` runs the real table and the real message history: both answers, one line per declined
request, none for a notice, and the lie prompt still failing by name. Negative control: without
`case NPC_ACTION_TRIGGER_MARRY_DARYL_PROMPT:` Daryl's check fails. Not tested: neither scene was played on the installed
game, so Krott's walk to the cabinet and his gift on the co-op server are read from the code and the data only.

### A head miner's warning took the players out of their sector

When a mine is running out or creatures attack it, stock switches to the map to flash the mine while its head miner
speaks (`HandleMinerEvent`). On the co-op server the sector stayed loaded behind the map, as after a merc's "enter
the map" line once: the players' return never finished, and stopping the server lost everything since the last
checkpoint. With a sector loaded the server now takes stock's other branch, "stay in
tactical": the miner says the same words, which reach both players in the message history, and nobody leaves. On the
campaign map, on a server without a loaded sector and in single player nothing changed.

Tests: `native_coop_head_miner` calls the stock function in all four cases and looks at the queued words and the screen
switch. Negative control: with `if ( fForceMapscreen )` as before the first case fails. Not tested: no installed probe
has a mine run low while a squad is in a sector. The same switch in `InitPreBattleInterface` is not touched here.

### A prone merc who had to turn to shoot held up both players

A merc who lies prone and shoots at something to the side gets up, turns, lies down again and fires. Now and then the
players' orders were then refused for 3 seconds ("interrupt left pending ... kind=5", 11 times in the saved battle
logs). Raising a weapon before an enemy's eyes raises stock's before-shot interrupt, and the script that raises it
resolves it (animation code 498), except one: `READY_RIFLE_PRONE` has no 498. When an enemy still sees the shot, the
shot's own interrupt takes its place and the end of the attack resolves that. An enemy at the edge of sight loses the
merc as they lie flat, and then the first one stayed.

Stock leaves it lying in single player too. It grants nobody an interrupt at the end of that attack, and it refuses no
order for it: the next interrupt overwrites it, a later shot in the same turn uses it up, or the change of turn clears
it. In co-op a pending interrupt holds every order. So the co-op server drops it at the end of the attack and does not
resolve it, which would give the enemy an interrupt that stock does not give there. What the enemy saw of the merc
stays counted towards their next one, as in stock. It is dropped only where its own action can resolve it no more
(`DropJa2StrandedBeforeShotInterrupt`): when the merc whose attack ended raised it, or when the merc who did is in
`READY_RIFLE_PRONE`. A merc who raises a weapon standing or crouched, say after a teammate's bullet hit them while they
aimed, keeps theirs for the 498 to come. Single player is unchanged.

By the code this also covers a gun that jams on such a shot, which leaves the same interrupt with the enemy still
watching. A shot called off between the raising of the weapon and the first round is still left to the 3 seconds.

Tests: `native_coop_remote_attack_completion --attack-lifecycle` (a prone shot nobody sees, the state a jam leaves
behind, a prone merc the shot hit; and what has to stay: another merc's and the shooter's own while a 498 is still to
come, and single player's). Not tested: the installed game, and a real jam. That the enemy loses sight just before the shot is read from the code and the distances
in the logs (20 to 27 tiles in nine of the ten cases measured; one at 13 is not explained by that alone), and no saved
log shows the jam.

### A talk panel that nobody could close

An open talk panel holds the whole game, as in stock, so somebody must always be able to close it. Three ways it could
stay open for good, all found by reading the code:
- **Barry talks.** The server refused every answer of the merc with profile 0, also Done: the command check took
  profile 0 for "nobody". Stock's "nobody" is 200 (`NO_PROFILE`), and the check now uses that. The client, the wire
  format, the published panel and hiring already took profile 0 for a real merc.
- **The player who opened it is gone or away.** Only that player could use the panel, even after their mercs were lent
  out. The server now forgets the opener when they go offline, so the panel is for whoever commands its merc: the other
  player after the usual 45 seconds. An opener who is here but does nothing for 60 seconds after the last line keeps the
  panel, but the other player's Done now works too (only Done, with one of their own mercs). An opener whose merc went
  down or was handed over can still leave.
- **The panel opens or stays open outside the players' turn.** Every answer waited for the players' turn, and an
  enemy's turn can itself wait for the panel (stock's AI holds some people while it is open). Leaving the published
  panel is now accepted in the enemies' turn, during an attack and in an interrupt; every other answer is refused there
  as before, and a shared box still comes first. Stock's Done takes down the panel, frees the NPC and touches neither
  the turn, the interrupt nor the attack count; `HandleDialogue` gives the screen back to the enemies' turn by itself.

Nothing changed on the wire. The server and the client use one rule (`CoopConversationUseFor`) and each times the 60
seconds from the panel's last change (`CoopConversationWatch`). The client's time starts when that change arrives, so it
does not offer a Done the server would still refuse. An answer that changes nothing on the panel does not start the
time again.

Left as is: a panel whose two parties are the same NPC (stock's `HandleNPCTrigger` when no merc is near) is not
published, so no player can close it. Closing needs one conscious merc of one's own in the sector. A player alone on the
server whose own shot waits for the enemy's interrupt that opened the panel cannot close it.

A shot of a player that waits for an enemy's interrupt to end does not hold up Done either (`sharedBoxPending`).

Tests: `coop_conversation` (who may use the panel, the 60 seconds), `dedicated_coop_tactical_host` (leaving in the
enemies' turn, under fire and in an interrupt, and nothing else there), `native_coop_move_preflight` (Barry, the opener
offline or idle, stock's Done run in the enemies' turn), `simulation_command_world_object_model` (profile 0 in the
command and its journal). Installed: `full_engine_coop_installed_talk_abandoned.py`. With the opener idle the other
player's Done works after 60 seconds (never in the build before); with the opener killed, the other player gets the
talk after 45 seconds and an answer. Not tested: taking down a real panel in an enemy's turn, and Barry in the
installed game.

### Nobody inside a house could be seen

The client draws the map file, in which every room has its roof, and it never took one off. A merc who walked into a
house disappeared under the roof on both screens, and so did enemies, people and loot in there. The probes did not
notice: they read the game's state, not the picture. An earlier note here said that the client draws no roofs; that was
wrong.

In stock a roof goes when a merc looks into the room (`RemoveRoomRoof`, which clears the room's `gubWorldRoomHidden`),
and a sector loaded again restores that from its map temp file. The server runs stock's code, so it has the answer.
- **Record:** `coop.rooms` (`Multiplayer/CoopRevealedRooms.h`), modelled on the exit grids: the world it speaks for and
  the numbers of the rooms seen, ascending, always the whole list, with a revision. 40 bytes plus 2 per room, at most
  1024 rooms (the game's own maps have at most 104). More than that marks the record unavailable: roofs stay.
- **Server:** `CaptureDedicatedCoopRevealedRooms` reads the flags every time the campaign records go out. It changes
  nothing.
- **Client:** for every listed room that still has its roof it calls stock's `RemoveRoomRoof` without a merc, so nobody
  comments on the room, then stock's `ExamineSlantRoofFOVSlots`. The list has its own message, so a roof can go between
  two snapshots. A new world starts with all roofs and applies the list again; so does a client that comes back.
- **Stock fault on the way:** `SetRecalculateWireFrameFlagRadius` walks two tiles around every tile of the room and
  wrote outside the map for a room beside its edge ("CLIP TO WORLD!" said its comment). It skips those tiles now. No map
  of the game has a room that close, so single player never hit it.

Both players see the same rooms, because what the team sees is shared in stock too.

Tests: `coop_revealed_rooms` (record), `full_engine_coop_client` and `full_engine_coop_admission_listener` (receipt and
sending), `full_engine_coop_client_presentation_world_host` (when the list is applied), `static_presentation_world_lifecycle`
(the roof piece of a seen room is hidden, that of another is not; with the call taken out the check fails, and with the
map-edge fix taken out the test crashes), `native_coop_exit_grid` (the server's capture). Installed:
`full_engine_coop_installed_rooms.py`, which reads the client's drawn map and keeps screenshots. In A9 a merc walked into
a house: its roof went on both clients, 61 rooms nobody had looked into kept theirs, and a client that was killed and
came back saw the same rooms open. The screenshots show the inside of the house.

The roofs themselves are shown with stock's Tab: see "Roofs, and sectors on raised ground".

### At night the towns were dark

The client darkened its world with the hour and drew no lamp: a town at night was as black as a field. In stock 113 of
the game's 261 maps have lamps, 5037 in all. Most burn from nine in the evening to seven in the morning, some only until
midnight, and those in basements always. San Mona (C5) has 65 for the night and 31 for the evening.

Light is no decoration in JA2: who stands in it is seen from further away, and the server reckons with that. The
players could not see it.
- **Record:** `coop.lamps` (`Multiplayer/CoopLamps.h`), modelled on the seen rooms: the world it speaks for, the light
  files in use by name (at most 32) and every lamp that burns (at most 1024; the game's own maps have at most 211):
  column, row, file, and whether it lights roofs only. 40 bytes, 32 per file, 8 per lamp. More lamps than that mark the
  record unavailable: the world keeps the sky's light.
- **Server:** `CaptureDedicatedCoopLamps` reads stock's light sprites and changes nothing. Lamps, break lights, flares
  and fires are in; a merc's own light (stock's option, off by default) and the flash of a shot, tracer or explosion are
  not. Those flashes now carry the mark `LIGHT_FLASH`, or every shot at night would send the list twice.
- **Client:** `LightDrawAllForStaticPresentation` starts from the sky's light and draws exactly the lamps of the list with
  stock's own `LightDraw`, so walls, windows and closed doors stop the light as in stock. That code asks the movement
  costs where a wall stands. A client has none, so `RunWithMovementCostsForStaticPresentation` works them out for the
  moment of drawing and throws them away. The lamps are drawn again when the list or the sky changes.
- **As in stock** a door that opens lets no light through until something else changes the lamps nearby.

Tests: `coop_lamps` (record), `native_coop_exit_grid` (the server's capture), `full_engine_coop_client` and
`full_engine_coop_admission_listener` (receipt and sending), `full_engine_coop_client_presentation_world_host` (when the
list is applied), `static_presentation_world_lifecycle` (light on land and on roofs, through an open door and not through
a wall or a closed one, darker and lighter skies, and nothing left behind). Installed: `full_engine_coop_installed_lamps.py`,
which compares the shade of every tile's land and roof on the server and both clients. In San Mona 96 lamps went on by themselves
at nine and lit 5109 tiles. All 25600 tiles were then the same on the server and both clients, as they were with a flare burning
and for a client that was killed and came back. So they were in Drassen's mine (57 lamps, on raised ground).

### Loot on tables and in open containers

Only what lay on the ground under a merc's own feet could be taken. A9 alone has items on tables and in crates that no
player could touch, and Arulco's houses are full of them.

In stock nobody stands on a table. `AdjustGridNoForItemPlacement` says from which tile a merc takes what lies on it, and
`GetLargestZLevelOfItemPool` that the top comes before the floor below it. The server asks the same functions.
- **What a merc can take without a step** (`ItemPoolWithinReach`): its own tile, and any of the four tiles beside it where
  the items lie on something that blocks the way and stock finds this side usable (no wall between, not the closed side).
  Diagonals do not count, as in stock. Owned piles, armed traps, mines and closed containers stay refused. A container
  that is open gives what stock keeps out of the picture (`WORLD_ITEM_DONTRENDER`) as well.
- **Walking up:** a move onto such a tile used to be refused, because nobody can stand there. The server now looks up
  where stock has the merc stand (`FindItemPickupAction`) and walks it there. Too few points and no way there are
  separate answers; the client says "no path" for the second.
- **Taking:** the item leaves the pool of its own tile. The code before took it out of the pool of the merc's tile.
- **On the wire:** a ground item says on which side of the merc it lies, and a loot marker how high it lies and whether
  it lies in a container, both in bits that were zero. Players of two releases refuse each other already.
- **Client:** the marker is drawn at the height of the furniture. A click on it, or anywhere on the picture of the
  table, means the table's tile and not the floor behind it (`LootTileMeant`). The hand shows at once there, as over
  stock's interactive tiles; over the floor it still waits a second and a half. Every click takes one item; a click
  after a refusal asks for the next one, so one item the merc cannot carry does not block the rest. An escorted person
  takes nothing and says so.

`GetLargestZLevelOfItemPool` returns the first raised height in the pool and not the largest; the server follows stock.

Tests: `authoritative_ground_pickup` (four sides, corners, walls, traps, owned piles, closed, open and switch crates,
heights; the rule for reach compared with stock's walking rule in 250 cases), `dedicated_coop_tactical_host` (walking
up), `coop_inventory_protocol`, and the client's controller, cursor, marker and click tests. Installed:
`full_engine_coop_installed_containers.py --mode table` and `--mode open`. One click walks the merc to the table and
takes the first item, a click on the picture of the table takes the second without a step, and the same with a cupboard
that stands open in A9.

Left then: closed containers (the next section), locked and trapped ones, and piles that belong to somebody.

### Closed crates, lockers and cupboards

A closed crate could not be opened. In stock it is a piece of furniture with a second picture, and a click changes the
one into the other (`HandleStructChangeFromGridNo`), which also shows or hides what lies in it.
- **What counts as one** (`IsWorkingContainer`): furniture that opens, stands on the ground, is no door, window or
  switch, and whose other picture really is the open one. Some of the game's furniture says that it opens and has no
  such picture; stock plays the sound and nothing changes. Those stay out.
- **The order** is the one for doors: the same message, the same price, the same walk up to it. The server makes stock's
  own change and checks afterwards that it happened. Opening one lets everybody look, as stock does, so an enemy can
  interrupt; closing one does not. A trap without a lock does nothing, as in stock.
- **Too few points:** the server now adds up the walk and the opening before it sends a merc off, for doors as well, and
  says so when they are not there. Stock does that; the server used to let the merc walk and then refuse.
- **On the wire:** crates are listed with the doors, marked in bits that were zero, with one more mark: nothing in it,
  something a player can take, or only things co-op cannot hand over (a trapped one, say). The last one keeps
  a click from closing a crate that only looks empty; the player reads why.
- **Who sees it:** nobody hears of a crate under a roof the team has not looked under, or of one behind a hidden tile.
  Doors go first when a map has more of both than the message holds.
- **Client:** it changes the picture as the server says (`synchronizeDoors`) and nothing else: no movement costs, no
  record for the map's temp file. A click on the picture means the crate. If there is something to take, the merc takes
  it; otherwise the click opens or closes it. A crate that stands open farther away, with something in it, is a walk and
  the first item with one click.

Stock opens only the first openable piece on a tile, and so does this.

Tests: `native_coop_move_preflight` (open, close, an order for the crate as it was, locks and traps, a switch, a window,
furniture without an open picture, two tiles, the walk and its price, roofs, what the players are sent),
`authoritative_ground_pickup` (what the contents count as), `tactical_world_snapshot_codec` (every value of the marks),
`dedicated_coop_tactical_host` (too few points), `static_presentation_world_lifecycle` (the picture changes and changes
back, without a step into the movement costs). Three of them were seen to fail with the code broken on purpose: nobody
looks after an opening, a crate sent the way of a door, no new picture. Installed:
`full_engine_coop_installed_containers.py --mode closed`. In A9 one click walks the merc to the only closed crate and
opens it on both clients, two more take what lies in it, and the last closes it.

Locked and trapped containers follow below, and after them what belongs to somebody.

### Locked and trapped crates

A click on a locked crate, locker or cupboard only gave a refusal. Stock has one menu for every lock: key, crowbar,
lockpick, explosive, look for traps, force, disarm.
- **Server:** the door-menu order (`AuthoritativeDoorActionCommand`) now also takes a container that works and that the team
  can see. Everything after that is stock's: the merc's animation, the skill rolls, the traps, the quote when a merc
  notices one, and the change of the crate at the end (`HandleOpenableStruct`). Afterwards the players hear what lies in
  it, as with one that was never locked.
- **Client:** the menu was there already, for doors. The crate it stands beside may now be chosen; it has no mark on the
  radar.
- **Fixed for the normal game too:** stock's menu never opened on a locked crate, locker or cupboard. A check on the merc's
  running action (`PendingDoorMatches`, added on 2026-08-13) knew the action for doors only, so a click there did
  nothing. This is in every release since v0.10.0-alpha1.

Tests: `native_coop_move_preflight` (which rows are offered, from beside and from afar, the kick, the lock that gives after
some tries, a merc who is stopped halfway, a trap noticed and one that goes off, a crate under a roof),
`ja2_headless_tests` (the normal game's menu accepts a crate and no other action) and
`full_engine_coop_client_presentation_passive_ui`. The first two were seen to fail with the changes taken out. Installed:
`full_engine_coop_installed_containers.py --mode locked` puts a lock on A9's crate and gives the merc a locksmith's kit. One
click walks the merc there and brings up the menu, its Lockpick row opens the lock in as many tries as stock's rolls take,
and stock opens the crate on both clients.

The check that plays battles let only the first merc lead a search. In the palace's basement that merc stood in a doorway
with a teammate right behind, so nobody moved again. The mercs now take turns.

### Things that belong to somebody

A pile in which the map has put a marker (`OWNERSHIP`) belongs to a person or a group. The players did not see such a pile at
all. In stock it looks like any other; whoever owns it and sees a merc take something reacts a second later, with a
remark or by turning hostile (`CheckForPickedOwnership`).
- **Server:** such a pile shows and can be taken, except for the marker. After a pickup the server sets stock's check
  (`AwaitOwnerReaction`, the step stock's own two places now share) for the tile the thing lay on.
- **One timer:** the game has a single timer for this and for a few other things, like Carmen who leaves or the queen's
  death. While something else waits on it, a thing that belongs to somebody stays where it is; a second later it can be
  taken. Stock would forget what was waiting.
- **Players:** nobody is told that something belongs to somebody, as in stock.

Tests: `authoritative_ground_pickup` (the marker is not offered, the owner sees a thing go by either way of taking it, an
owner who is not there does not, nothing happens for a pile of nobody's, another waiting check survives). It was seen to
fail with the check left out. Installed: `full_engine_coop_installed_containers.py --mode owned`.

Load-bearing vests followed later: see "Vests, rigs and packs" below.

### Open doors look open

The client changed the picture of a crate that opened, but never that of a door: it kept the picture from the map file, so
an open door still looked closed on both screens. The server's list of doors was right, and so were the clicks.
`synchronizeDoors` now does both. A door's two pictures stand in stock's two lists instead of next to each other. A door
that the team no longer sees stays as it was last seen, as in stock.

Tests: `static_presentation_world_lifecycle` (open, closed again, out of sight, a map that mixes the two up, a door with
one picture, one that cannot open), seen to fail without the change of picture. Installed:
`full_engine_coop_installed_door_actions.py` now compares what both clients draw before, while and after the door is open.

### Money

A merc picks money up like anything else. It joins the money that merc already carries, as in stock, and the panel names
the amount. To pay it into the account both players share, the player holds it and clicks stock's money button. Stock's
question names the amount; after NO the money stays on the cursor.
- **Order:** `DepositMoney` names the slot and the inventory revision the player saw. The server checks the exact amount
  again, books it with `AddTransactionToPlayersBookChecked` and only then takes the money from the merc. What the books do
  not take stays with the merc.
- **Limits:** the whole amount or nothing, no action points, and never more than the account can hold.

Tests: `authoritative_ground_pickup` (picked up, joined, paid in once; refused for another item, a changed amount, a full
account or books something else has open), `coop_tactical_authority`, `coop_inventory_protocol`,
`dedicated_coop_tactical_host`, `simulation_command_world_object_model`, `full_engine_coop_client_controller` and
`full_engine_coop_client_presentation_inventory`. Installed: `full_engine_coop_installed_containers.py --mode money`.

**Out of the account:** with nothing held, stock's money button opens stock's money box for the account; a right-click on
money a merc carries opens the same box to split it. $1000, $100 and $10 count up, and down with the right button. Done
gives the amount, and a right-click beside the buttons takes nothing. More than 20000 at once out of the account brings
stock's message.
- **Order:** `TakeMoney` names the slot (65535 for the account), the amount and the inventory revision. The server picks an
  empty place of the merc, books `TRANSFER_FUNDS_TO_MERC` first and only then creates the money. Without a free place, or
  when the account does not have that much, nothing happens.
- **On the cursor:** stock puts the money on the item cursor. Here it arrives in a pocket, and the panel then holds that
  pocket, so the next click places it as in stock.
- **Both players:** when the other one uses the account while the box is open, only the amounts in it change.

**Boxes come last in the frame:** the merc's panel was painted after every message box, so this box was there and nobody
could see it, and on a small screen the panel covered part of the others. `RenderFullEngineCoopClientBoxes` now paints
them after the panel. The installed check compares the finished picture with and without the box, and was seen to fail
before the change.

The same tests cover it, and the installed one takes 1130 out and splits 200 off. Its account holds less than 21000, so
stock's message about the 20000 is covered by the native tests' count only.

### A player who walks away with the game open

An interrupt belongs to the player whose merc may act, and the time controls to one player. The server passed an interrupt
for a disconnected player, and let the other one take the controls over. A player who was connected but did nothing held
the other up for as long as that lasted.
- **One minute:** the server alone times it (`CoopIdleWatch`). Anything that player sends starts the minute again, and so
  does the next interrupt or a new holder of the controls. An interrupt that waits for more than one player is not timed.
- **Nothing happens by itself:** the server only says that the minute is over (two bits in the campaign status). The other
  player then decides. In a sector a message says that D lets the interrupt pass (`PassIdleInterrupt`, which names the
  interrupt, so a late D never passes the next one). On the map a click on the time controls asks whether to take them over.
- **Taking over stops the clock,** as every hand-over does.

**A fault this brought up:** the server's own pass never worked, not for a disconnected player either (phase 0.4). It was put in
the queue, but `ValidateSimulationCommandDomain` refused it there: its general check lets only a player send an order under
co-op's rules. `PassInterruptCommand` has a check of its own, which allows the server, and now only that one counts. So far
the interrupt of a player who was gone ended only because their mercs were lent to the other one after 45 seconds.

Tests: `ja2_headless` (who may pass, seen to fail without the change), `coop_idle_watch`, `coop_campaign_status`, `coop_campaign_action`, `full_engine_coop_client_campaign_action_input`
and `full_engine_coop_client_controller`. Installed: `full_engine_coop_installed_time_lead.py --idle`, and
`full_engine_coop_installed_fought_battle.py` with `--idle-player` and with `--player-gone`.

### The players answer what somebody asks the squad

When somebody asks for pay, an escort or treatment, stock closes the talk panel and opens a YES/NO box. Until now the
server said no for the players (10.2). Now both players see stock's box with stock's words, and the first answer counts.
- **Asked:** recruits who want to be paid (both kinds), Conrad's lower salary, an escort, the hospital (paid and free),
  Angel's vest, and whether to spare Sergeant Krott, which the server used to answer with yes.
- **Still declined by the server, with a line in the messages:** boxing, Dave's vehicle, Waldo's repairs and Daryl's
  proposal. The lie to the queen still stops the run: her interrogation is a scene that co-op skips.
- **On the server** the native box stays open. Native frames, orders and saves wait, and the clock is paused, as for a
  surrender offer. An answer is the value stock's own button gives (`gMsgBox.bHandled`), so stock's callback does the
  rest in the next frame. The clock runs again only if it ran before.
- **On the wire** the talk record carries the question: its identity, who asks and the words, instead of a panel. One bit
  in the campaign status says that a question stands. The two arrive apart, so a client shows the box only with both.
  `AnswerNpcYes` and `AnswerNpcNo` name the question, so a late answer never reaches the next one.
- **Nobody leaves** the sector while a question stands, because a yes may bring somebody along. A server that is told to
  stop answers no, as does one that no longer plays a sector.

The hospital and Angel want their money from a merc's hands after a yes, so a merc needs cash first (see Money). An
escorted person is on one player's team and takes orders like a merc, with stock's limits (see "People the squad
escorts").

Tests: `native_coop_native_prompts` (every question that is asked and every one that is declined, one answer, a late one, a
stale one, the pause before and after), `coop_conversation`, `coop_campaign_status`, `coop_campaign_action`,
`full_engine_coop_client_campaign_action_input` and `tactical_battle_checkpoint_policy`. Installed:
`full_engine_coop_installed_question.py`: a villager asks to be escorted, one player says no, the other says yes the
second time, and the villager then walks where their player sends them. Not tested on the installed game: the real talks
that lead to these questions.

### A squad can walk out of a battle

Stock lets a squad leave over the map's edge while enemies are in the sector. Co-op had no way out of a battle other than
winning, surrendering or losing it. Now the same exit arrow and the same "Exiting Sector" menu work there too.
- **When:** in real time or in the players' own turn, without an interrupt, over a surface edge that can be crossed on foot.
  Everyone in the squad who can walk stands near that edge (`SoldierOKForSectorExit`), whichever player they belong to.
- **Who stays:** the unconscious ones, each in a squad of their own, as stock leaves them; and every other squad. The menu's
  "Go to Map" is off when somebody stays, because the battle then goes on.
- **The order** (`RetreatFromSector`) names the squad, the sector across the edge and the battle itself (its world
  generation), so a late one never touches the next battle.
- **On the server** it is accepted first and carried out once nothing moves and every answer is delivered. Then stock's own
  `RetreatGroupToPreviousSector` takes the squad out: it travels to the sector across the edge, also when a peaceful exit
  would enter that sector at once. Loyalty, the interrogation quest and the mercs' records follow
  `AllMercsHaveWalkedOffSector`.
- **When nobody is left,** the enemies keep the sector, five minutes pass as in stock, and both players are back on the map.
  When only unconscious mercs are left, stock's lost battle follows (captured or killed).
- **Dropped:** when the players end the turn first, or somebody moves away before it is carried out. The server's log says so;
  the players get no message.

**Two faults this brought up,** both found by reading and now covered by a native test:
- A battle lost while a militia fighter lay unconscious stopped the server: stock leaves that fighter to its autoresolve
  screen, so the sector was never unloaded. They now die with the lost battle, as stock's fallen enemies do.
- With every merc down, militia who beat the last enemy did not count as a victory: the battle ended as lost, and the
  unconscious mercs were killed or captured. The militia now win it for them.

Tests: `coop_campaign_action`, `full_engine_coop_client_campaign_action_input`, `native_coop_exit_grid` (the plan, who stays, and
stock's retreat with native squads) and `native_battle_resolution` (the two faults). Installed:
`full_engine_coop_installed_retreat.py`: the whole squad leaves (`--mode all`), two leave while another squad fights on
(`--mode split`), and three leave only an unconscious merc behind (`--mode fallen`). The test host puts them at the edge.
Not tested on the installed game: a retreat with militia in the sector, and over an edge other than A9's east one.

### People the squad escorts

Somebody who came along could walk with the squad, but nobody could send them away or talk to them. Skyrider, for one, has to
be spoken to at the helicopter.
- **Unescort** in stock's box on their assignment (the map's team list) lets them go. They stay in the sector where they are, as
  the villager they were, with their health kept, and what stock lets them say about it is in the message list. John and Mary go together, as
  in stock. Refused while squads may not change, as for the other lines of that box.
- **Why not stock's `UnEscortEPC`:** it ends in a dialogue event. On the server's map nothing runs those, so the person would
  stay on the team and no save could be made any more. `LeaveEscortBehind` does the same steps itself.
- **The Talk button** stands on the merc's panel where stock has it, with stock's picture. A plain click on somebody escorted
  selects them, so the button brings up the talk cursor: red over somebody to talk to. A click there talks, from afar after
  walking up. The button again, a right-click on the map and Esc put it away, and it works with the panel open. It is off while an item is held.
- **On the server** only somebody escorted can be talked to among the players' own people. `IsValidTalkableNPC` wants the
  talk cursor's mode for that; a server has none, so there the order itself counts.

Tests: `native_coop_on_assignment_battle` (`--escort`: who is refused, the record they leave, John and Mary),
`coop_campaign_action`, `full_engine_coop_client_campaign_action_input`, `full_engine_coop_client_presentation_inventory` (the
button) and `full_engine_coop_client_cursor_policy`. Installed: `full_engine_coop_installed_question.py` talks to the
villager with the button and then sends them away. Not tested on the installed game: John and Mary, and the talk with Skyrider.

### Vests, rigs and packs, and putting things down anywhere

What a merc wears on vest, thighs and back stayed where it was, and so did such gear on the ground or in a crate. The sling and the
sheath could not be used either. Putting something down was limited too: only from a pocket, only on the ground, and only on
a tile with nothing on it. A second thing on the same spot, the rifle from the hand or anything on a roof was refused.
- **Where the contents are:** what lies in the pockets of worn gear is in the merc's own slots. Off the body, stock keeps it in one
  list beside all items (`LBEArray`), and the gear only holds a number in it. The server's proof of an object now follows that
  number: gear is as ordinary as what it holds, two pieces inside each other at most. Gear whose contents are missing stays
  opaque, and looking at it repairs nothing (stock's own `GetLBEPointer` does).
- **Off and on:** stock's own move (`OBJECTTYPE::MoveThisObjectTo` with the worn slot) puts the contents in and takes them out. What
  the new gear has no room for goes to other pockets, and else to the ground, as in stock.
- **Its size** grows with what it holds. The server works that out on a copy before it moves anything, so a full vest does not go
  into a pocket that fits an empty one. Gear never goes into its own pocket, and a backpack with an open zipper stays on in combat.
- **Stays on:** gear with something in a pocket that no order can move, such as a trapped item. Off the body it could not be put on or
  picked up again. Once that thing is gone, the gear comes off.
- **Taking off and putting on** use the same click and the same order as any other slot, with stock's points for it.
- **Putting down:** from every slot, onto whatever lies there, also on a roof. On a bare tile a pocket still goes the exact way it
  went; everything else goes through stock's `AddItemToPool`. Refused in water where the item would sink.
- **Passing** to a teammate works from every slot too. When they have no room for worn gear, it goes on again with what it held.
- **Picking up:** a vest goes on at once when the merc wears none. What then falls to the ground can make the list of the
  world's items grow, and with that move the vest that is being picked up. The server works on a copy of it.

Not there: a pouch fitted onto a vest, and giving a character in the game something straight from what a merc wears.

Tests: `authoritative_inventory_swap` (off and on, two vests change places, a rig from left to right, sizes, the zipper, missing
contents, sling and sheath), `authoritative_inventory_transfer` (a pass from the body, and one without room), `authoritative_ground_drop`
(from the hand, from the body, on a pile, on and under a roof, on a marked mine, a stack that becomes two), `authoritative_ground_pickup`
(a vest that goes on and pushes knives to the ground) and `native_coop_inventory_capture` (the proof). Installed:
`full_engine_coop_installed_gear.py`: a merc puts down the weapon, takes the vest off and puts it on again, drops it on the weapon
and picks both up, and carries exactly the same as before.

### Roofs, and sectors on raised ground

A merc could climb onto a roof but do nothing there with the mouse: every click meant the ground below. And 27 of the game's 261
maps lie partly or wholly on raised ground, Drassen's mine among them. There every click meant another tile than the one pointed at,
in the mine four tiles away diagonally, so mercs walked to the wrong place.
- **Raised ground:** stock draws such a sector lower by the height of the ground at the map's first entry point
  (`SetInterfaceHeightLevel`), and its mouse then ignores heights. The client did not lower the view. It does now, and takes stock's
  answer wherever that tile lies at that height. People walk at no other height, and may stand right behind a ledge that is drawn over
  their feet. Everywhere else it looks up the tile that is really drawn under the mouse, where stock's own is off. On the face of a
  cliff, where no tile is drawn, it takes stock's answer again. (Until later that day the ledge won: in D13 a click at the feet of
  somebody on tile 14735 meant 15379, a rock nobody can stand on.)
- **The roofs:** Tab shows them, and the ground again (`ChangeInterfaceLevel`). The view goes along with the selected merc:
  when another one is selected and when the merc has climbed up or down. Each player has a view of their own.
- **What a click means** is on the level in view: walking, shooting and throwing at a tile, first aid, and picking a merc or an
  enemy by their tile. With another level in view than the merc's own a click to walk gives stock's "Path Blocked", and items,
  doors and stairs are not offered. The way up or down stays J.
- **A walk nobody can make** says "Path Blocked", or that the points do not reach, as in stock. It read "Command rejected: gameplay
  rejected". The server now says which it is.
- **Selecting a merc by clicking anywhere on the body**, as in stock. A click on a merc's head used to send the selected one to the
  tile behind.

Tests: `full_engine_coop_client_presentation_input` (the pick on plateaus, at their edge and on a cliff, the level, when the view
goes along), `full_engine_coop_client_presentation_map` (the height from maps of both layouts, none underground),
`full_engine_coop_client_presentation_click_resolver`, `full_engine_coop_client_presentation_interaction`,
`full_engine_coop_client_controller`, and for the refused walk `dedicated_coop_tactical_host`, `native_coop_move_preflight`,
`coop_tactical_protocol` and `full_engine_coop_client_presentation_command_feedback`. Installed: `full_engine_coop_installed_sectors.py` checks in every sector it enters that a click
at the feet of each person in view means that person's tile. In D13 it failed before (14255 became 13611).
`full_engine_coop_installed_climb.py`: a click on a merc's head selects that merc. The merc climbs a roof, walks there with a click,
stays put while the player clicks the ground with Tab's other level in view ("Path Blocked"), and climbs down again.

### An accepted retreat that does not happen

The server accepts a retreat and takes the squad off the map once everything on the field has come to rest. When the battle or the
turn ends before that, or somebody in the squad has moved, it gives the retreat up. Only its log said so. Now both players read it
in the messages ("Nobody retreated: your turn ended first."). Not seen in an installed run: the wait lasts a few frames.

### Why time will not run

When stock refuses to run the clock it opens a box that says why (`TellPlayerWhyHeCantCompressTime`). In co-op the server refuses,
and the client only had a technical line ("Native gameplay blocked this speed change"). That is what the players read after losing
their whole squad, when they have to hire somebody before anything can go on.
- The server's answer now names stock's reason where one can stand on the map: nobody is left who can lead a squad ("You can't
  compress time until you hire some new mercs!"), or mercs stand in an infested mine. `Ja2/DedicatedCoopTimeRefusal.h` asks stock's
  own checks. Stock's other sentences are about the loaded sector, and the clock on the map only runs without one.
- The player who pressed gets stock's sentence in stock's OK box, once for each refused setting. The other player gets none.
- A refusal that passes by itself (somebody talking, an event's lock) has no sentence in stock either.

Tests: `coop_campaign_time`, `native_campaign_time_controls` (both reasons from stock's own checks) and
`full_engine_coop_client_campaign_action_input` (`MapTimeRefused`). Installed: `full_engine_coop_installed_after_defeat.py` loses the
whole squad, presses Space on the map, reads the box and hires.

### Shots miss more often than the shown chance says

Over about 500 shots in unscripted battles with a shown chance of 10 to 59%, the players hit one in five where the cursor promised
one in three. This is JA2's own doing, not co-op's: with `INACCURATE_CTH_READOUT` on, as in the game's settings, a merc of little
experience reads the chance in big steps, so 28% can be shown as 50%. A throwaway server that wrote down each shot's real chance and
roll showed, for ten shots of one battle, that the chance worked out for the cursor before that rounding is exactly the one the shot
is fired with, and that every roll below it struck. In those ten the cursor promised 4.4 hits and the real chances 3.2; three
struck. Cover, which the number leaves out as in stock, can add to the difference. Nothing was changed.

### An enemy who stole a gun held everyone up

In three of the recent unseeded battles (`xx3a355n`, `liyo84m4`, `18p_35t1`) an enemy's turn ended only by stock's
deadlock breaker, after half a minute. The line the server now logs ("ai gave up") showed what it was in the last two:
an enemy trained in martial arts had taken a merc's gun from their hands and then stood still with the theft as their
unfinished action. In the first the theft was the unfinished action too, but nothing was stolen. Stock tells the AI
when an attack lands and when a pickup's animation ends, but never when a theft is over, in single player as well.

The AI now lets go of a theft once the thief stands still again with nothing pending: it worked or failed, the
victim was gone when they arrived, or something stopped them on the way. They go on with the points they have left.
A theft that cannot begin (nobody there, no way to them, too few points) ends the turn at once, as a refused punch
does. The AI plans it for a running thief and then may crouch, so too few points can happen. Both hold in single
player too.

The three older cases, all of 15 December, were two shots and a punch at a fallen merc's legs. What was found then is
under "Enemies were cut off in the middle of a burst", and neither kind has come back in the battles kept since.

Test: `native_ai_deadlock`. Installed: four unseeded battles after the change had three thefts and not
one turn that was given up; in two of them the thief went on to hit the merc in the same turn.

### An interrupt that nobody could use stopped the battle for good

In a battle against creatures in Drassen's mine sector (`my9m3nd8`) an interrupt opened during the creatures' turn,
and nothing moved after that for three minutes, when the probe gave up: no merc could use it, the team in control was
still the creatures', and no turn was given up. Civilians see a creature as an enemy, unlike a soldier, so the improved
interrupt system may give one of them the interrupt. But the AI passes over a civilian who is not alarmed nine times in
ten, and over one who cowers out of sight always. When that left nobody, `StartInterrupt` started nobody and ended
nothing. Stock's deadlock breaker does not help: it watches whoever the AI moves. Single player has the same fault.

Such an interrupt now ends at once and whoever was interrupted goes on. The server logs "an interrupt nobody can use
is over" with the actor and the team.

Test: `native_ai_deadlock` (a cowering civilian interrupts); without the change the interrupt stays open. That this is
what happened in `my9m3nd8` follows from its state only: that server did not log who had the interrupt. The one battle
fought there since (`zc4ndltw`) went on to its end without such an interrupt.

### Creatures in a town

Holding three of the four mine towns that creatures can infest starts stock's creature quest, and from then on creatures
may attack a town at night. Stock settles that in its autoresolve or its pre-battle screen, behind a pause lock. The server
has neither for creatures, so the campaign stood still for good, and a stop of the server ended without a save. Decided on
2026-12-24, until such battles exist: whoever is there beats the creatures off (`CoopTownBeatsOffCreatures`, Strategic/Creature
Spreading.cpp). `full_engine_coop_installed_creatures.py` brings an attack about in Drassen (D13) with stock's own quest and
event:
- **Nobody there** (`--who nobody`): the town loses civilians and loyalty as in stock, and both players read it.
- **Militia only** (`militia`), or **the squad there with the server on the map** (`squad`): they beat the creatures off
  without a loss, both players read who did, and the clock runs on. Nothing of the attack is left for the next sector that
  loads.
- **The squad in the loaded sector** (`loaded`): the fight comes and can be played. Both squads that met creatures at full
  strength (`--strong`) were beaten or nearly so. Against weakened ones the players won by shooting (6 turns, `loaded`). After a
  win and after a defeat alike the server went back to the map and saved, and after the win the clock ran on.

Raids by bloodcats, zombies or bandits (`CreatureAttackTown_OtherCreatures`) still go stock's way. They are off in the
installed settings.

### Weeks with most of the country held

`full_engine_coop_installed_weeks.py --days 21` gives the players every town but Tixa, Orta and Meduna and the three SAM
sites outside them (31 sectors), twelve militia in each and five million dollars, starts the creature quest and lets the
clock run. Everything after that is stock's own: the queen comes back for her sectors, creatures come at night, contracts
end. The players answer what they are asked. It found three things on its first days:

- **A lost sector was announced before its battle.** When reinforcements for a sector the queen wants back win the fight,
  stock hands it over while it still clears the battle away. The co-op server then had a notice about the loss open when
  it came to tell about the battle, called that an overlap and stopped. The two become one notice now, as they already
  did the other way round. Test: `native_coop_militia_notice`.
- **The 65th attacker crashed the server.** Its autoresolve without a screen made the soldiers of both sides in the places
  of a loaded sector, 64 for each side. Stock gives them places of their own because its autoresolve screen is open. The
  server now says that screen is open while it settles the battle, so it follows stock there too. The queen's attacks had
  66 and 96 soldiers in the first week. Installed: `full_engine_coop_installed_militia_battle.py --outcome army`, a
  hundred attackers. Those soldiers were also freed without what they carried, in single player as well.
- **Boxes that only tell something never reached the players.** The server closes them itself, and only its own log had the
  text: militia who left because nobody paid them, promotions, debts at a facility. The players read the box's own
  words in their messages now. Test: `native_coop_native_prompts`.
- **A percent sign in a message could crash the game.** The test of the above tried "100% sure". Stock formats a message,
  then takes the result for a format again: when it hands it to the tactical and the map screen, when it wraps it into
  lines and when it draws it. A sign followed by the wrong letter then reads something that is not there. The old
  multiplayer chat did the same with what a player typed. A finished message is only text from there on. Also single
  player.

Without that money the campaign stands still on the eighth day, and that is stock: the unpaid militia go home, the
contracts end, and with nobody on the team stock refuses to run the clock.

### Rocket launchers and throwing knives

The players could aim and fire only guns. A LAW or an RPG did nothing in co-op, so no merc could hurt a tank with one, and
throwing knives stayed in the pocket. Stock aims both with the gun's cursor and sends them through the same shot, and so does
co-op now (`IsDedicatedCoopAimedWeapon`): at an enemy or at a tile, with stock's chance, points and aim levels. A grenade
launcher or a mortar is still thrown.

A gun is still in the hand after the shot. A knife is not, and a launcher of one shot lies on the ground as an empty tube, so
the server's record of the attack takes the launch itself as the proof that it happened (`RecordDedicatedCoopAttackLaunch`).
A launch that never came is still an interrupted attack.

Tests: `native_coop_launch`, `native_coop_inventory_capture`. Installed, each through the shipping client:
- `full_engine_coop_installed_fire_preview.py --weapon knife|rocket|loaded`: the cost and chance at the cursor, the shot,
  the same points on both clients, and the weapon spent as in stock (one knife fewer; the empty tube on the ground; the
  launcher in the hand without its rocket).
- The same with `--tank`: a tank placed before the merc loses 45 of its 100 health to an RPG and 35 to a LAW.
- `full_engine_coop_installed_fire_tile.py --weapon rocket|knife|attached`: at a tile beside an enemy. `attached` is a gun
  with a grenade launcher attached and chosen. Such a shot used to end as one that never came, because the gun's own rounds
  are not used.

Stock asks an attachment it did not find whether it exists (`OBJECTTYPE::exists()` on a null pointer), for instance with an
empty attached launcher; eleven places rely on it. Clang for Linux and Windows takes that test out, which leaves a read of
address 2, in single player too. That was found in the compiled code, not in a crash report. The build keeps the test now
(`-fno-delete-null-pointer-checks`); Apple's compiler always did. Test: `native_coop_launch`.

The merc with the launcher is made a good shot for these runs: stock takes 25 off the chance of anyone untrained with it,
which left the starter merc none at night.

### A slow or dying connection

Until now every test had both players on the server's own computer. `full_engine_coop_installed_slow_link.py` puts a
relay between each client and the server that behaves like a real line: `JA2_COOP_TEST_LINK="delay=40 jitter=15
kbit=8000"` in the environment is a good VPN, `"delay=150 jitter=60 kbit=2000 stall=20:3"` a very bad one (0.3 s there and
back, 2 Mbit, silent for three seconds in every twenty). It works for every installed test.

**On the bad line a battle could not be played.** The server kept 32 changes of the battle for a player who had not
confirmed them yet, and had at most 8 on their way. A moving battle has 20 to 40 changes a second. Whoever was more than a
second behind got the whole battle again, which was out of date before it arrived: 4444 times in half an hour, against 4
times on the good line. An order given in between belonged to a picture that no longer counted, so it was refused.

- The server keeps 512 changes now and has up to 256 on their way, together at most 128 KB. The limit in bytes is there
  because a connection holds at most 256 KB of unsent data.
- After a silence the confirmations arrive all at once, more than the server's queue of 64 holds, and that closed the
  connection. A confirmation covers all changes before it, so a newer one now replaces the one that still waits. The same
  goes for the questions the client asks while the mouse moves over the map (the cost of a walk, the chance to hit).
- A player whose connection is full holds up only their own pictures. The other player's go on, and so do everybody's
  orders.

**Nobody waits any more for a player to confirm.** The return to the map, the stairs, a retreat, the end of a scene or a
battle's notice, and a player joining a sector that is already loaded all waited for an instant in which nobody owed the
server a confirmation. With anybody walking on a slow line that instant never came: "return to the map" was accepted and
nothing happened. None of those steps needs it. A player who was behind gets the whole picture afresh in every case. They
now wait until every order that reached the server is carried out (`ordersSettled`), and up to five seconds for the answer
to somebody's order to leave.

**Dead lines.** `full_engine_coop_installed_dead_line.py` cuts one player off in the middle of a battle without a word, and
restarts them or lets the line come back.

- Either side now gives up on a silent connection sooner: the client after 30 seconds, the server after 45 (both 120). An
  attempt to connect that nobody answers ends after 15 seconds and is tried again.
- After about ten seconds of silence the client says so, and it says so again when the server is back.
- A returning player no longer fetches the campaign again (several megabytes) if the server still has the same one. During
  that download they counted as absent, so their interrupt passed and their mercs were lent.
- The clock stops when nothing has come from the player who leads time for twelve seconds. Nobody else could stop it.
- A client started before the server, or while the server changes sectors, waits for three minutes instead of ending.

**Orders on the map.** Every order named the exact state it was given on, and a squad on the march changes that every second
or two. On the bad line a third of the orders came back as out of date. An order that names its squad, merc or sector is now
judged on that alone; paying a contract, dismissing a merc, handing over the time controls and answers to a question still
need the current state, because two players could otherwise do them twice. Stopping time is never too late, and a stop
pressed while the last order is unanswered is kept until it can go. A hire that was refused only because something else
changed is asked again at the same price.

**An order under way outlives a cut and a question.** An order that never ended stopped the server after 3600 frames, and
those were counted while the whole game stood still for somebody's yes or no, or while a player thought about an interrupt:
a shot still in the air then ended the session after a minute. The count now stands still too. And a player whose connection
broke during their own shot could lose the battle's picture for good after coming back, because the client still had "under
way" for an order nobody waited for.

**Smaller gaps a second reading found.** While one squad fought, another one that reached bloodcats, or somebody nobody had
spoken to yet, still opened stock's box and stopped the server; it now waits a few minutes at a time, as a squad that
reaches the army always did (`DedicatedCoopArrivalsKept`). A robot left behind on its own in an attacked sector made a
battle nobody could decide; the server settles it, as when all mercs lie unconscious. A merc whose walk to the doctor's bed
was cut short refused every door until the server was restarted (`ReleaseDedicatedCoopScene` gives them back). The trapdoor
of A10 shows after a retreat out of that sector too. Not done: the flag behind "an enemy turned up and was gone again before
any fight" is not saved, so a server stopped in that very moment finds the sector unsecured.

Results on the installed game with the bad line: the map's clock and controls pass (`map_time`, twice), and so does the
question that both players may answer (Pacos). The battle fought by the script takes 190 turns with three whole pictures
instead of 4444, but it does not end within the script's time, so a complete battle on such a line is still unproven. With
the good line, a player whose connection died without a word has their mercs back 32 seconds after starting the game again;
the case where they only wait passed once, and failed once through a mistake in the check itself, which has been corrected
but not yet run again.

Tests: `full_engine_coop_server_session`, `full_engine_coop_admission_listener`, `full_engine_coop_tactical_server`,
`full_engine_coop_campaign_sync_client`, `full_engine_coop_campaign_sync_loopback`, `mp_sdl_net_transport`,
`coop_campaign_action`, `coop_campaign_time`, and the client's input tests.

## UI parity: stock's own team panel, merc panel and turn bar on the client (2026-12-25)

What lies under the world on a client's screen is now stock itself: `RenderTEAMPanel`, `RenderSMPanel` with the whole
inventory, the faces, tooltips and buttons, and `HandleTopMessages` for the bar that says whose turn it is. The plain
panel, the turn banner with its button, the two black strips over the battle and the yellow line for a secured sector are
gone from the screen.

**Records.** Stock draws from soldiers, so the client's soldiers now hold what stock looks for. Three chapters of the
shared book carry it: how the campaign is played (`CoopCampaignRules`: inventory, attachments, squad size, traits and what
else decides how something is drawn), a sheet for each merc of the team (`CoopMercSheet`) and every item in every slot
with its attachments, contents and load (`CoopItemRecord`). Of a teammate's merc the sheet is the short one: what stock
shows of a merc in the team panel, no skills, no contract. Only a page that changed is sent. `CoopClientMercRecords` puts
all of it on the client's soldiers as real `OBJECTTYPE`s and keeps it, and the loaded faces, over every exchange of those
soldiers.

**The host.** `Ja2/CoopClientStockPanels.h` tells what a panel needs of its surroundings and in which order it is asked in a
frame. `Tactical/PanelHost.h` is the gate in stock's callbacks: with a host bound a button says which one it was and does
nothing else, and the regions under faces, hands and slots do nothing at all. What the host hears becomes the order the
client already gives for the key (`CoopClientPanelOrders`): the end of the turn, the map, the stances, climbing, stealth,
the fire mode, looking, the hand and the talk cursor, the next merc, the next squad, the view of the roofs. No single
player code path changed: without a host each gate is one test that fails.

**Differences from single player, on purpose.** An item that hangs on the cursor is still the merc's until it is put
somewhere, so the panel is drawn with that slot empty while the soldier keeps the item. Swapping both hands by a
right-click costs what the server asks for a swap. The panel of a merc stays open while the player gives orders beside it;
with an item on the cursor it takes every click, as before.

The panel made by hand is gone: its roster, its portraits, its turn banner with the button, and the switch back to it.
When a picture of stock's panels is missing nothing stands in for them; the client says so in the terminal and plays on
with the keys.

While the others have the turn, the bar at the top says how far they are, as in single player: the server tells how many
of them are on its list and how many have begun (`CoopTurnProgress.h`), and stock lets its bar creep there.

Not there: the backpack and zip buttons, and the stealing the hand cursor does in single player.

Tests: `coop_merc_records`, `native_coop_merc_records` (records there and back, hostile bytes, stock's objects built
again), `coop_panel_plan` (which squad, which bar, which order), `native_coop_stock_panels_640`, `_1024` and `_1280`
(stock's real drawing on three screens over pictures made by the test: places, colours, tooltips, buttons, and that no
soldier, item or command changed); `architecture_boundaries` keeps the gate in every callback. For the installed game,
`tests/full_engine_coop_installed_stock_panels.py` puts the client's two panels beside single player's for the same save;
it has not been run yet.

## Leaving a sector as stock does, and the map as one player's view

**The exit menu is stock's.** A click on an exit arrow or an exit tile asks the server (chapter `SectorExit` of the shared
book, layouts in `Multiplayer/CoopSectorExit.h`). `CaptureDedicatedCoopSectorExit` lets stock's own `OKForSectorExitOf`
judge it and answers with the facts stock's menu is built from, or with the reason, which the client says in stock's words.
`CoopSectorExitMenu` is `InternalInitSectorExitMenu`, `SingleMoveAction` and `AllMoveAction`: the selected merc or the whole
squad, the check box for the next sector, and the help text of each line. The server plays the same menu again before it
accepts the OK. A merc who goes alone gets a squad of their own and remembers the old one (stock's merge allowance), the
unconscious stay, and the frame loop lets them go once nothing they do is still under way (`runSectorLeave`). While others
stay, the sector stays loaded and whoever left travels on the map; that also works on stairs, underground and out of a
battle. "Every player goes" is still the old way: the world is put away, saved and the next sector opened.

**M shows the map to one player.** `FullEngineCoopClientMapView` lets the map's own rules read the campaign as if no sector
were loaded, on this client's screen alone; the server knows nothing of it and judges every order as before. The team list,
the filters, the messages and the sleep, contract and assignment menus are the map's own. A click on the battle or on the
time controls shows stock's small "BATTLE IN PROGRESS" panel, whose Go to Sector goes back. The view closes by itself when a
question, a conversation of the player's merc, their interrupt or the enemy's offer to surrender needs them. Options, help,
saves and chat open over it as over the campaign's own map.

**The map's orders work over a loaded sector.** `DedicatedCoopMapMercNow` (`Ja2/DedicatedCoopMapOrders.h`) says where a merc
stands: elsewhere, here in a won sector, here in a fight, or here and led by the other player.
- Elsewhere everything works at once, also during a battle: routes with their travel box, assignments, sleep, dismissals and
  the militia of other sectors.
- Out of a won sector a route or a dismissal is accepted and waits until nothing the team does is half done
  (`runMapDeparture`); then only those people go and the sector stays loaded for the others. When nobody would be left to
  hold it, the client asks "Go back to the map? Every player leaves this sector." and sends the order once everybody is
  out. The time controls and the Laptop button ask the same.
- Nobody is taken out of a fight, and nobody commands the other player's mercs in a won sector: the server says so in words.
  Work is judged by the same function as the menu beside a merc in the sector (`MayAssignInDedicatedCoopSector`), so whoever
  was at work when the enemy came can be called back to a squad from the map too. A contract is extended anywhere, as in stock.
- A sector that becomes contested again forgets a departure that was still waiting.

Differences from stock that stay: stock also dismisses a merc in the middle of a battle and lets the computer finish some
running battles; stock's laptop opens over a loaded sector; and M, which on stock's map switches the mines on, goes back to
the sector here (the Mines button still does it). The creature lair's warp question does not come up.

Tests: `coop_sector_exit`, `coop_campaign_action`, `native_coop_exit_grid`, `native_coop_exit_grid_menu`,
`native_coop_routes`, `native_coop_map_boxes`, `native_coop_map_boxes_dismiss`, `native_coop_on_assignment_battle_in-sector`,
`full_engine_coop_client_campaign_action_input`, and the Python tests of the peaceful-sector and retreat probes.

**The crate in O3.** The remote control that opens the statue there, stock's way into the palace, lies in a crate that no
player could open: neither of its two pictures has the open flag, and co-op took it for plain furniture. Five crates in P3
are the same. Of such a pair the second picture now counts as the open one, on the server and on every client
(`StructureStandsOpen`). Tests: `native_coop_move_preflight`, `authoritative_ground_pickup`,
`static_presentation_world_lifecycle`. The way itself (crate, remote, statue, tunnel, palace) has not been walked yet.

**Six walls the campaign review found.** Written and tested by unit tests only; none has been seen on the installed game.
- A Meanwhile scene that came up while somebody's shot was in the air held the very frames that end the shot, and its Skip
  waited for that end. The scene now waits for the shot (`DeferDedicatedCoopMeanwhile`). If that shot begins a fight, the
  scene comes later, as stock does it with enemies about.
- A retreat or a lost battle in the middle of a scripted talk left "in conversation" set, which held the clock and refused
  orders in every later sector. Every way out of a sector now ends its scene (`UnloadCurrentWorldAndItsScene`).
- A gift that a shot or a sighting interrupted left giver and taker engaged, and the civilians' turn never ended.
  `EndInterruptedDedicatedCoopGifts` lets both go on; a scripted gift to a merc then lies at the giver's feet and the quest
  goes on, and between two people of the script the giver keeps it.
- A server stopped between Fatima's descent and the departure from A10 forgot that the crate had to move. The map itself
  shows it, so the server sees it again (`DedicatedCoopHideoutSurfaceUnfinished`). A stop just after Miguel read the letter
  no longer ends his talk before the food quest either: the next entry goes on from there.
- Of a dead enemy's magazines stock only lowered the number, not the pile, and nobody could pick up a pile that says less
  than it holds. The pile now matches.
- The mark of an old fall (`tryingToFall`) in a save made before 25 December refused orders and saves for good. A merc who
  is at rest no longer counts as falling.

### Everybody gets their own mercs back (7.3)

Whose merc is whose lived only in the server's memory. A new server process gave every player a new identity, so on
another evening the mercs were dealt by number: the one who joined first got all of them, the other then took the last half.

- The client makes a random key once per campaign and keeps it in its co-op folder (`client-player-key.bin`). It goes to
  the server with every request to join. The server works out a public identity from it that cannot be turned back into
  the key, and keeps, saves and shows only that.
- The save has a new optional section `OWNR`: the players who had a merc of their own, and per merc whose they are. A resume
  puts this into the ownership ledger before the first save and before anybody can join.
- A player who comes back is not new: they get their own mercs and take no share of anybody else's, also when they gave
  most of theirs away with Alt+J. Who does not come back locks nothing, their mercs are on loan as after a drop.
  A loan ends when the owner is back, also in the middle of a sector. Until now it outlived that, and Alt+J on their own
  merc was refused until the next sector.
- An unknown key, or none, is a new player with a fair share as before. They now take mercs on loan first, so
  nobody who is here gives up their own for a player who is away.
- Whoever joined but never got a merc of their own, only loans or nothing because one merc cannot be split, still has
  that share coming: they take it once they lead nobody and every owner is there, or on another evening as a new
  player. Before, the owner's return left them with nobody for good.
- A connected player's place cannot be taken with the key: "this player is already in the game; every player needs a
  co-op folder of their own". A player who is away gets their seat back with it, also when the credential was lost.
  That ends the credential from before: of two people with copies of one folder, the one who is in the game stays, and
  the other cannot put them out with what they got earlier. Only a copy of the whole folder made during that same
  server run holds the present credential, and moves the connection as it always did.
- Whoever leaves the campaign for good with Alt+X gives their mercs up: who leads one keeps them, the others are dealt.
- A campaign saved before this and a folder without a key go on as before; the first new save has the section.

Written but not run on the installed game yet: `full_engine_coop_installed_battle_resume.py --own-mercs`. One player gives
a merc to the other, which makes a split of one to three that no fresh deal makes; the server stops and resumes, and
everybody must have exactly their own mercs. It also looks for the players' keys in the server's files and logs.

Tests: `coop_session_protocol` (the key, the derivation, who gets which seat), `full_engine_coop_admission_listener` (a
copied key over a real connection), `full_engine_coop_client`, `full_engine_coop_client_campaign_scratch` (the key
file), `coop_actor_assignment_policy` (another evening, a new player, a borrower's share, leaving, the section's bytes),
`ja2_headless` (the section in a save file) and `native_coop_arrival_battle` (the native team and vehicles).

### Wall switches, mines and booby traps

**Switches.** A lever or button on a wall (`STRUCTURE_SWITCH`) was on no client: no hand, no order. Now it travels in the
door snapshot with a mark of its own (`wallSwitch`). The hand shows over its picture, a click walks the merc in front of it,
and the door order throws it. The server makes stock's own change (`ActivateSwitchInGridNo`), which sets off everything that
listens to that switch: doors, lights, explosives. What those do reaches the players like any other change of the sector.

**Mines.** When a merc spotted a mine, the dedicated server answered stock's question with "yes" and put up the flag, but no
client saw it, and nobody could do anything with it.
- The flags are a page of the shared book (chapter `MineFlags`, `Multiplayer/CoopMineFlags.h`). Only tiles where stock's flag
  stands are on it. Stock's mark in the map without a flag (militia found it, the team laid it, somebody took the flag
  away) is not, and a mine nobody has found never is.
- Routes are planned on the server, where the flag has always kept the mercs off the tile.
- A click on the flag walks the merc beside it and brings up stock's four answers with their points: disarm, inspect,
  remove the flag, blow it up. The box is the client's; the answer goes along with the order (`TrapAnswerTacticalIntent`,
  kind 32), the server checks that the same mine is still there and in reach, and calls stock's callback.
- A mine that was set off blows up a moment later. Stock locks its screen for that time; here the server refuses every
  other answer about a mine or a trap until the explosion is over, or a second player could set the same mine off again.
- A mine whose flag somebody took away is still there. A merc ordered onto its tile stops in front of it and says so, and
  the flag stands again, as in stock.

**Booby traps on items.** An item with a trap was hidden from the players and could not be taken.
- It shows like any other item now, and nothing tells the player about a trap nobody has noticed.
- A merc who reaches for it does what stock does: they notice the trap, or it goes off. When they notice it, the client asks
  stock's question. "Yes" sends the disarm order, "no" leaves the item where it is. The next click on it asks at once.
- An owner nearby reacts to the reach and to the disarm, as to any other pickup.
- What does not fit into the merc's hands and pockets lies at their feet; stock puts it on the mouse.
- Stock clears the settings of a detonator after every disarm. In a gun, a key or money the same bytes mean something else:
  a gun forgot its kind of ammunition, a large sum lost a part. The co-op server clears them for explosives only. Single
  player still has that fault.
- A pickup that is refused never says that a trap is the reason.
- Reaching costs no points, a disarm costs stock's.

A flag goes with its danger: once a lever has switched the mine off, or when all that is left on the tile only works by
remote control, the flag comes down and the tile is free again (`StepIsDangerousInGridNo`). In the palace basement such a
flag stood in the only doorway to the queen.

Not covered: mines on roofs, a mine whose flag was taken away (it cannot be clicked again), and the box for something that
is armed or a tripwire.

Tests: `native_coop_move_preflight` (switches), `authoritative_ground_pickup` (a trap noticed, disarmed or gone off, a mine
disarmed and set off, full pockets, an owner, the answers that are refused), `native_coop_exit_grid` and `coop_lamps` (the
page of flags), `static_presentation_world_lifecycle` (the flags on the client's map), `coop_inventory_protocol`,
`dedicated_coop_tactical_host` and `full_engine_coop_client_controller` (the questions). None of this has been tried on the
installed game yet.

## The item in hand on a tile or a person

Stock's click with an item in hand (`HandleItem`) is one order now, `UseHandItem` (intent 30): tile, level, the item the
player saw, and the answer to stock's box when there is one. It cuts fences, mends and refuels, draws blood from bodies and
people, puts a can on a door, builds and removes sandbags, handcuffs, takes pictures, splints, gives items to somebody
else, plants bombs, mines and tripwire, presses the detonator, and takes the head, the clothes or the whole body.

- `Tactical/HandItemUse.cpp` first looks (`PlanHandItemUse`: stock's branches in stock's order, no change and no dice) and
  then begins with the same stock functions. `HandleItem` itself is untouched for single player.
- **A walk first.** The server answers with an ordinary walk to stock's action tile. The client keeps the order
  (`FullEngineCoopClientHandItemOrder`) and gives it again when the merc stands still there. Another order, another
  selection, another item in the hand or a fight that breaks out ends it. A merc who stops on the way and gets no further
  ends it too, and the player reads that they stopped.
- **Stock's boxes.** The server never opens one. It names the question in the answer (receipt reasons 41 to 47), before the
  walk; the client puts up stock's box (`FullEngineCoopClientHandItemBox`), and the order goes again with the button. The
  server holds the button until the animation reaches the place where stock would ask (`TakeHandItemAnswer`).
- **Refusals.** Stock's own words where it has any (no detonator, armed already, no building with enemies around, no path,
  not enough points); where stock only shows a grey cursor, a plain line.
- **The cursor** is stock's for every such item, good or bad, with the points for the walk and the use in turn-based combat.
  Both come from the server (preview kind 6), which looks at the tile with the same function.
- **Explosions.** Bombs set off by the detonator go through stock's explosion queue, which the server waits for before it
  takes the next order, as after a grenade.

One stock fault went with it: the last piece of wire on a roll armed whatever stock had handled last instead of a wire.

Not in it: the X-ray device, a tripwire the team knows of under a fence (cutters refuse it; disarming is an order of its
own), and mending in the middle of a fight, which stock does not do either.

Tests: `native_coop_move_preflight` (the look, and the fuel can), `authoritative_ground_drop` (a wire off the roll, from
the order to the ground), `dedicated_coop_tactical_host`, `coop_tactical_authority`,
`coop_tactical_protocol`, `coop_tactical_preview`, `simulation_command_world_object_model`, `native_coop_inventory_capture`
(cursors), and the client's controller, cursor and command-feedback tests.

### Fire control as in single player

Full auto fired the one round stock starts to count from, a burst went into one tile, nobody could aim at a head, the
sights could not be changed, and a rifle with an empty magazine kept its own grenade launcher from firing. Now:

- **Rounds.** On a locked shot in full auto the right-click goes to the next count that costs more points, and from the
  last one (in orange) back to one; the wheel steps up and down, with Alt or after L where `USE_AIMED_BURST` lets it aim
  too, and the comma aims. The count stands beside the bars, or above the points with the loaded rounds below.
- **Spread.** The left button held for stock's 300 ms on a burst or full auto and drawn over other tiles spreads the rounds
  over them, one tile for each round, six at most. Letting go shoots; the right button, or letting go over a panel, gives
  it up. The drag does not latch on the players' own people, which stock's does.
- **Body part.** The part of a standing or crouching person under the mouse is aimed at, for a shot and for a blow, and
  named under the points. A blow has stock's one aim level and shows its points, the walk there included.
- **Sights.** `.` and Q step through the sights of the gun in hand, firing from the hip included (`SCOPE_MODES`).
- **Under the barrel.** The launcher or gun under the barrel fires with the rifle's own magazine empty. The server gives
  stock what it gives itself, the launcher or that gun and not the rifle that holds it (`StockAttackItem`): the launch
  took the points of a throw by hand before, made the wrong sound and was not in the merc's records, and the bullets of a
  gun under the barrel were the rifle's. The chance at the cursor is the one the launch rolls. A rifle grenade needs a
  round in the rifle.
- **Real time.** Nobody aims there. Stock's click gives every shot and blow all the aim there is, and so does the server.

The rules are pure (`Utils/FireControlModel.h`); stock keeps its own code. The client never prices anything: the preview
request carries the wanted rounds, the body part or the tile, and the answer says what so many rounds cost, what the next
and the previous count are, how many are loaded and the chance for each bar. The server computes it with the same
functions as the shot, with the order's rounds and body part put on the merc for that moment (`OrderedFireControl`), so
that the shown points are the points of the order. An order without a number, from the first click on somebody, gets the
count stock's cursor starts with. An attack that does not come takes its rounds, spread and body part off the merc again,
where the next attack would have found them.

Wire: `AimedFirearmAttack` and `MeleeAttack` have two bytes more, `FireAtTile` carries rounds and up to six tiles in the 26
bytes there are, `CycleScopeMode` is intent 33, and the sight rides in three free bits of the public fire-mode byte.

An aimed blow is paid for with half of its aim and strikes with the whole of it, as stock's (`UseHandToHand`, `UseBlade`).
A drag let go before its price has come names no rounds if it has gathered more tiles than were counted; the server then
gives every tile one, as far as the merc can pay. A box, the talk panel, the inventory or a door menu that comes up during
a drag ends it. Found on the way, also in single player: after the sixth tile of a spread the burst script looked for a
seventh behind the array and could turn the merc anywhere for a moment (`Tactical/Soldier Ani.cpp`, code 448).

Two differences from stock on purpose: the wheel for fewer rounds goes back a step where stock's steps over the price and
returns to where it was, and a shot is never ordered for more rounds than are loaded. The rounds a tired or untrained merc
fires beyond the order are stock's and happen on the server.

Not done: stock's cursor pictures for each aim level and the cursor of the new chance-to-hit system
(`NCTH`), and the head or legs of somebody lying down (`ALLOW_TARGET_HEADANDLEG_IFPRONE`, off in the game's options).

Tests: `native_coop_move_preflight`, `native_coop_attack_lifecycle`, `native_coop_launch`, `native_coop_melee_approach`,
`coop_tactical_authority`, `coop_tactical_preview`, `dedicated_coop_tactical_host`,
`full_engine_coop_client_controller`, `full_engine_coop_client_cursor_policy`, `simulation_command_world_object_model`,
`tactical_world_snapshot_codec`, `utils_cursor_state_model`.

## Radar, message lines and overhead map (2026-12-25)

The client had a radar and six message lines of its own. Stock's code draws them now, on what the server replicates.

- **Radar.** `RenderRadarScreenForStaticPresentation` (`TileEngine/Radar Screen.cpp`) draws stock's picture, dark at night,
  and the dots of the client's copies of the people. A press moves the view, and it follows the mouse while the left button
  is down. The marks of doors and the pink outline are gone. `Ja2/CoopClientRadar.*`.
- **Message lines.** The window in `coop.message.log` holds 48 lines instead of 8 and says how stock got each of them: into
  the tactical lines, into the map's list with a beep, or into that list in silence. `Ja2/CoopClientMessages.*` hands every
  line once to stock's queue, which does the rows, the gaps, the age and the beep. F12 and Ctrl+F12 work. The server itself
  no longer keeps a queue of tactical lines: nothing ever took one off. The first window after a connection holds only old
  lines: they stand in the map's list, but are neither shown in the battle nor heard. When the client asks for its state
  anew in the same sector, the lines stand as they stood and none comes twice.
- **Overhead map.** Insert or a right click on the radar. It shows the people the client has, and the items its own mercs
  know of: by name within reach, else only a dot. Stock's game waits while this map is up and the server's does not, so the
  map closes by itself when a fight or a talk begins, or the sector goes away. Opening it closes the merc's inventory, as
  stock goes back to its team panel. `Ja2/CoopClientOverheadMap.*`.
- **People in the world.** The client's copies now carry a side, and with a side stock's renderer lights hostile people its
  own way, and draws as a ghost everyone the selected merc does not see. The server does not say yet who of the team sees
  whom, so every merc counts as seeing them all.

What a person says still stands among the message lines, because the client has no text box beside the face yet.

Tests: `coop_message_log`, `coop_client_radar`, `full_engine_coop_client_presentation_passive_ui` and
`full_engine_coop_client_presentation_actor_proxy_bank`. The installed driver has a `RADAR` verb and the keys `INSERT`, `F12`
and `CTRL_F12`.

### What became of a sector

A client draws a sector from its own copy of the map file. Until now it got lamps, seen rooms, exits and doors from the
server on top of that, and nothing else: a blown wall stood on, smoke was not to be seen, and neither were corpses, blood or
what lies on the ground.

The server now tells every player what the loaded sector looks like where that is not what the map file says
(`Multiplayer/CoopSectorPicture.h`), in four chapters of the shared book. A page is one kind of thing in one block of 16 by 16
tiles (larger blocks in maps larger than stock's):

- **Tiles**: every picture on a changed layer (ground, things on the ground, walls and structures, their shadows, roofs,
  things on roofs). That covers walls, fences, windows, trees, craters, debris, blood, broken crates, and what a script moves,
  such as the hideout's crate and trapdoor. The server remembers each map file as it reads it (`SetWorldMapReadObserver`, the
  last line of `LoadWorld`) and compares; nothing is hooked into the explosions. Open doors and crates are told shut, because
  doors have their own record.
- **Clouds**: smoke, the gases, burning ground, signal and extinguisher smoke, on the ground and on roofs.
- **Corpses** the team has seen, with place, clothes and camouflage. Wrecks burn.
- **Items** in sight, the first three of a pile, as stock draws them.

What is on the ground in a room that nobody has looked into is held back until somebody does. The last page names the world it
belongs to: a client draws nothing of a new sector before it has all of it. A player who joins late or comes back gets every
page there is. The pages come after those of all other chapters and after the answers to orders, so nobody waits for a picture.
A block with more to tell than one page holds (32 KB) is cut off, and the rest of it looks like the map file. On a map of stock's
size a page has room for a block of which every tile was blown to pieces.

The client puts the pages on its own world with stock's pictures and layers
(`Ja2/FullEngineCoopClientPresentationSectorPicture.cpp`). None of it can do anything. Stock's own step for moving pictures
(`UpdateAniTiles`) can set off explosions and hurt people, so the client has another one that only turns pages
(`UpdateAniTilesForStaticPresentation`). The drawn items are no items, the dead do not rot, and none of the game's random numbers
are used. A picture that this installation does not have is left out. A door or crate that has no room to change stays as it is
until the next snapshot; it no longer takes the whole sector off the screen. The player's own settings for blood, moving smoke and glowing
items count.

Shots through smoke needed nothing: the chance to hit that the client shows is the server's, and the server's line of sight
already goes through its own smoke.

Not in it: the explosion itself and bullets in flight. An item under the cursor is still
picked up through the markers beside the merc.

Tests: `coop_sector_picture` (the record), `static_presentation_world_lifecycle` (drawn, stepped, taken back, and read back as
the server reads it), `full_engine_coop_client_presentation_world_host`, `full_engine_coop_admission_listener`.

## Strategic map: what the team knows of the country

The co-op map drew the country as if nobody had ever been anywhere: no shading, no enemies, no mines, no loyalty, no
landing zone. It now shows what stock's map shows, and nothing else travels.

**The page.** `Multiplayer/CoopCampaignKnowledge.h` is page 0 of the book's chapter Country, at most 4549 bytes. For each
sector: visited or not, whose airspace, who holds it, the landform, militia training, the seen items, and the enemies as
exactly as stock knows them (nobody, "there", or a number, with a heading only where stock draws the arrow). Then the towns
(found or not, loyalty, control), the mines with their income, the found SAM and refuel sites, the prisons, Skyrider's
helicopter and the landing zone. `CaptureDedicatedCoopCampaignKnowledge` asks stock's own question
(`QueryPlayerKnowledgeOfEnemiesInSector`, split out of `WhatPlayerKnowsAboutEnemiesInSector` so that asking changes
nothing). A town, SAM site or prison nobody has found is not on the page, nor is a count nobody has made.

**The picture.** `FullEngineCoopClientMapKnowledgeLayers.cpp` draws with stock's pictures, places and order: the shading, the
sites, the mines' text, the enemy boxes after the squads' and the militia's, the question mark, the arrows, the item counts,
the bullseye and the helicopter. The rules without a renderer are in `FullEngineCoopClientMapKnowledge.h`. Towns have their
loyalty line, and the red name when it is too low to train militia. All six filter buttons work.

**The sector information box.** A right click on a sector opens stock's town, mine or sector box
(`FullEngineCoopClientMapSectorLines.h` builds its lines, `FullEngineCoopClientMapSectorBox.cpp` draws it). Its Inventory
button is greyed: there is no sector inventory on the co-op map.

**The landing zone.** Every hire landed where the campaign began, because the zone could not be moved. In airspace a click on
the bullseye picks it up and the next click puts it down (`FullEngineCoopClientMapLanding.h`); the order carries the zone the
player saw. `MoveDedicatedCoopLandingZone` checks it again with stock's rules (not before the first landing, not in a closed
sector, not under the enemy's sky) and takes the mercs already on the way along. Any player may move it. Every player reads
stock's line when it moves, also when the server moves it because the enemy took the airspace. Stock does not tell the
mercs on the way about that move; it lands them where the zone is when they arrive. So a landing that comes due first
follows the zone (`PostponeDedicatedCoopAimLanding`): the checked landing refuses a merc bound for the old place, and that
refusal ended the server.

Left: the items' list, militia orders with a right click, and flying the
helicopter. The levels below the ground are in "The character panel, several mercs and the levels of the map".

Tests: `coop_campaign_knowledge`, `coop_client_map_knowledge`, `native_campaign_knowledge`,
`native_campaign_aim_arrival_dispatch` (the zone moved while a merc was on the way), and
`test_full_engine_coop_installed_map_filters.py` for the helpers of the installed probe
`full_engine_coop_installed_map_filters.py`. The probe's new steps (mines, items, airspace, the box, the landing zone there
and back) have not been run on an installed game yet.

## Battle events: what is heard and seen for a moment

Everything a battle shows and is over at once travels as one short event: shots and their light, bullets and thrown things
on their way, hits, blood, explosions, sounds and voices, the circles that point at somebody, camera jumps and the damage
numbers. What an event did to the world travels in the world itself, as before; an event changes nothing.

- **On the server** stock's own entry points tell one listener (`Utils/BattleEventObserver.h`) what they start: every way to
  start a sound, `CreateAnimationTile`, the bullets, the physics objects, the muzzle light, the locators, `LocateSoldier`,
  `SlideTo` and their kin, and every place that sets a damage number. Without a listener, as in single player, nothing
  changes. `Ja2/DedicatedCoopBattleEvents.cpp` listens and takes notes; it settles them when the pages are written.
- **Who gets what**: a merc of the team must see the tile (`SoldierTo3DLocationLineOfSightTest`) for a picture, except for an
  explosion, which stock shows everybody. A sound is always heard, but one from an unseen place comes from the middle of a
  square of twelve tiles: a direction, as stock gives it, never a place. An unseen shooter's bullet appears where it comes
  into view. Whose voice an unseen one is stays unknown. A camera jump to one player's merc goes to that player only, and so
  does the place where that merc's shot missed (stock's "show misses", each player's own setting). Where a shot that
  everybody sees ends, and where something bursts, the hit is seen and heard without anybody looking there. When the turn
  begins every player goes to the merc they lead.
- **Stock asks whether a sound plays**: only without the sound of a whole burst does it play single shots, and a turret or a
  fire stops by the number of its sound. The server has no sound, so the listener gives those numbers (`soundStarted`), but
  only for a file that exists; `StopJA2Sample` ends such a sound on the players' computers too.
- **The pages** (`Multiplayer/CoopBattleEvents.h`): a ring of 48 blocks of 64 events, kept for ten seconds, and a head that
  tells a computer that comes in where to begin. So nothing old is played after a new connection.
- **On the client** `Multiplayer/CoopBattleEventPlayer.h` plays each event once, 150 ms late, in the rhythm in which the
  server saw it. `Ja2/CoopClientBattleEvents.cpp` draws them with stock's pictures as guests on the drawn world, without the
  settings of a tile animation that hurt or set off something, and takes them away again. The light of a shot or explosion
  keeps the shades it covers and puts them back (`LightShowFlashesForStaticPresentation`).
- People walk between two snapshots instead of jumping (`Ja2/FullEngineCoopClientWalkPolicy.h`), and a door swings from one
  picture to the other.

Tests: `coop_battle_events`, `native_coop_battle_events`, `full_engine_coop_client_presentation_interaction`, `static_presentation_world_lifecycle` (the
drawn world is the same before and after the effects).

## Squad orders, turns and the pause in a sector

The chapter `SquadOrders` of the shared book (`Multiplayer/CoopSquadOrders.h`, `Ja2/DedicatedCoopSquadOrders.cpp`,
`Ja2/CoopClientSquadOrders.cpp`).

**Several mercs at once, in real time.** Stock's rubber band, `=` (everybody this player commands), Shift+click on a face and
Alt+click on a body pick a group; a plain click on one of the own mercs ends it. The group stays on the player's own screen.
Then a click on the ground, L or W, S/C/P, PgUp/PgDn, Z and Esc reach everybody picked; a right click while the left button
is held sends the whole squad, twice quickly at a run. Alt+Z and Shift+R are for the whole squad, as in stock. Only this
player's own mercs come along. While the band is drawn the view stays where it is. Shift+R does what stock's does
(`ReloadWeaponsLikeReloadAll`): with no enemy left in the sector it fills every gun and magazine this player's mercs carry,
from what lies around too; with enemies about, whoever holds a gun loads theirs from their own magazines, and in turns only
the gun in hand, for points.

**One order, one answer.** A group order names what, whom, where and how. The server gives each merc the command their own
order would give, with the same checks (`DedicatedCoopTacticalHost::orderOneOfMany`), so one who cannot holds nobody up; who
that was and why comes back in one list and is told in stock's words. For a move everybody gets a free tile of their own
around the one that was clicked, never behind a wall and never on a mine the squad knows of; with Shift, or with stock's
option for it, they keep their places. Nor does an answer give away somebody the squad doesn't see. A merc who is only behind
the rest of the group is asked again for a few seconds, until the way is clear, but not when their player was away meanwhile.
An order that turns overtook on its way is refused; one that a pause overtook waits and runs when the game goes on, as a
single merc's order does.

**The other keys.** X changes places with somebody beside the merc, or lies down when nobody is there; in turns nobody spends
the points of a teammate's merc on it. A click on a militia opens stock's menu: grey without line of sight or radio, "Move
to" in real time only. From too far away the merc walks up to them first. D begins the turns while an enemy is about, Ctrl+X
while sneaking up on one, Ctrl+Shift+X and Ctrl+T switch as in stock, and Ctrl+D ends the turn without interrupts. That last
switch is one for the whole team in stock, so it holds for both players until their next turn.

**The pause.** Stock's Pause key stops a loaded sector for both players, and both see stock's "Game Paused" box with who
pressed it (the name that player goes by in the chat). Any key or click of either goes on. Native frames stop as for a box
both players share; the server's own clock for deadlines and watchdogs stands still too (`DedicatedCoopGameNow`). Whoever
leaves meanwhile holds nobody up, and when a player comes back and their mercs can only be handed over by the running game, it goes on after
three seconds.

Tests: `coop_squad_orders`, `native_coop_squad_orders`, `dedicated_coop_tactical_host`, `full_engine_coop_client_cursor_policy`.

## A campaign begins at the laptop (2026-12-25)

A new campaign used to start with four mercs the server hired and landed by itself, on options written into the server.
It now begins as stock's does.

**The first team.** The server creates the campaign, pauses its clock and waits (`StarterMissionState::StrategicIdle` while
`gTacticalStatus.fDidGameJustStart`). Both players hire at the laptop with the starting cash of the difficulty. A checked
A.I.M. hire now works before the first landing, with stock's own timing: everybody in the one helicopter, no extra day for
the flight. In stock the player lets time run and lands; here the same controls say "ready to land", and the server
launches once everybody who is there is ready (`CoopCampaignStartReadiness`). That includes a player whose game is still
loading the campaign (`playersAtTheTable`), and one whose connection broke is waited for half a minute. A hire takes back
that player's own "ready". The client opens the laptop once, as stock does, shows stock's
box when somebody wants to land without a team, and asks in a YES/NO box when only the teammate is ready.

- The launch path took exactly four starters with a week's contract and paid gear. It now takes any first team that is
  hired, on its way, and has one arrival event each (`ClassifyDedicatedCoopStarterCampaign`). That is also what a resume
  before the landing meets: the server goes back to the laptop stage with the mercs that were hired.
- Whoever hires a merc owns them, in the first team and later (`CoopActorOwnershipLedger::claim`). A player who hired
  nobody still gets a share at the first battle. As before, this is kept for one server run.
- `--campaign-start=starters` keeps the old automatic start. Every installed probe uses it (`server_command`).

**The settings.** `DedicatedCoopCampaignChoices.h` has an option for everything stock's new-game screen offers and for the
1.13 features screen. What is left out comes from the player's own `ja2_sp.ini`, read by stock's own function
(`GameInitOptionsScreenInit`). A choice the server cannot play is refused in words before the campaign exists; a mere
setting that does not fit its screen gives way as in stock. Campaigns that exist keep what they started with: the options
were in the save already, the features now are too (`GAME_OPTIONS`, in bytes that were filler, count 0 in older saves,
which go on taking the features from the files). Mini events are left out on purpose, because their scripts wait for a click
on the server.

The settings travel as page 1 of the book's chapter `CampaignStart`, in the lines that stock's V key prints, with the
choices those lines leave out. V prints them on the map and in a sector. The client keeps 128 lines of messages, so that these do not push out what the server said.

Known limits: a landing still needs an enemy in the arrival sector, as before. A player who sits in the laptop sees the
teammate's question only once they are back on the map.

Tests: `coop_campaign_start`, `native_campaign_features`, `dedicated_server_options`, `dedicated_coop_mission_bootstrap`,
`native_campaign_aim_hire`, `coop_actor_assignment_policy`, `coop_message_log`. Not yet tried on the installed game.

## The skills menu, the cover menu, the building plan and the robot

The chapter `Skills` of the shared book (`Multiplayer/CoopSkills.h`, `Ja2/DedicatedCoopSkills.cpp`, `Ja2/CoopClientSkills.cpp`,
`Ja2/CoopClientSkillMenu.h`).

**The menu.** A or $ opens stock's skills menu for the tile under the mouse, and so does Alt+right-click. The server fills one
page with what this merc may do there now, asked of stock's own `TacticalActorSkills::canUse`; the client draws stock's boxes
from it, with stock's grey lines and hover texts and the rings of the spotter. A box that asks where from, how many or what to
drag opens from the page too, so one order goes out at the end and nothing on the server waits for a click. The server asks
stock again and runs stock's function. An order is taken at the moments and from the mercs every other tactical order is
(`DedicatedCoopTacticalHost`): not during a question to both players or the team's first aid, and not from somebody on an
assignment. The box to win an enemy over is stock's as well; its callback was split in two (`ResolveTurncoatAttempt`,
`GetTurncoatApproaches`), so that a server can answer it. "Bandage" in the first box is the player's own Alt+A.

**What stock says.** Its lines go to both players' message lines. Its short answers ("not enough action points",
`MSG_UI_FEEDBACK`) are a box on the screen of whoever clicked, so on the server they reached nobody: while an order of this
chapter runs, `SetScreenFeedbackObserver` catches them and the player who gave the order gets them as its answer. Where stock
says nothing at all, the server does.

**The displays.** Ctrl+C is stock's box with sixteen buttons; Shift+C, Shift+V, both with Alt for the traps, Del and End work as
in stock (`KeyMeans`). The
server sends the coloured tiles of the display each player has switched on: the two views of cover (24 tiles around the merc,
worked out in slices of three milliseconds), the detector, the trap networks, the tracks for a merc who can read them, the
building plan, and the chance to hit (stock's "CTH mode") as far as the gun reaches in the direction the merc looks, 60 tiles at
the most, with the aim the player has chosen. The client puts them on its map, and with the last one also the blast and the
splinters of the grenade or bomb at the mouse; stock draws them where the throw will really land, the client round the tile the
mouse is on. Nobody learns about a mine their merc's detector does not find.

**The plan.** Ctrl+Alt+A chooses what is built (stock's box with two lists and the picture), Ctrl+A puts it on the plan under
the mouse, Ctrl+B marks something to be torn down. The plan is the sector's own, so both players work on the same one.

**The robot and `\`.** A click on the robot with ammunition in the cursor loads it (see "Stacks, piles, attachments and the
robot"; this order refuses it); another part goes into the first free place of the robot it is made for. Anything else is
answered with stock's line about the ammunition the robot needs. A robot nobody holds the remote for is no longer offered as a
merc to command. `\` does what stock does with what is just ahead of the merc: it breaks the window with a crowbar in hand, or
takes hold of what can be dragged.

A fault of stock's found on the way: `AddFortificationPlanNode` was meant to refuse a picture the structure does not have, and
let every one through.

Tests: `coop_skills` (every page and order, cut and wrong bytes, the menu's boxes, the lists, the cover menu's buttons, the
order of Alt+Shift+V, every key); `native_coop_skills` (the server against stock's rules: whose merc, whose turn, a radio
operator with militia who have mortars next door, a skill used and refused and who says so, a display on and off, the coloured
tiles, the plan, a part for the robot, another sector).

Not done: "Hide" and "Get Intel" (stock takes the merc off the map and leaves the sector at once; the server says so in words);
the robot's own inventory panel, so nothing can be taken out of it; the small signs on
a face for a merc who spots, focuses, drags or listens. Stock's planning mode has no key and no code that starts it, so there
is nothing to rebuild. None of this has been tried on the installed game yet.

## Hosting and joining from the menu, options, help, saves, names and chat

The chapters `Saves`, `Chat`, `Players` and `Options` of the shared book (`Multiplayer/CoopSaves.h`, `CoopPlayers.h`,
`CoopOptions.h`; `Ja2/DedicatedCoopSaves.cpp`, `DedicatedCoopPlayers.cpp`, `DedicatedCoopOptions.cpp`; the client's side is
`Ja2/CoopClientPages.cpp`).

**The lobby.** Multiplayer in the main menu (or M) asks "Co-op" or "Versus". Versus is the old way, untouched. Co-op opens
`Ja2/CoopLobbyScreen.cpp`, stock's join screen with other fields. Its host starts this same program again as the server,
with the options the manual gives, its output in `coop-server.log`, and reads that log until it says that admission
listens. Then this program goes on as a client by starting itself in its own place (`sgp/ProcessRelaunch.h`), so a client
from the menu is exactly the client of the command line. When it ends it goes back to the menu, or to the lobby with the
reason in words. The server is not an SDL "background" process: on macOS SDL never learns the number of one, and stopping
number 0 stops the game's own process group. The host's game asks the server to stop with a file in the server's folder,
because Windows has no signal for it; Quit asks about that, and so does closing the window, after which no menu follows. A
second click on the window's corner ends the game without an answer. The waiting window (`Ja2/CoopWaitingWindow.cpp`) needs no game data, so it is there
while the game files are still being compared.

**Stock's screens.** `CoopClientPages` runs `OptionsScreenHandle`, `SaveLoadScreenHandle`, `HelpScreenHandler`, the message box
and the old multiplayer's chat box over the map or the battle, one at a time, with stock's own frame order. While one is
open, everything behind it is out of the mouse's reach and the client draws nothing else; afterwards all of stock's state
that the page touched is as before. The two screens ask small hosts (`OptionsScreenHost`, `SaveLoadScreenHost`) where they
would read or write a file; without a host, in single player, nothing has changed. A question of the server's closes a page,
except the chat.

**Saves.** Saving is an order. It is carried out at the first moment the campaign can be saved, by the ways that were there
already, and the bytes are copied to a place of the list (`Ja2/CoopSaveArchive.cpp`), each with a small file that has its
size and checksum: a copy that was cut off is no saved game. The server's own checkpoints go round through places 1 to 5.
Loading needs a yes of every other player who is there (`CoopLoadVote`: two minutes, no answer means no, somebody who is
gone for twelve seconds ends the question). Then the server saves where it is, makes the older save the campaign's newest one
with a checked copy (`DedicatedCampaignBoot::publishOlderSave`), ends without waiting for anything the players still sent, and
starts itself again with `--campaign-action=resume`. The clients were told
to expect it, and start themselves again as well: nobody's memory has anything of the campaign that is gone.

**Names and chat.** A client sends its name once per connection. Names are kept for one run of the server, never written to a
log, and never the same for two players. The box of a paused game says it too. Joined and left notes wait for the name and pass
over a short break. Chat lines go to everybody's message lines and into the log of stock's box; five lines in four seconds is
the most.

**Options.** A player's own are in stock's file, which now is copied beside the client's folder for that player's next start
(`CoopClientSettings`); from the menu, the first start takes those of the player's own games. Thirteen switches that change the
campaign are the server's, and any player may change them. Two of them, real-time sneaking and the forced turn mode, have
stock's keys as well (Ctrl+Shift+X and Ctrl+T, see "Squad orders"); keys and options show and switch the same thing. Stock's own
auto save, the automatic fast mode and the shipments cheat stay as the server has them, and a box says so. The 1.13 features
button is off, because a campaign keeps the features it started with.

Tests: `coop_saves` (every page and order there and back, cut and wrong bytes, the vote, names, chat, the archive with real
files), `coop_lobby` (addresses, the commands against the programs' own parsers, the server's log, the stop file, a player's
options over two evenings), `native_coop_saves` (the server's answers, and whose each option is), `dedicated_campaign_boot` (an older save becomes the newest one, and is resumed),
`full_engine_coop_client_options`, `state_registry` through `ja2_headless`. Not yet tried on the installed game.

Known limits: a new campaign's settings other than the difficulty come from the last new game of the host's own; the names of the
players are not kept over a restart of the server, their games send them again; the host's computer must stay awake.

### Scenes, the ending, the helicopter and the ring are shown

**Meanwhile.** The server does not load the palace and does not wait for a screen. It reads the scene from stock's own
scripts (`NPCData\NNN.npc`) with stock's own rules, `NPCConsiderQuote` included, and writes who stands where and what each
of them does and says, one step after the other (`Ja2/DedicatedCoopScenes.*`, `Multiplayer/CoopSceneScript.h`). Every
client draws the room from its own map file, walks the people about and lets them speak with its own voices and words
(`Ja2/CoopClientScenes.*`, `Ja2/CoopClientSceneStage.*`, `Multiplayer/CoopScenePlayer.h`). The box is stock's: OK plays the
scene for both, Skip ends it for both. When every player who is there has seen it, the server gives the answer it always
gave, and the campaign goes on; after fifteen minutes it does so anyway. A player who joins in the middle sees the scene
from its beginning. In the interrogation either player answers the queen; after five minutes without an answer she takes
silence for a no. What cannot be shown falls back to the text. The room has the lamps its map has at that hour, faces move
their eyes and lips as everywhere else, Elliot's face shows the shot, Joe runs where stock lets him run, and whoever
punches walks up first. A scene waits up to ten seconds for a merc who is still speaking, and has its own song and fade.

**The interrogation** is asked like every other scene, but nobody leaves it once it plays. Without a prisoner in the cell
(they died, or were fired) it is left out, as in stock. Stock then opens the prison's sector, so that the prisoners can
fight their way out; co-op always takes stock's other way, Skip: they stay prisoners and can be freed.

**The ending** plays once the queen is dead and her last words are over: the square, every merc's goodbye, the film and
the credits, on each screen by itself. A campaign that was won before the server started does not end again. **While the
creatures still have their queen, Deidranna's death does not end the campaign**, as in stock: once the sector is quiet the
people cheer and ask the squad to go on, the clock waits for the scene, and the campaign is won when the creatures' queen
is dead, too (`DedicatedCoopCampaignWon`). Before, co-op stopped the campaign there.

**The helicopter.** The mercs are on the ground at once, as before. The clients play stock's script over it: the shadow,
the noise, three mercs at a time down the ropes and a few steps aside (`Ja2/CoopClientLanding.*`,
`Multiplayer/CoopLandingShow.h`). An order for a merc, a fight or Esc ends it.

**Boxing and Daryl.** Darren's questions and Daryl's proposal go to the players like every other question; before, the
server said no. The match runs on the server as in single player, and the bell rings on both screens.
A match uses combat mode, which made the server take the ring for a new battle that nobody could win any more: the squad
could never have left San Mona. The sector now stays secured during a match (`EvaluateDedicatedCoopPeacefulTacticalStep`),
and the victory that combat mode forgets is put back after it (`keepVictoryThroughBoxing`).

**Not shown.** The mercs' weapons in the last scene. An air raid cannot happen in this version of the game, in single
player neither: nothing schedules one.

Tests: `coop_scenes_tests` (pages, scripts, the player of a scene, the helicopter's timetable), `native_coop_scenes_tests`
(the server's side on stock's own rules: a scene seen by both, somebody who joins in the middle, a scene without files, the
queen's question, the people who cheer and the last scene, a landing, the bell, the smile), `native_coop_meanwhile_tests` (the
interrogation without a prisoner), `native_coop_surrender_tests` (who is asked), `dedicated_coop_mission_bootstrap_tests`
(a match is no encounter). Not yet tried on the installed game.

## Stock's battle menus in a sector

- **The right button held** on the ground for a quarter of a second opens stock's menu of ways to move and act, with its
  icons, help texts and grey entries. Walk, Run, Sneak and Crawl set the stance and pace; Look, Talk, the hand and the item's
  own action bring up their cursor. Let go sooner it is the click it always was. Cancel leaves the cursor as it was; a click
  beside the buttons and Esc go back to moving, and the right button does nothing to the open menu (stock's rules).
- **Held on one of the team's mercs** in a won sector it opens the assignment menu of the map there, whole, with its boxes
  and questions (see [Every assignment](#every-assignment-of-stocks-menu)); so does a left click on a merc who is at work, as
  in stock. It also opens for a player whose mercs are all at work, who commands nobody then and could not call one back
  otherwise. The server changes the assignment in the loaded sector, but not while auto-bandage runs. When enemies come while
  a merc is at work, calling them back to a squad is all that is left, in the players' own turn. Over any other merc the
  ways-to-move menu opens during a fight, or while enemies may be about: stock shows a mostly grey assignment menu then. Rest
  and Wake stay on the map, and doctors, patients and repairers start where they stand (stock moves them to the place they
  entered the sector).
- **A locked door** shows stock's panel of nine buttons over the merc instead of a list of words, with the points of each
  choice in a turn. Open is a choice too, as in stock.
- **The left button held on the selected merc** and drawn up or down shows stock's arrows, without a mouse cursor; letting go
  changes the stance or climbs, and is never a click on what the mouse is over by then.
- **Alt with the mouse on a person** shows stock's words about them. The server writes the words, for a person the asking merc
  sees; the client is never told what it may not know.
- **An attack on one of your own** asks stock's question first, once for each person until the answer is Yes.
- Stock has no question about ending the turn while somebody could still act, so co-op has none.

The data is the shared book's chapter `BattleMenus` (`Multiplayer/CoopBattleMenus.h`): page 0 has each merc's grey entries,
climbs and door costs, page 1 the words about the person asked for. Every choice is an order that already existed, except Open
at the door menu (`DoorAction` code 1), the look and the assignment in a sector (`CoopPersonLookOrder`,
`CoopSectorAssignOrder`). Server: `Ja2/DedicatedCoopBattleMenus.cpp`; client: `Ja2/CoopClientBattleMenus.cpp` with the rules in
`Ja2/FullEngineCoopClientBattleMenuPolicy.h`.

One fault was in the port itself: stock's tooltip about a person was cut after 255 characters.

Tests: `coop_battle_menus`, `full_engine_coop_client_cursor_policy`, `native_coop_move_preflight`, `platform_legacy`,
`native_coop_on_assignment_battle_in-sector`. Not yet seen on the installed game.

## Stock's boxes on the strategic map

The server answered most of stock's message boxes itself, or left a line in the message list. They are now boxes on the
players' own maps, through the shared book (chapter `MapBoxes`, `Multiplayer/CoopMapBoxes.h`): `Ja2/DedicatedCoopMapBoxes.*`
writes the pages and carries out the answers, `Ja2/CoopClientMapBoxes.*` draws the boxes and reads the mouse and the keys,
`Ja2/CoopClientMapBoxState.h` holds the rules a test can run without a screen.

- **Boxes that only tell something** (militia who left for want of pay, a promotion, the museum's "You must leave the museum
  first!") open for every player, also over a battle, each closing their own. The words stay in the message list too. Whoever
  joins or comes back is not shown old ones.
- **The update box** ("Mercs Completed Assignment:" and its four sisters) shows the faces, the bars, Continue and Stop. The
  first answer counts. Continue lets time run as fast as it did before the box; so does the time leader's own control, and
  that closes the box too. Space and Esc answer it, and a right click is Stop, as in stock.
- **A leaving merc's gear.** Dismissing somebody brings up stock's question about the equipment for the player who asked. A
  merc who goes unasked on the map stays on the team until their owner has answered; when that owner is away, whoever is
  here is asked. The two places are worked out when the box is shown and checked again with the answer, because the army may
  take the airfield in between, or the merc may walk on. An A.I.M. merc who has not signed elsewhere has stock's Rehire
  button beside them: they stay, and their contract menu opens again. Unlike stock, a merc too weak to talk and the robot are
  asked about too, where stock lets their gear vanish.
- **The same question over a loaded sector**, for a merc who can't stand a colleague any longer. They leave between two
  orders, never in the middle of a shot or in the enemy's turn (`SettleDedicatedCoopDepartures`). Stock unloads a sector with
  its last merc, and here both players still look at it: so that one leaves, paid or not, once everybody is back on the map,
  where the server takes the players then (`DedicatedCoopDepartureWaitsForMap`). Whoever a player dismisses from the map over
  that sector leaves once nothing there is half done (`AcceptDedicatedCoopMapDeparture`), never out of a battle.
  While a battle stands on the map (its panel, the autoresolve or placement window, its news) nobody leaves at all.
- **Fired too soon.** Whoever is dismissed within three hours of signing stays away for some days, and an A.I.M. merc tells
  A.I.M. and their friends, as in stock. It counts when they leave, not when somebody only opens the box.
- **Contracts.** The contract menu opens by itself, once, for each merc whose time is up.
- **Refusals on the map:** nobody can sleep just now, and why; a squad under the ground; time that cannot run before the
  first merc is hired.
- **Outcomes in stock's words:** a defeat, a capture, a surrender, a lost sector (with the mine's lost income, or the SAM
  site), an invasion, and the enemy's offer. The sector flashes red on the map, as does the mine of a head miner who warns.
- **The pre-battle panel** grows out of the battle's sector with stock's sound, its sector blinks, E and R press its buttons,
  Page Up and Page Down scroll the lists, the buttons have their help text, and the orange arrows show the ways back while
  the mouse is on Retreat. Stock's box about bloodcats comes before it. The Autoresolve button has its place and its key A.

Boxes are not in the save. After a restart of the server nothing old opens, and a merc who was about to leave stays until
stock lets them go again.

Tests: `coop_map_boxes` (the pages, bytes that are none, and what the client remembers), `native_coop_map_boxes` (both
players answer the update box in the same moment, a box that stands when a player comes back, who is asked about the gear and
in which words, Rehire, a click on a button that has changed since, nobody leaves while a battle waits) and
`native_coop_map_boxes_dismiss` (the real departure behind an answer, and what firing somebody too soon costs). The test
client answers the boxes by itself, so that the other probes go on: OK, the gear stays, time stays stopped. `MAP_BOXES`
tells what stands there, and `MAP_BOXES HOLD` leaves the boxes to the probe. Not run on the installed game yet.

## Stacks, piles, attachments and the robot

Four orders single player gives with the mouse and co-op did not have. In each the server looks again with stock's own
rules, moves the objects with stock's own functions, and refuses with a reason the player reads.

**A stack.** A click on a pocket takes one thing of a stack, Shift+click the whole stack, as in stock. The swap, transfer,
pass, drop, give and attach orders now say how many, and which object of the stack. `count` 0 is the old order for the whole
pocket and keeps its old journal record; anything else becomes `AuthoritativeMoveStackCommand` (tag 84). What does not fit
stays in the pocket it came from. Another item in the way goes to a free pocket: stock's cursor would hold it, and the server
has no cursor. Without a free pocket the order is refused. Two single things of a kind of which a pocket holds one change
places, and so does a worn vest or pack with another of its kind. Money joins money, also when every pocket is full. A
teammate without room is told in stock's words, "No room to pass ... to ...". The pockets show how many are in them, and what is left while the player holds some. A right-click on a pocket opens
stock's stack popup; there every object can be taken, and one can be put back.

**A pile.** A click on a pile opens stock's pickup menu (`Interface Items.cpp`, `InitItemPickupMenu`) with pictures, names,
numbers, a page of six lines, All, OK and Cancel. OK sends one order, `PickupPile` (kind 34, tag 85), with a bit for every
chosen thing. It costs the points of one pickup, as in stock, and what finds no place stays where it lies. The list
belongs to the inventory revision the player saw; when the pile changes the choice is dropped and the player chooses again.
A teammate's shot stops every order for a moment: the menu stays, and only its OK waits.
A single thing is taken at once, without a menu.

**An attachment.** The first way to take one off was `DetachItem` (kind 35, tag 86). The server still takes that order; the
client now sends what a player does in stock's own item box (below).

**The robot.** With ammunition held, a click on Madlab's robot loads it: `ReloadRobot` (kind 36, tag 87). A merc farther away
walks beside it first, when the points do for the walk and the loading together: the server answers with an ordinary move to
stock's tile, the magazine stays in its pocket, and the client sends the order once more when the merc stands there
(`RobotWalk`). One magazine leaves the stack, and the old one comes back to the merc. Stock's own animation end gives the
robot the whole stack and keeps it on the cursor as well; that is not copied, and nor is the animation: the merc loads at once.
Nor is the pocket of the robot in which stock puts an old magazine of another size and kind: no player could take it out
again, so the merc gets that one too. The wrong calibre, a full gun, a robot nobody can get to and anything that is neither
ammunition nor a part for the robot are told in stock's words.

The owner's inventory record is version 2: for every pocket with a stack or attachments it now has the condition of each
object and the list of what is attached, in order. New receipt reasons: `NoRoom` (27) and `WrongAmmunition` (28). Reading an
attachment's price for something stock does not list as attachable gave an uninitialised number; it is stock's default now.

Not done: magazines put into an ammunition box, and holding the item that a whole-stack swap displaced.

Tests: `authoritative_inventory_transfer` (split, merge, displace, pass, detach), `authoritative_ground_pickup` (pile, part
of a stack on the ground, magazines, the robot), `dedicated_coop_tactical_host`, `full_engine_coop_tactical_server`,
`coop_tactical_authority`, `coop_inventory_protocol`, `simulation_command_world_object_model` and the client's controller and
inventory tests. The installed probes `containers` and `gear` were adapted to the menu and to Shift, and not yet run.

## Every assignment of stock's menu

The menu on the assignment column has all of stock's lines and boxes now: training others and being trained, the workers,
diagnosis, treatment and burial (in a campaign with diseases), repairing a vehicle, the SAM site, the robot or items, the
snitch, the radio, the spies, moving items, fortifying, administration, exploring, and the work and prices of each facility.
The server works out every line of every merc with
stock's own checks and writes it into the chapter `Assignments` of the shared book (`Multiplayer/CoopAssignments.h`): which
line is green, yellow or grey, and what it opens or orders. The client draws them in stock's boxes and sends one order back;
the server checks it again and carries it out as stock's menu does (`Ja2/DedicatedCoopAssignments.cpp`,
`Ja2/CoopClientAssignments.cpp`, the chain of boxes in `Ja2/CoopClientAssignMenu.h`).

- **Questions before an order.** The price of a facility, its debt, and surgery with or without a blood bag come up as stock's
  boxes for the player who gave the order. The YES names the sum it agrees to: another sum by then is asked again.
- **Questions that come later.** Where the prisoners go, and whether to train more militia, stand for both players and the
  first answer counts. They hold nothing up. Prisoners wait in the first prison meanwhile; trainers go back to the same work.
- **In a won sector** the same menu works on whoever stands there. The other player's mercs stay theirs, except those who are
  at work already: nobody commands them, and any player may send them elsewhere. The map opened over the sector has the menu
  for the mercs elsewhere too, also during a battle; whoever stands in that battle has none. Militia are trained again from a
  won sector, there or elsewhere; in a battle, and while auto-bandage runs, that question waits.
- The menus of all mercs are kept up to date a few at a time, so a page is at most some seconds old; after an order the
  sector's menus follow at once.

The Vehicle line stays grey: co-op has no vehicles. As in stock, the spy's box works on somebody who is in hiding already.

Tests: `coop_book` (pages and orders), `full_engine_coop_client_campaign_action_input` (the chain of boxes),
`native_coop_assignments` (lines against stock's rules, prices and debts, both questions, a stranger's order, a won sector and
one that is not won). The installed probe `assign_menu` clicks through the boxes on the map; it has not been run with this
menu yet, and nobody has tried the menu in a sector on the installed game.

## Who says what: faces, words and voices

Every line somebody says on the server reaches both players, in the chapter `Speech` (`Multiplayer/CoopSpeech.h`): who, the
words, the voice files, the face with its eyes and mouth, and the bars. The client plays each line once with stock's face box
in the corner, stock's text box, the lips, the blinking, and the boxes over people who have no face
(`Ja2/CoopClientSpeech.cpp`). Skyrider, a mine's foreman and the talk panel's person have their own places, as in stock.
`Tactical/SpokenLineObserver.h` is the one hook in stock's code.

- The server never waits for a client: a line lasts as long as its voice file says there, a minute at most, and a player who
  clicks it away ends it for themselves. It stops for everybody once every player has done so.
- Who joins or comes back hears nothing old.
- **Talking asks for stock's line of sight**, and the refusal is in stock's words. Over a radio nobody has to walk.
- **The Talk button's cursor on one of the team** makes them say what they think, as in stock. While two lines wait to be
  said the order is refused: everybody hears them, and clicking on would talk over the others.
- **The Mute button** beside it works. The merc keeps quiet for both players, and stock's line says so.
- "Surrender?" follows the enemy's sentence in stock's words.

Tests: `coop_speech` (the pages, a voice's name, what each player hears once, cut lines), `native_coop_speech` (stock's lines
into the book, bars, boxes, muting, talking to strangers, militia and teammates). Not heard on the installed game yet.

## Songs, sounds, fades and loading pictures

The chapter Atmosphere of the shared book (`Multiplayer/CoopAtmosphere.h`) has two pages. The first says which song stock
would play now, the loaded sector, its weather and a counter of its lightning; the second says for every merc of the team
which voice it has (a merc the players made speaks with the voice they chose) and whether it is in low spirits. The client
does the rest with stock's functions and its own clock (`Ja2/CoopClientAtmosphere.cpp`, its rules in
`CoopClientAtmospherePolicy.h`): stock's title picture while there is no campaign, the zoom into the map, the loading
picture with its bar and hint, the fades, the songs, the steady and the random sounds of the place, rain and thunder, the
buttons, the gong of a new turn, and the mercs' "OK" and "attention". The home-made pages the client had for this are gone.

The dedicated server says no "attention" itself: it selects a merc only because the turns need one, and each player hears
the one they selected. Not there yet: the light of a flash of lightning, and stock's extra waiting time on the loading
picture for reading the hint.

Test: `coop_atmosphere`, and the songs in `platform_legacy`.

### People, rings, the way there and the mouse in a battle

What stands around people and under the mouse is stock's own drawing now, on the client's stand-ins: names, bars, role
pictures and squads, the rings, the footprints of the way there, the marks on the tile, and every cursor of the battlefield
with its number. The client asks the server one question at a time about the tile or person under the mouse
(`CoopTacticalPreviewKind::Pointer` beside the move, the shot and first aid); the price comes back in the preview, and the
way there with what is in it in the book's chapter `BattleView`. The same chapter tells what the snapshot leaves out of
people: assignment, disguise, drink, gear a body shows, roles, and which merc sees whom.

The rules are in `CoopClientBattleCursor.h` (which cursor, which mark, where the number stands, what a right-click on a
locked shot does) and read by `coop_battle_view_tests`; `CoopClientBattleView.cpp` puts the marks into the world for one
picture and takes them out again. While a question is asked again, or its answer is slow, the last answer to that same
question stands; stock's hourglass shows only for a price nobody has yet.

The server answers about what the side sees and nothing else. A price would tell how far away somebody is: an aimed shot
or a locked blow at an enemy who was lost, a blow at a tile where nobody visible stands and a hand over a tile without
visible items get no number (`PreviewAimedFirearmAttack`, `PreviewMeleeAttack`, `AnswerDedicatedCoopPointer`).

Not done: a passenger's name shows the squad instead of the vehicle, the marks of a move for the whole squad, exchanging
places, and the mouse picks people by the box of their picture instead of its pixels.

Tests: `coop_battle_view`, `native_coop_battle_view`, `native_coop_move_preflight`, `full_engine_coop_client_cursor_policy`.

## Autoresolve and placement

**Autoresolve.** The button of the pre-battle panel works where stock's works, for either player, and opens stock's window
for both. The server runs stock's own `Auto Resolve.cpp` without a screen, one step per frame at stock's pace
(`IsPacedBattleActive`); the clients draw the cells, faces, bars, hits, buttons and the end panel from the pages in
`Multiplayer/CoopAutoResolve.h` and never call `ProcessBattleFrame`. Results, kills, loot, morale, the militia's
promotions and the loss of the sector are stock's.

- Pause, play, fast and finish are for either player. Retreat and surrender concern only one's own mercs: "Retreat All" takes
  everybody of the player who presses it, and a click on a face takes that merc. The robot goes with who controls it.
- The enemy's offer of surrender is shown to both; the battle waits for an answer, and after two minutes it is No.
- Who retreats while the others win keeps the sector with them, as in stock. Only when nobody of ours is left does
  everybody walk away.
- A battle that neither side can win pauses after six hours of its time, so that the players can call their mercs back.
- The song of the enemy starts with the pre-battle panel, as in stock, and the victory or the defeat follows the server's
  music as everywhere (`CoopClientAtmosphere`).
- Done and Bandage are for either player. A battle of the militia alone opens the window too if somebody is there to see
  it; otherwise it is settled at once with the notice there was before.
- With nobody connected the battle stands still. The mercs of a player who has been gone for 45 seconds obey the others.
- No save is made while the window is open, as in stock. A server that is told to stop then fights the battle to its end at
  once and saves after it. One that is killed starts again from its last save, before the battle.
- Beside this window and the placement screen the server takes only the chat, the players' names, the shared options and the
  answer to a question about an older save that was open already (`DedicatedCoopOrderGoesWith`). When everybody agreed to
  that save, the battle ends unsaved with everything else. The options, the saves and the help close when a window opens;
  the chat and the question lie over it, and the battle is heard behind them.

**Placement.** Go to Sector opens stock's placement screen when the battle has one: the overhead map with its hatched edge,
and the panel with the faces. Every player places their own mercs. The clients draw it from their own map files; the server
keeps the places and checks each click against the edge the merc comes from (`Multiplayer/CoopPlacement.h`), and gives the
nearest free entry point of the map file, as stock does. Everybody presses Done; two minutes after the first Done the battle
begins without the others, whose mercs are spread. The time starts again when nobody is connected. A player who reconnects
finds the screen as it was. The sector is only loaded when the screen closes, so nothing of it is in a save: a server that
stops then starts again at the pre-battle panel.

- The request `EnterArrivalSpread` still enters at once with everybody spread; only the panel's button opens the screen.
- Not placed by hand: mercs who land by helicopter. If the map file cannot be read, everybody is spread.

**Different from stock.** When the squad walks out of a sector and militia stay behind, stock ends that battle in the
autoresolve window. In co-op they fight on in the loaded sector (see "A squad can walk out of a battle").

Not seen on the installed game yet: both windows were built and tested without it.

Tests: `coop_auto_resolve`, `native_coop_auto_resolve` (whole battles through the orders and pages, also with
`--retreat`, `--surrender`, `--one-surrenders`, `--militia` and `--server-stops`), `coop_placement`,
`native_coop_arrival` (`--battle` and `--deployment` place the mercs before they enter).

## Stock's item box, stack popup, money box and key ring (2026-12-26)

A right-click in a merc's inventory opens stock's own box over the panel: the picture, all three tabs with their tooltips,
the places for attachments, the ammunition button, the contents of a vest or a pack, and stock's menu on the picture.
Stacks open stock's popup, and k the key ring. The money of a merc and of the account is stock's box, too. The money box and
the stack popup the client had made by hand are gone.

**Stock draws, and nothing changes here.** The box works on a private copy of the item as the server last told it. Every
callback in `Interface Items.cpp` that would change something asks `Tactical/ItemBoxHost.h` first; with a host bound the
click comes out as a wish (`Ja2/CoopClientItemBox.h`): an order for the server, or something the screen does itself, such as
lifting one thing of a stack. When the next record comes the box shows it on the same tab. It closes when the item is gone
or has become another one that this player did not ask for. Without a host nothing in single player is different.

**One order for everything.** `ItemBoxOrder` (`Engine/Adapters/JA2/ItemBoxOrder.h`, twelve bytes) says what the player did
and what they saw: attach to a chosen place, take off, the ammunition button, a line of the menu, split a crate, arm,
disarm, set off, a grenade on impact or delayed, keys off and on, and stock's question whether two things shall become one.
In a battle it travels as intent kind 70 and as journal tag 110, with the inventory revision the player saw. The server
looks again, and `Tactical/ItemBoxActions.cpp` does it with stock's functions and stock's points. What stock would hang on
its cursor goes to a free pocket or hand, from where the client shows it held; without a free place it lies on the ground.
What a click could still cost by surprise is asked first, in stock's words: an attachment that never comes off, a merge, a
whole stack to change, the timer or frequency of a bomb. New receipt reasons: `ItemDoesNotFit` (70), `ItemNotInBattle` (71).

**For other screens.** The map's inventory and the shop open the same box: they give the item's record or a way to find it,
the place on the screen, and whether anything may be changed; the header lists what to call in a frame.
`DoItemBoxOrderOnMap` does the same orders for a merc who is on no battle map; there a bomb that goes off hurts the merc and
their things, as in stock.

**Different from single player.** An item that hangs on the cursor is still in its pocket until the server says otherwise.
Stock tells once in a campaign how attaching works; the client does not. A gun fitted onto another gun cannot be changed
from its own box: stock loses what is in it. Stock's own faults found on the way are fixed for single player as well: a box
that closed itself was asked for its merc once more (a crash), and a merge of two equal magazines or money took a random
number of points.

**In hand.** Shift with O, P, L, Y and T changes the scope, the stock, the light, the laser and the thing itself, for what the
merc has in hand, as in stock.

Tests: `native_coop_item_box_640`, `_1024` and `_1280` (stock's real boxes over the hosted panel: every class of item on all
tabs, every click and question with both answers, an item that changes while its box is open, another screen),
`authoritative_item_box` (the server: every order done once, late or wrong orders do nothing, nothing lost),
`coop_tactical_authority`, `dedicated_coop_tactical_host`, `simulation_command_world_object_model` and the client's controller
test. The installed probes `attach`, `containers --mode money` and `unload` were adapted and not yet run.

## The character panel, several mercs and the levels of the map

**The panel.** The place at the left of the strategic map held the client's own text lines. It now has stock's character
panel: portrait and names, the ten stats with their bars and the arrows of what improved, life, energy, morale and health,
the item in the hand, assignment, contract, salary, deposit, insurance, how a merc arrived and when they are due. Stock's
own code draws it (`RenderCharacterInfoBackground`, `DrawFace`, `HandleCharBarRender` in `Strategic/mapscreen.cpp`, opened in
`Strategic/MapCharacterHost.h`). `Ja2/CoopClientMapPeople.*` puts copies of the team's soldiers into the client's empty
campaign for it, out of the merc records and the page `Multiplayer/CoopMapCharacter.h` (chapter `MapCharacter`: contract, pay,
insurance, arrival and what the merc's owner may do), and takes them away again before a sector's own soldiers come. What
stood in the text lines goes to the message list, once each (`CoopClientMapNotes.h`), or is said by stock's boxes. Only
when the panel's pictures are missing do the text lines come back.

**Several mercs.** Ctrl and a click on a name adds somebody or takes them out, Shift and a click selects everybody up to that
row, a right click with Shift everybody alike, and 1 to 0 the squads (Shift: 11 to 20). An assignment, sleep, a squad, a
place in a vehicle or a contract then goes to the server as one order (`Multiplayer/CoopMapCharacter.h`, order
`CoopMapGroupOrder`). The server asks stock's rules for each merc: whoever can, does it, and one box says who could not, as
stock's multi-select does. Only one's own mercs can be among several. A contract asks for the sum first; Dismiss, the
insurance and the gear are for one merc. Stock has no selecting by dragging, so co-op has none.

**Below the ground.** Insert and Delete, or the four places beside the filter buttons, show the levels: stock's picture of
the level, black where nobody has been, the squads there, the items with the Items filter on, and the sector box with the
two lines stock has there. The server sends the sectors as page 1 of the chapter Country (`Multiplayer/CoopUnderground.h`),
and only those the team has been in: stock's client process would know the whole list. Stock's odd rule for Airspace is
kept: going down with it on presses the button once more. Nobody plans a way below the ground, as in stock.

**Weather, Intel and Disease.** The last three buttons under the map, and D, R and Q, show stock's other maps: the weather of
every sector, what the open quests and bought news say of places (the marks, the words, and a line in the sector's box), and
the sickness the team found. Stock's own code makes them on the server (`GetMapColourForWeather`, `GetMapColourForDisease`,
`DetermineMapIntelData`), which sends them every five seconds while the map is open as page 2 of the chapter Country
(`Multiplayer/CoopMapColours.h`). As in stock the Weather button is there only when the campaign has rain, snow or sandstorms,
and Disease only with the strategic disease on; each says once what it shows. A page has room for about thirty
sectors with long texts; what comes after them is left out.

**Under the map** stand the name of the selected sector and its radar picture, once the team has been there. Income and
expenses stay empty: the server does not send them.

### Every key and click of stock's map screen

"Yes" works as in single player. The names are the parts of the full-UI plan that own what is missing.

| Stock | In co-op |
|---|---|
| Esc: closes what is open, then the selection of several, then leaves for the sector | Yes. For one second after a box has closed, Esc leaves nothing |
| Pause; Space, + = and -, _ | Yes, for the player with the time controls. For the other one a box says who has them |
| Left, Right, Page Up, Page Down; the wheel on the list and the panel | Yes: the merc before and after, the first and the last |
| Up, Down, Home, End, Shift+Page Up, Shift+Page Down; the wheel, arrows and bar of the message list | Yes |
| Insert, Delete; the four levels | Yes. Ctrl+Delete, everything in the sector inventory, belongs to map-inventory |
| F1 to F6; the six buttons over the list | Yes, again for the other way round. Alt+F1 sorts by number |
| 1 to 0, Shift+1 to 0 | Yes: the squads 1 to 20, one's own mercs of them |
| Alt+A; C; a click on assignment, sleep, contract | Yes, for several mercs too. C is for the merc in the panel alone |
| A, I, M, T, W, Z; the six filter buttons | Yes |
| V; O; H; Y | Yes: the campaign's settings, options, help, chat |
| Ctrl+S, Ctrl+L, Alt+S, Alt+L; Alt+X | Yes. Loading asks everybody first |
| E, R, A, Page Up, Page Down, Esc over the pre-battle panel | Yes |
| Backspace; a click on the face | Yes: ends what is being said |
| L; the Laptop button | The button opens the A.I.M. list. The whole laptop is stock-laptop |
| Enter, `; a click on the hand; a right click on the face | Ready (`BindCoopClientMapInventory`), waiting for map-inventory, which has the panel they open |
| U, K, S, comma, full stop, < > / ? and the \\ key; Ctrl+Tab | map-inventory: the sector inventory, the key ring and the item box |
| Shift+E, H, K, N, W, D and Ctrl+Shift+S | map-inventory: drop, swap hands, sling, goggles, drop all, delete, sell |
| D, Q, R; the Disease, Intel and Weather buttons | Yes. Weather and Disease only when the campaign has them, as in stock |
| F7 to F12, ', F, G, and the cheats with Ctrl or Alt (A, T, W, Z) | No: they are test keys, and G is for the old multiplayer |
| Left click on the map: selects a sector; again: who goes, and the way | Yes |
| Left click with Items on | map-inventory: the sector's items |
| Left click with Militia on, right click with it on a town | The right click opens the militia box. Sending militia about is not done |
| Left click in airspace: the landing zone | Yes. On the helicopter: vehicles |
| Right click on the map: ends or shortens a way, or the sector box | Yes. The box's Inventory button is map-inventory's |
| The list: name, assignment, location, destination, contract, sleep, with left, right, Ctrl and Shift | Yes |
| The panel: contract button, the arrows from merc to merc, the bars' help text | Yes |
| The clock and the time arrows; Tactical, Options | Yes. Co-op's own: a right click on the clock offers the time controls to the other player |
| Trash can, weight, camouflage | map-inventory: they are on the panel with the pockets |
| All help texts | Yes |

**Different from stock.**

- Only one's own mercs can be selected together and ordered. The other player's are shown.
- A right click on the destination with several selected in different sectors ends the ways of the squads in the clicked
  merc's sector, not of all.
- Somebody who trains and somebody who learns are "alike" for Shift and a right click even when their stats differ.
- The points of work over the face of a doctor, mechanic or pupil are worked out with the client's own `Ja2_Options.ini`.

Tests: `coop_map_character` (the page, the order, the keys, the notes), `native_coop_map_character_orders` (the server's
answer for each merc of a group), `native_coop_map_character_640`, `_1024` and `_1280` (stock draws twelve mercs, the client
draws them from the server's pages, and no dot differs: healthy, wounded, asleep, on the road, on the way from the airport,
dead, repairing, the robot, a car, a passenger, a trainee, a captive; then the three levels below the ground the same way),
`coop_client_map_knowledge` and `native_campaign_knowledge` (the pages of the levels and of the other maps), and `MapTeamSeveral`
and `MapFilters` in `full_engine_coop_client_campaign_action_input`. Not seen on the installed game yet.

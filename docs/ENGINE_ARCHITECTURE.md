# Engine and modding framework architecture

## End state

The project should be usable as a campaign-agnostic tactical game engine. Jagged
Alliance 2, Unfinished Business, the 1.13 ruleset, editor tools, and third-party
mods should be packages above that engine rather than identities compiled into
it.

The intended dependency direction is:

```text
Applications          game executable, editor, dedicated/headless tools
    ↓
Campaign packages     JA2, UB, maps, quests, dialogue, campaign bootstrap
    ↓
Rules packages        1.13 combat, inventory, traits, AI policies
    ↓
Engine services       simulation, entities, persistence, resources, states
    ↓
Engine/Core           dependency-free primitives and public contracts
    ↓
Platform adapters     SDL3 video/audio/input/network, filesystem, clocks
```

Dependencies may point downward or into an interface owned by a lower layer.
They must not point upward. Platform adapters implement engine-owned interfaces;
the engine must not contain SDL types in its public domain model.

## Current migration seams

- `Engine/Core` is a compiled, independently link-tested library containing
  platform- and campaign-independent primitives. CTest rejects project-header
  dependencies in this directory, and `engine_core_tests` links without SDL,
  SGP, JA2 globals, or campaign code so accidental upward dependencies fail at
  the engine boundary rather than hiding in the game executable.
- `GameContext` is the composition root. It binds application adapters to the
  engine runtime and retires duplicate global owners service by service without
  changing unrelated save layouts en masse.
- `GameCapabilities` moves JA2/UB/editor decisions from preprocessing toward
  startup-selected runtime policy.
- Runtime language identity now has one typed, data-free catalog for all eight
  supported languages. It owns stable configuration codes, resource prefixes,
  legacy archive metadata, localization suffixes, and language-specific layout
  policy; Lua-visible enum values remain unchanged. Language-neutral i18n
  support objects compile once, while the compatibility archives still own one
  preprocessor-selected legacy text body. The remaining 457 base definitions,
  35 JA25 definitions, and compatibility globals are explicitly staged in
  [Runtime i18n architecture](RUNTIME_I18N_ARCHITECTURE.md); `g_lang` must stay
  immutable until that text ABI is behind validated runtime packs.
  The first text migration slice now commits a canonical 492-symbol ABI schema
  and validates all eight catalogs across JA2/JA2UB and release/debug without a
  build. Duplicate declarations and functions are normalized separately,
  array/mutability shapes are explicit, and 41 existing foreign
  compatibility gaps are exact ratcheted debt. English fallback is permitted
  only for future keys explicitly marked optional; the current linker and
  immutable `g_lang` perform no fallback or runtime selection.
  The second slice retires all 58 catalog campaign/build guards. Thirteen typed
  keys classify 98 conditioned entries and 196 exact literal alternatives
  across the six affected tables; twelve keys occur in every language, while
  the historically guarded file-sender key occurs only in Dutch and French.
  Each schema-owned entry contains both values while one quarantined
  compatibility publisher preserves the four legacy application/build
  quadrants.
  The third slice introduces an immutable, validated `TextCatalog` and
  lifetime-stable `TextPack`. Five one-entry Laptop title tables and all 40
  translations leave the global ABI; nine render sites and their five exporter
  sections consume typed keys from the same pack. Every current key is required,
  English fallback remains prospective and schema-controlled, and the compiled
  accessor still follows immutable `g_lang` without changing startup, archives,
  mutable buffers, voice, or hot-reload policy.
  The next smallest complete domain moves the one-entry AIM Links title: eight
  unguarded literals, its sole render site, and its in-place exporter section.
  The page no longer depends on `Text.h`; the same validated storage and
  no-fallback contract now cover 48 literals and six exporter mappings without
  changing `g_lang`, startup selection, or archive layout.
  The third complete domain moves the Help-screen exit fast-help label: eight
  exact unguarded literals, its sole consumer, and its in-place `HelpScreen`
  exporter section. `HelpScreen.cpp` loses its complete direct `Text.h`
  dependency while the EDT-backed Help-screen body-text system remains out of
  scope. The required append-only key preserves earlier ordinals; the catalog
  now covers 56 literals and seven exporter mappings with the same immutable
  `g_lang`, no-fallback, ownership, and lifetime contract.
  The fourth complete domain moves the one-entry game-clock day label: eight
  exact unguarded literals, all three formatting consumers, and the in-place
  `GameClock` exporter section. `Game Events.cpp` loses its complete direct
  `Text.h` dependency, and the required append-only key preserves the seven
  earlier ordinals. The catalog now covers 64 literals and eight exporter
  mappings while startup selection, archives, mutable buffers, and `g_lang`
  remain unchanged.
  The fifth complete domain moves five indexed game-time tables with 15 entries
  per language behind a typed bounds-and-export schema. All 120 exact table
  translations and every live consumer now share immutable pack storage;
  `Game Clock.cpp` drops its final `Text.h` dependency. Historical XML names,
  order, and ranges remain exact, including misspelled `TimeStings` exporting
  only one of its four runtime entries, and Italian `Giorno` stays distinct
  from scalar `GameClockDay` value `Gg`. The catalog now covers 184 literals and
  13 exporter mappings without changing startup selection or archive layout.
  The sixth complete domain moves the 20-entry AIM Sort table in full: 160 exact
  translations, all seven bounded consumer reads, and all 20 entries in its
  in-place exporter section. A local scoped index model preserves the legacy
  entry order, `AimSort.cpp` drops its complete `Text.h` dependency, and the
  Chinese sort prefix retains its trailing ASCII space. The append-only table
  descriptor leaves earlier ordinals and ranges intact; the catalog now covers
  344 literals and 14 exporter mappings without changing startup selection,
  `g_lang`, mutable globals, or archive layout.
  The seventh complete domain moves the 85-entry exporter-only cohort: fourteen
  legacy tables, 680 exact native translations, and their in-place exporter
  sections append as required typed tables. The old 14 declarations and 112
  definitions are gone, all 32 ordered output hashes remain identical, and
  zero exporter-only legacy tables remain. The catalog now covers 1,024
  literals and 28 exporter mappings; the ABI contains 457 base plus 35 JA25
  symbols, with 466 mutable pointer-slot tables and 26 fixed writable buffers.
  The exporter prerequisite now commits a source-only ordered manifest for all
  238 `GameStrings` sections: 210 selected legacy mappings and 28 pack
  mappings. It pins each range and storage shape, 17 exported foreign-catalog
  compatibility pairs, and the closure of the exporter-only inventory. Its
  fail-closed raw catalog-source gate covers all 210 legacy sections across
  eight languages and four quadrants: 6,720 comparisons, with zero unsafe
  sections, language pairs, quadrant failures, or potential OOB reads. The 19
  earlier foreign repairs plus 104 assignment, trap, and terrain inserts occupy
  their canonical semantic ordinals, with exact nonempty goldens and alignment
  anchors; Italian GIO is aligned at 69 entries and no longer needs conditional
  index overrides. Live provider enums/macros own all 77 symbolic limits, while
  83,040 selected pointer entries are restricted to direct wide literals or 328
  validated conditional selectors. It also proves startup export precedes
  string import and later external-text loading. A dedicated language-variant
  adapter now owns the exact 238-call order and links the selected globals; the
  eight textual language-body includes are gone. An injected sink copies each
  borrowed view immediately into the VFS property writer, preserves empty-value
  suppression and absolute indices across all storage shapes, and retains the
  two property writes plus six EDT exporters. All 32 ordered UTF-8 payload
  snapshots are pinned, and the same language-target definition selects the
  globals, immutable `g_lang`, and compiled `TextPack`. A focused linked-English
  sanitizer test exercises ownership and later/manual mutable-global snapshots.
- `ContentRegistry` validates package identity, required engine API version,
  ordered requirements, optional requirements, conflicts, and weak ordering
  relationships. Relationships may target packages that have not been
  discovered yet, so registration order never determines validity.
- `PackageRegistry` owns package validation, dependency planning, and activation
  policy while package objects remain application-owned. Its iterative planner
  produces a stable topological activation delta: requirement declaration order
  and requested-root order both run from lower to higher overlay priority, and
  shared diamond dependencies activate once. The whole multi-root graph is
  checked before callbacks run. Activation is transactional; a callback, asset
  mount, or exception failure reverses only packages newly activated by that
  request and preserves the pre-existing active set. Batch activation of an
  already-active closure is therefore an idempotent success with an empty
  result delta, while the legacy single-package call reports `AlreadyActive`.
  Optional dependencies join the closure only when registered. Declared
  conflicts are symmetric, and weak `loadAfter` edges constrain packages that
  are already in the closure without selecting new ones. Strong and weak cycles
  fail before activation. Only one campaign may be active, whereas rules,
  extensions, and tools can be composed around it.
- `PackageCatalogSnapshot` is the value-only inspection boundary for launchers,
  editors, diagnostics, and headless hosts. It reports packages in deterministic
  host-discovery order, dependency consumers, activation priority, asset state,
  the active campaign, and bootstrap progress without exposing mutable registry
  storage or application-owned package pointers. Snapshots remain valid when a
  later lifecycle operation changes the registry.
- Hosts may additionally bind a `PackageEventSink` to receive deterministic,
  value-only registration, activation, bootstrap, rollback, shutdown, and
  teardown events. Event delivery follows lifecycle callback order. Sink
  exceptions are logged and isolated from package state, making observation
  safe for launchers, live diagnostics, and headless test recorders.
- Active packages protect their direct mandatory and present optional
  requirements from removal, which in turn protects the complete active closure.
  Dependencies are not automatically pruned when a consumer is removed; the
  host chooses explicit teardown order.
  Package activation returning false must leave that package inactive and
  holding no lifecycle resources.
- Mandatory and optional requirements express package identity plus an optional
  exact version. Versions are opaque, case-sensitive strings rather than SemVer
  ranges. Conflict and ordering relationships express identity only.
- `RulesContentBootstrapHost` and `CampaignRuntimeBootstrapHost` are separate
  narrow application ports for the process-lifetime work not yet represented
  as data. There is no shared gameplay-runtime object or cross-package C++
  lifecycle: each package owns its one-shot admission and the engine package
  transaction owns rollback. The compiled `ja2.1.13@1.13` rules package owns
  legacy table and text loading during `LoadContent` and contributes
  `rules.ja2-1.13`. Every built-in or v4 data campaign has that exact package as
  a mandatory dependency. Campaigns own their identity, assets, declared
  content, and grid/Lua startup during `StartRuntime`.
  `LegacyCampaignPackage` is a registered fallback rather than a pre-activated
  singleton. A Data Package v4 `campaign` is its peer and drives the same
  application bootstrap port.
  `CAMPAIGN_FAMILY` and a host capability reject a JA2/UB mismatch before any
  rules or campaign bootstrap callback runs.
- `PackageHost` is the optional, data-only discovery adapter around that
  bridge. [Data Packages](DATA_PACKAGES.md) validate manifests and dependency
  graphs at startup, then mount legacy-format assets in resolved overlay order.
  A package is an activation, ownership, and mount unit, not a replacement
  game-data format. Existing `Data-*` layouts, VFS profiles, archives, XML,
  maps, artwork, audio, dialogue, and Lua remain authoritative and require no
  conversion; package metadata only selects and layers them.
  An extension-only selection automatically includes the built-in campaign;
  a selected v4 campaign replaces it. Both resolve through the registered
  `ja2.1.13` rules package. With no package configuration discovery remains a
  no-op and startup selects the registered rules → built-in campaign graph.
  There is still no native-code loading or runtime rescan/hot-unload.
- Package-host startup is transactional across discovery registration, engine
  activation, and legacy VFS mounting. Resolution, preflight, activation, or
  mount failure reverses named VFS profiles, newly activated packages, and all
  registrations introduced by that attempt. Rollback continues after an
  individual teardown error and reports every incomplete step to the host.
  Every external mount attempt is unwound, including one that throws or
  reports failure after acquiring partial VFS state; unmount adapters are
  therefore idempotent for already-absent package IDs.
- Package bootstrap advances through ordered configure, content-load, and
  runtime-start phases. A failed phase rolls back in reverse package order;
  shutdown unwinds completed phases in reverse before legacy engine teardown.
  The detailed engine result retains the original local callback exception
  after rollback, so the application can surface established loading
  diagnostics without a package-specific exception mailbox.
- `LogSink` gives engine and package code a structured, captureable logging
  contract. The application binds an SDL sink; tests use an in-memory sink,
  and `Engine/Core` never depends on SDL or the legacy debug manager.
- `EngineServices` is the non-owning service table assembled by `GameContext`.
  Packages receive engine contracts for time, randomness, byte storage, and
  logging, input, audio, and frame presentation while the application retains
  ownership of SDL/VFS/legacy adapters. Headless and replay hosts can inject
  deterministic memory input, capture audio requests, and record frame
  presentation without devices.
- `Engine/Adapters/Legacy` contains the production compatibility implementations
  of engine-owned service contracts. They are compiled once into an explicit
  adapter object target and embedded in each SGP application archive. This
  keeps SDL/VFS/sound/video dependencies below the application composition
  root while making the remaining upward legacy calls visible and replaceable.
  Existing `RefreshScreen` and `PresentNow` callers now enter a bindable
  `FramePresenter` gateway, preserving paced versus immediate behavior while
  allowing headless hosts to capture forced legacy presentations. Nested
  gateway calls are suppressed and presenter exceptions cannot unwind through
  old UI code. Legacy dirty rectangles likewise enter `FrameInvalidator`,
  preserving clipping, union, full-redraw, and change-marker behavior while
  making damage captureable without a renderer. `RenderSurfaceAccess` is the
  lower pixel-storage seam: surface roles, descriptions, and mapped bytes are
  engine values, while the established numeric SGP handles remain compatibility
  adapters. `RenderCommandSink` is the higher-level draw seam; live rectangle
  fills and numeric surface copies cross it alongside numeric surface
  stretching, rectangular shading, typed depth fills, managed video-object
  draws, basic depth-tested image draws, and outline-aware image effects. The
  tactical Z-buffer is exposed as the standard `DepthBuffer` role with
  `Depth16` storage. Full-world redraws clear it through
  `RenderDepthFillCommand`, so they no longer lock an unrelated colour surface
  merely to rediscover the row pitch. Depth remains physically compatible with
  the established padded SGP allocation and is not accepted by colour fill,
  copy, stretch, or shade commands.
  `RenderImageDrawCommand` carries an opaque stable image identity, frame,
  destination, anchor, explicit clipping region, and composite mode. Numeric
  `BltVideoObjectFromIndex` calls and direct `BltVideoObject` calls whose object
  belongs to the stable manager therefore traverse the same bindable service
  used by packages and headless recorders. Its source-transparent mode samples
  palette colour, while shadow and intensity modes transform destination pixels
  under the visible source mask. `ClearDestination` writes transparent black
  through that mask using the destination's actual pixel width, which replaces
  the tactical renderer's last hard-coded 16-bit colour stride.
  `PaletteWithShadowMarker` additionally names
  an immutable host palette through `RenderPaletteId`; source index 254 shades
  the destination unless explicitly ignored, and an optional stable image
  identity supplies the parallel legacy alpha stream. Neither palette pointers
  nor backend pixel layout cross the engine boundary. `RenderImageOutlineCommand`
  separately models colour outlines, transparent outline markers, and
  body-shadow rendering without leaking ETRLE marker values or packed legacy
  colours through the engine API. `RenderImageDepthOutlineCommand` combines
  that outline vocabulary with separate colour and `Depth16` destinations,
  an explicit front comparison and depth-write policy, plus visible-only or
  checkerboard-when-obscured behavior. Visible-only outline markers can paint
  colour without mutating depth; the pixelated form retains the legacy rule
  that every front-facing pixel, including a marker, replaces depth.
  `RenderImageDepthDrawCommand` names colour and depth destinations separately
  and makes its effect, comparison, and preserve/replace-on-pass/replace-on-draw
  policy
  explicit. Palette effects can copy source colour, blend it with the
  destination at 50%, or sample it through an absolute-coordinate
  checkerboard; all retain their inclusive greater-or-equal test and update
  depth only for sampled passing pixels when requested. Shadow and intensity
  images are destination-transforming masks and retain their strict
  greater-than test. The obscured-sprite effect uses a strict front test,
  renders failed pixels through the stable checkerboard, and explicitly
  distinguishes replacing only front-facing depth from replacing every drawn
  pixel. The depth form of `PaletteWithShadowMarker` retains its inclusive
  comparison, optional preserve/replace-on-pass depth policy, marker shading,
  ignore behavior, and optional alpha image. Its obscured variant preserves
  depth, draws passing pixels with the same palette/marker/alpha rules, and
  samples failed non-marker pixels through the absolute-coordinate
  checkerboard. Marker shading remains strictly front-facing, including the
  historical no-shadow-at-equal-depth rule. Strip-depth effects additionally
  name a source-owned `depthProfileFrame`. That profile varies depth across
  successive vertical strips without exposing `ZStripInfo`: ordinary
  structures use strict or wall-inclusive comparison and replace passing
  depth, while obscured structures replace checkerboard samples too.
  Palette/marker strip effects retain their separate profile increment,
  optional alpha image, marker handling, and the historical alpha-obscured
  strict comparison versus the non-alpha inclusive comparison. Unsupported
  resource, profile, effect, comparison, and write combinations are rejected
  at the platform boundary.
  `RenderImageDepthVisibilityQuery` is the read-only depth counterpart. It
  names only a `Depth16` surface, stable image/frame, anchor, clip, and signed
  legacy depth, and returns `FullyOccluded`, `Visible`, or `Unsupported`.
  Keeping rejection distinct from occlusion lets external/headless hosts
  decline the read while pointer-built compatibility images fall back to the
  exact local query.
  The production sink resolves image identities and executes the established
  ETRLE/palette blitters, so asset formats, clipping, shade palettes, and
  physical pixels remain unchanged. Every successful `CreateVideoObject`
  allocation receives a non-pointer render identity above the legacy 32-bit
  manager range. Ordinary, shadow, intensity, outline, depth, palette-effect,
  and multi-Z draws use that identity whether or not the object was also
  inserted into the legacy manager; deletion retires it before releasing
  storage. Only manually assembled compatibility fixtures without a
  `CreateVideoObject` lifetime retain the exact pointer-backed fallback. Every
  generated 256-entry render palette likewise receives a non-pointer identity
  above that range. Registration is idempotent for a live palette pointer,
  identities are never reused, and each owning replacement/destructor retires
  the identity before freeing its borrowed immutable storage. Sequential
  compatibility manager handles are unchanged. Common tactical transparent-Z
  sprites, 50% blended, checkerboard-sampled, or
  checkerboard-when-obscured depth sprites, basic depth-tested
  shadow/intensity masks, regular or depth-tested item outlines, and ordinary
  or checkerboard-when-obscured palette-remapped merc/corpse sprites with
  optional alpha can
  therefore use engine commands even when their image is owned by the
  animation, tile, or logical-body subsystem. The palette-effect route
  preserves inclusive depth testing, the checkerboard's absolute screen phase,
  clipping, and optional writes. The obscured route preserves its strict front
  test and the historical distinction where the clipped blitter updates only
  front-facing depth while the unclipped blitter updates every drawn pixel.
  The outline route preserves the legacy strict comparison for unclipped
  obscured sprites, inclusive comparison for their clipped counterpart,
  marker-specific depth behavior, and stable checkerboard pixelation. The mask
  bridge also corrects the clipped no-write path to preserve depth consistently
  with its unclipped counterpart. Rejecting hosts and manually constructed
  fixtures retain the exact raw fallback. Basic non-depth tactical
  transparent/shadow/intensity sprites and ordinary palette-shadow sprites
  traverse the regular image command through the same stable identities.
  Multi-Z walls, structures, multi-tile actors, and corpses now traverse the
  depth-image command with their explicit profile frame. Their seven formerly
  duplicated implementations live in the dedicated SGP multi-Z backend rather
  than the tactical world renderer; rejecting hosts retain the exact raw
  fallback. Riot shields and wall decals also use the ordinary depth-image
  command, while sprite-footprint clears and tile-redundancy reads use the
  clear-mask command and visibility query. Their raw RGBA8888 mask, inverse-Z,
  and signed occlusion implementations now live in dedicated SGP backends;
  the historical converted-sprite cache is likewise isolated behind dedicated
  native-pixel cache and raster backends. It validates indexed ETRLE before
  allocation, expands shade entries into dense `PIXEL` storage once, and keeps
  transparency in a separate mask so opaque black is not a colour-key casualty.
  The old `*16BPP*` entry points remain source-compatible aliases but no longer
  own or decode packed 2-byte colour data. Imported true-colour video objects
  follow the same storage contract: a transactional HIMAGE boundary expands
  RGB565 or normalizes PNG RGBA bytes into native ARGB and records 0–255
  opacity separately. Clipped normal and shadow draws then share the dedicated
  native-pixel raster backend, so platform execution never performs a repeated
  source-channel swizzle.
  `renderworld.cpp` owns orchestration only. The historical clipped
  physics-object outline remains non-depth
  and uses the regular outline command. Other
  raw application buffer operations deliberately retain their compatibility
  path until their individual command semantics migrate. Copy and
  nearest-neighbour stretch commands cover clipped
  opaque and RGB-colour-key operations, including defined same-surface overlap;
  shade commands preserve alpha and carry their factor explicitly. Depth fills
  clip to logical pixels without writing row padding. Legacy
  packed colours, mutable shade percentages, and RGB565 transparency tokens are
  decoded only in compatibility code. Legacy image tiling is now a bounded,
  clipped compatibility operation instead of a stub. Mapping is serialized with
  renderer lifetime and storage remains adapter-owned. Repeated maps of one
  platform surface are reference-counted, so a nested engine command cannot
  retire the outer render pass's pointer identity; replacement and deletion
  reject live mappings. Raw SGP/SDL presentation,
  invalidation, surface-mapping, and managed-image execution entry points are
  private to platform adapters, while ownership of legacy draw entry points is
  protected by the architecture check.
  Its bounded XML document adapter now owns the common Expat lifetime and
  all-or-nothing asset read path used by the conventional tactical definition
  loaders, campaign/bootstrap definitions, startup layout, editor action data,
  explosion metadata, multiplayer team definitions, Laptop content
  definitions, and the historical `ParseXMLFile` compatibility callers.
  It accepts any `AssetSource` as well as the compatibility VFS, so the same
  legacy callbacks can consume memory/package content without importing
  FileMan. Missing and I/O failures preserve the loaders' silent fallback
  behavior; malformed, oversized, allocation, and parser failures return
  structured diagnostics. A before-parse hook runs only after a successful
  bounded read, preserving loaders whose table reset must not occur when an
  optional asset is absent. Strategic and Laptop now have no direct Expat
  parser ownership; Strategic's sector/difficulty-specific extra-item loader
  also uses bounded asset reads while retaining its established selection
  order. A parser-ready hook lets the older object-oriented property,
  tileset/structure, and image-app-data readers borrow that same scoped parser
  without taking over its lifetime. Utils and SGP now have no direct Expat
  parser ownership, and an uncompiled duplicate weapon reader has been removed.
  Dealer-inventory semantic diagnostics retain live parser line numbers through
  that hook. The logical-body loader now uses the same bounded `AssetSource`
  pipeline for both its root document and external entities. Its specialized
  callbacks still receive the live root or child parser, and semantic callback
  exceptions retain their bounded message and parser position. Parser and
  buffer ownership is consequently centralized below the game layer, with an
  architecture check preventing new production-owned Expat parsers. Schema
  hardening remains compatibility-preserving: a base shipping destination may
  omit its complete map-location group, as established game data does, while a
  partially supplied location is rejected transactionally. Campaign-stat news
  text also retains its established bounded truncation into the fixed
  300-character legacy field; conversion is completed in staging before the
  bounded result is published.
- The legacy SGP, Utils, and Laptop manifests explicitly separate
  campaign-neutral translation units from sources that still consume
  JA2/UB/editor definitions. The neutral object layers compile once and are
  embedded into each unchanged application archive; sensitive sources remain
  per application. A source moves into the neutral partition only after its
  objects match for JA2, UB, Map Editor, and UB Map Editor in both Release and
  Debug/ASan builds. This reduces build duplication without pretending that
  legacy UI code has already become an engine service.
- `AssetSource` exposes normalized, read-only logical content with provenance
  and deterministic, case-insensitive overlays. `PackageRegistry` mounts an
  active package's optional source above the trusted host source, in activation
  order, and removes it before package teardown. This lets campaigns and mods
  replace assets without receiving writable save storage or importing the
  legacy VFS API. Package asset sources are application-owned and must retain a
  stable identity for their active lifetime. Package IDs and trusted asset
  provenance use portable ASCII letters, digits, `.`, `_`, and `-` only.
  Registry lifecycle operations are serialized and reject reentrant package
  callbacks; hosts must likewise serialize lifecycle changes with asset reads.
  This source-built alpha API has no stable binary plugin ABI yet; package
  binaries must be rebuilt with the engine. Content API 1.1 identifies packages
  that depend on lifecycle-mounted asset sources; 1.2 adds ordered package
  requirements; 1.3 adds optional requirements, conflicts, and weak ordering;
  1.4 adds inspectable localization-file and versioned definition-asset
  declarations; 1.5 adds application-hosted data campaign selection. Older
  content remains valid when it does not use newer contracts.
- `EngineHost` is the command- and game-agnostic composition root. It owns
  lifecycle, screen state, content, packages, capabilities, persistence, and
  service bindings for games, tools, package hosts, and tests.
  `Engine/Adapters/JA2` extends that host as `EngineRuntime`, adding the current
  JA2 tactical command and replay contracts without making Core depend on a
  game vocabulary. `GameContext` remains the JA2 compatibility facade around
  it plus legacy settings/options.
- `CommandStream<Command>` binds deterministic delivery to its matching
  best-effort journal without knowing the game's command vocabulary. Its
  `DeterministicCommandQueue` provides tick/sequence ordering for simulation,
  replays, multiplayer synchronization, and headless tests.
  Production tactical input routes end-turn, stance, movement, facing, firing,
  stealth, stop-movement, weapon-mode, scope-mode, single-merc reload, and
  typed roof/fence/wall/window traversal intent through engine-owned value
  commands. Door, switch, and openable-structure activation uses the same
  boundary; approaching an object combines movement and pending interaction in
  one command. Player conversation, shopkeeper approach, and vehicle entry also
  carry stable actor and target incarnations. Specific player pickup carries a
  stable world-item slot/incarnation, while grid-search pickup is represented
  explicitly without inventing an item identity. Player stealing captures the
  target incarnation, grid, and floor through both its approach and animation
  event; position exchange captures both actors and positions and applies the
  swap plus AP cost as one operation. The temporary TacticalActor pending-action
  bridge preserves these identities until movement completes, so a reused pool
  slot, moved actor or vehicle, or replaced world item cannot redirect the
  original intent. Each command is processed at the existing synchronous
  boundary before invoking its legacy executor.
- `Ja2TacticalEntityReference` is the pointer-free compatibility handle for
  delayed legacy callbacks that have not yet become simulation commands. Its
  capture API accepts only a complete `TacticalEntityId`; UI and strategic
  producers must verify a canonical soldier record before any identity becomes
  retained state. Dialogue, contracts, traversal, tactical placement, militia
  training, bomb setup, corpse actions, switch confirmation, tactical utility
  selection, delayed ownership checks, and friendly-fire/surgery confirmation
  now keep separate actor-incarnation contexts tied to the loaded world
  generation where applicable. Raw records are resolved only when compatibility
  work resumes. A released/reused actor, changed hand item, or world transition
  therefore cancels the stale callback instead of dereferencing or retargeting
  a global `TacticalActor*`. Architecture checks reject pointer capture APIs from
  returning. These references are runtime-only and do not alter soldier, save,
  map, or content layouts.
- Multi-frame tactical UI sessions follow the same rule. Planning mode,
  vehicle-seat popups, militia command menus, and the follow-up radio cursor
  accept exact actor identities and resolve them only while handling the
  current frame or callback. Closing a menu clears its context, while a
  released or slot-replaced actor closes or cancels the stale interaction
  instead of operating on its replacement. The pathfinding backpack cache also
  keys its search-scoped value by slot plus incarnation rather than retaining
  the search actor pointer.
- Strategic map UI sessions use the same exact-identity boundary. Movement-box
  rows retain actor incarnations for the lifetime of the modal and close the
  snapshot if any row becomes stale, preserving the row-to-mouse-region
  mapping instead of silently compacting it onto another merc. Assignment
  update rows may compact safely because they are not callback-indexed; stale
  rows release their face resources, while the dialogue queue carries both the
  actor slot and incarnation to the consumer. These contexts remain
  runtime-only and do not alter save, map, XML, Lua, package, or installed-data
  formats.
- Debug and synthetic actors no longer bypass that ownership model. Quest
  dialogue and the animation viewer retain exact live identities. The air-raid
  attacker remains the established fixed compatibility record but stores only
  its bounded slot and resolves the record at each use; its already-existing
  save fields now restore an in-progress raid without a null actor. Helicopter
  dialogue no longer creates or passes a fake Skyrider `TacticalActor` at all,
  because the dialogue implementation consumes only the profile and quote.
  None of these changes modifies map, XML, Lua, package, or installed-data
  formats.
- `Ja2TacticalWorldItemReference` provides the equivalent runtime-only handle
  for entries in the reusable `gWorldItems` storage. Booby-trap, buried-bomb,
  map-cursor trap, and mine-spotted dialogue chains now capture independent
  actor/item/location contexts. A rebuilt item pool, reused world-item slot,
  changed cursor item, released actor, or sector transition cancels the stale
  action. The extended inspect path also resolves and snapshots its selected
  bomb before evaluating it; no save, map, XML, archive, or content format is
  changed.
- The production flashing-item locator table is private and stores the same
  stable world-item identity plus grid, level, and world generation instead of
  an `ITEM_POOL*`. Both update and render paths reacquire the live pool; stale
  entries retire safely and run their completion callback at most once. The
  pointer-bearing `ITEM_POOL_LOCATOR` definition remains available only for
  legacy source compatibility and is not instantiated by the runtime.
- Pending NPC conversations, end-game death timers, insurance, dismissal, and
  automatic-surgery confirmations retain exact tactical-entity incarnations
  instead of reusable `TacticalActor*` slots. A removed or replaced actor now
  cancels the actor-specific work safely; end-game progression still continues
  without attributing the kill to a different slot occupant. Surgery prompts
  also clear both participants on every answer rather than leaving rejected
  raw pointers available to the next prompt. Insurance prompts snapshot their
  requested duration instead of later rereading the shared AIM hiring-screen
  selection.
- Merc departure-equipment prompts consume an exact actor incarnation once,
  and stale prompts release their pause ownership instead of stranding the
  game. Contract rehire state uses the same stable reference across the
  tactical-to-map transition. Save games still store and load the established
  soldier-slot field byte-for-byte; loading validates that slot through the
  live entity directory before the UI can use it, while unsaved prompt
  contexts are cleared before restoration.
- Active and modal dialogue sessions also retain exact source and destination
  incarnations. Dialogue UI actions, message-box callbacks, quest facts, and
  the quest-debug panel resolve participants through one stable boundary; a
  released or replaced slot therefore cancels actor-specific work instead of
  redirecting it to the new occupant. Dialogue-independent fact checks do not
  pay for those resolutions.
- Facility staffing and militia-training confirmations retain exact actor
  incarnations in private, one-shot prompt contexts. Militia prompts also
  snapshot their start/continue mode, sector, quoted total, and promotion-cost
  multiplier, so a later callback cannot be redirected by shared globals and
  every confirmed sector is charged at the displayed rate. These unsaved modal
  contexts are discarded at the load boundary; game-data and save layouts are
  unchanged.
- `StrategicGroupDirectory` gives the legacy one-byte movement-group registry
  runtime-owned liveness and incarnation. Creation, deletion, whole-list
  teardown, and save restoration publish through the directory without adding
  fields to `GROUP` or changing save bytes. Prebattle/autoresolve, tactical
  traversal, adjacent-sector movement, simultaneous-arrival, and wilderness
  prompts retain `StrategicGroupId` values rather than linked-list pointers.
  A deleted and recreated group with the same compatibility ID cannot inherit
  pending UI or transition work.
- Tactical traversal retains both its group and chosen speaker as exact
  incarnations across sector loading and screen fades. Both identities are
  resolved only when needed after the destination sector is live, so deleted
  groups and released or reused actor slots fail closed. Completion, alternate
  warps, end-game transitions, and save loading discard the unsaved context.
- Tactical placement stores exact actor identities for every deployable merc,
  including its selected and highlighted render state. Each frame validates
  the complete placement roster before UI callbacks or rendering; a released
  or reused actor slot closes the modal safely instead of dereferencing or
  highlighting its replacement. Finishing, cancelling, re-entering, and save
  loading clear the runtime-only selection contexts.
- `ProcessCommandsThrough` snapshots one bounded ready set and acknowledges
  commands only after their handler returns. Applied commands run exactly once;
  retry blocks later deterministic work without removing it; explicit discard
  is counted; and a handler exception leaves the failing and remaining commands
  queued. Commands produced during a handler wait for the next pass, preventing
  accidental unbounded same-tick dispatch.
- `CommandJournal` records a bounded, best-effort history of submitted command
  values and their queued/applied/discarded/blocked state. Recording failures
  never alter simulation delivery. The JA2 adapter's
  `SimulationCommandCodec` serializes explicit command tags rather than variant
  indexes, providing a capture boundary for diagnostics and future
  replay/network hosts. It deliberately has one current layout: the header
  reserves a version field, but no speculative historical decoders are carried
  before a format has actually shipped.
  The existing multiplayer healing packet remains a four-byte legacy record.
  Its receiver resolves the reusable soldier slot once, captures the live
  incarnation plus both signed vitals bytes in
  `SynchronizeActorVitalsCommand`, and enters the retained authoritative
  stream. Only network/replay provenance is valid; the compatibility executor
  applies bleeding before health exactly as the old handler did and never
  calls the outbound heal RPC. Queue pressure can therefore delay the snapshot
  without redirecting it to a reused slot or reflecting it back to peers.
  `SimulationCommandExecutor` now separates that deterministic stream from its
  world implementation. The production compatibility executor implements the
  same installed interface used by tools and headless tests; queue processing
  is owned by `EngineRuntime` rather than by the game application. The
  composition root binds one executor for the runtime lifetime; an unbound
  runtime retries without acknowledging work and a second world binding is
  rejected. Bounded prefix drains and exact synchronous drains both invoke the
  bound executor, acknowledge its disposition, update the command journal, and
  only then notify a best-effort execution sink. Production, package ingress,
  replay, external SDK consumers, and headless scenarios therefore cannot
  carry parallel queue/journal loops. The boundary is non-reentrant: an
  executor or sink that attempts a nested drain receives `QueueChanged`, while
  the outer acknowledgement and observation complete normally.
  `MemoryTacticalSimulation` is the bounded, pointer-free reference
  implementation. It transactionally validates and canonicalizes actor
  incarnations, preallocates its configured state ceilings, and applies the
  portable movement, stance, facing, fire, stop, turn, and path/stop/vitals
  synchronization subset without linking the game or SDL. It deliberately
  discards unsupported
  mechanics instead of duplicating JA2 combat policy.
  Firearm actions, player weapon mode, scope, reload, and ready/lower controls,
  stance changes, drag cancellation, obstacle traversal, world-object
  interaction, conversation, vehicle entry, player stealing and position
  exchange, and player world-item pickup enter this gateway before the
  compatibility executor queues events or invokes the established inventory,
  AP, pathing, structure, vehicle, dialogue, and animation mechanics. Traversal
  and interaction availability, backpack, and AP checks remain at their
  existing player-input sites while the command records only the chosen action.
  The application command API is now pointer-free at every producer:
  local UI, AI, dialogue, and network receive sites capture a complete
  `TacticalEntityId` from the exact live `TacticalActor` through
  `TacticalEntityHost` before dispatch. The public header contains neither a
  soldier record nor split slot/incarnation overloads. A detached object
  therefore captures an invalid identity and is rejected without consuming a
  command sequence or frame budget. Only the compatibility executor resolves
  command identities back to live records. Delayed actions that still store
  pending state on `TacticalActor` are isolated in
  `Simulation Command Legacy.h`; they are completion seams, not command
  producer APIs. Replay and package ingress submit the same public values
  directly.
  The stance executor also owns the established real-time moving-animation
  transition; UI code no longer rewrites movement mode, desired height, and
  animation bookkeeping after deciding on a stance.
  Single-merc, multi-selection, panel, and current-squad stealth controls all
  submit the same `SetStealthModeCommand`; current-squad input has one shared
  implementation in both real-time and turn-based modes. Stopping a
  rubber-band selection likewise submits one `StopMovementCommand` per exact
  live actor instead of duplicating its movement-state mutations in UI code.
  Multiplayer receive handlers now capture the resolved actor incarnation and
  enter this same authoritative stream. Stance and desired-facing packets use
  the existing semantic commands without echoing outbound replication.
  Authoritative path, fire, stop, and turn packets use explicit synchronization
  commands because they carry remote state snapshots rather than local
  pathfinding intent. Their established legacy multiplayer packet bytes are unchanged.
  When synchronous execution is backpressured or the frame budget is spent, a
  validated reliable packet is retained in sequence for the safe-frame drain
  instead of being silently lost.
  AI locomotion, stance, facing, and the final selected-weapon fire event now
  use retained `System` ingress as well. A busy authoritative frame therefore
  delays an AI action the state machine already considers started instead of
  dropping it. Movement explicitly preserves the stored AI path, System path
  origin, pending action, reverse state, and restart decision. Fire captures
  the chosen hand and weapon before deferral and delays multiplayer emission
  with the local action. Dialogue-driven movement reaches this boundary through
  the same AI executor; scripted stance and facing actions also record whether
  their established behavior was local-only or multiplayer-aware. This event
  policy is independent from provenance, so a received command cannot
  accidentally echo itself and replay retains the original behavior.
  Multi-merc reload-all now captures one slot-ordered roster of exact actor
  incarnations, the selected squad, and the issued peaceful, hostile
  turn-based, or hostile real-time policy in `BulkReloadWeaponsCommand`.
  Before any mutation, the compatibility executor rebuilds that canonical
  roster and rejects a changed selected squad, tactical mode, eligibility,
  membership, slot, or incarnation. It then preserves the established peaceful
  two-pass allocation: every merc consumes reachable ground ammunition for
  weapons before any loose magazine is topped-up. The fixed 260-entry ceiling
  matches every configurable player-team slot; the replay codec rejects empty,
  unsorted, duplicate, hidden-tail, and over-capacity rosters. Only an applied
  transaction republishes every captured actor snapshot, including action-point
  changes made by hostile turn-based reload. The dependency-free reference
  simulation explicitly discards this inventory-only mechanic instead of
  inventing parallel item rules.
  No legacy multiplayer packet, save, item, map, XML, Lua, or installed-content format is
  changed; reload-all had no peer packet and replay uses the explicit command
  tag without reinterpreting an existing tag.
  Equipment-driven weapon/scope correction and friendly-retaliation mode
  selection now use `ApplyWeaponConfigurationCommand`, a System/Replay-only
  exact result rather than either player Cycle command. The value captures the
  expected hand item and complete mode, scope, fire-control, barrel, aim, and
  launcher-delay result. Equipment commands additionally capture inventory
  position and old/new item IDs. Stable cause, presentation policy, gameplay
  continuation, and outbound event policy remain separate dimensions. Before
  any mutation, the compatibility executor checks actor incarnation, hand item,
  equipment slot/new item, target identity/location where applicable, and
  re-runs the cause-specific resolver against current attachments and current
  configuration. A byte-exact mismatch discards the whole command. Structural
  validation deliberately permits legacy-captured in-progress fire counters;
  live semantic consistency comes from this resolver comparison rather than a
  second, incomplete public weapon-capability model. Equipment continuation
  preserves configuration, optional hand-item animation/medical cleanup,
  head-light refresh, and robot-trait cleanup order even when ingress retains
  the command.
  Friendly retaliation preserves ready-toward, configuration, UI refresh, and
  fire ordering, including the captured roof level, without recursively
  entering the non-reentrant command drain. If a required configuration cannot
  enter the stream, retaliation fails closed instead of firing in the old mode.
  Replay performs the same local continuation, but playback normalizes queued
  execution provenance to `Replay`; only a freshly produced `System` command
  with replicated event policy emits the established peer fire event. The
  portable reference simulation explicitly discards this inventory-only JA2
  policy, and replay tag 29 extends the current wire version without changing
  any legacy multiplayer, save, item, map, XML, Lua, or installed-content format.
  This wave intentionally leaves three lower-level compatibility writes in
  `Items.cpp`: rifle-grenade attachment insertion, direct hand placement, and
  attachment removal. It also leaves `HandleSuppressionFire`'s forced
  alternative-hold scope reset in `Overhead.cpp`. They remain named migration
  debt because their callers mutate item/animation state inside lower-level
  operations and need separate transactional boundaries; this command slice
  does not claim to own them.
  AI and path-completion obstacle traversal now extend the existing
  `TraverseObstacleCommand` instead of creating a second traversal intent.
  The original actor/kind/source wire prefix remains intact. Appended origin,
  continuation, event policy, issued grid/level/direction/animation, bounded
  route cursor, issued AP/breath costs, and a deterministic fingerprint of the
  route plus every actor field that completion can clear distinguish
  sentinel-only player requests from retained AI actions and fence-path
  completion. The executor rejects a reused incarnation, changed actor/route,
  changed point budget, or changed cost result before mutation. A stale
  traversal never calls broad `ActionDone`: it fails closed and leaves the
  selected action to the existing AI recovery path rather than risk cancelling
  a newer same-kind action. An explicit AI action-generation token remains
  named follow-up debt for indistinguishable, identical-state ABA replacement;
  `actionInProgress` is deliberately the sole excluded fingerprint field
  because `ExecuteAction` publishes it after retained ingress returns. It
  preserves AP/breath validation, blocked-tile handling, route-index advance,
  pending-action lock, stationary animation, traversal start, and continuation
  ordering. AI window completion remains after the start attempt; roof actions
  remain owned until their animation completes. Playback executes the captured
  command with `Replay` provenance. Both in-executor recursion and a later
  overhead movement callback detect the queued Replay path command instead of
  synthesizing a System duplicate. That check precedes both fence AP branches,
  so live AP divergence cannot halt or replicate before the recorded command
  validates. Replay applies path stance, no-AP halt, and
  AI completion locally; deferred roof animation completion consumes the
  actor-local policy captured when traversal began. None of their stop/stance
  or AI-interrupt packets reflect outward.
  The portable reference simulation explicitly discards this
  structure/animation-specific mechanic. Obstacle discovery, AP cost tables,
  blocked-tile waiting, and animation completion remain named JA2 executor
  mechanics inside `TacticalActorTraversal` and the route engine; they are not
  parallel command producers. No save, map, item, XML, Lua, installed-content,
  or legacy multiplayer packet format changes.
  The exact seven remaining `StartInteractiveObject`/
  `InteractWithInteractiveObject` calls in tactical AI, movement-overhead, and
  dialogue-driven NPC opening now enter one
  `SystemWorldObjectInteractionCommand`. Its four origins distinguish selected
  AI open/close/unlock/lock work, a route encountering a door, delayed pending
  interaction completion, and NPC dialogue opening/approach. The value captures
  exact actor incarnation and structure grid/ID, selected operation, direction,
  animation, route cursor/destination where present, pending-action AP/breath
  costs, deterministic actor/structure/lock/status fingerprints, continuation,
  and outbound event policy. All identity, state, route, cost, busy-door, and
  selected-result checks finish before the first mutation. Playback executes
  with `Replay` provenance and queued Replay is detected at recursive overhead
  producer sites, so neither path nor pending completion synthesizes a duplicate.
  Door animation keyframes remain compatibility mechanics; their actor-local
  owner is bound to the actor incarnation plus structure identity and carries
  provenance through the door-change keyframe and, when selected, the later AI
  action or path-resumption boundary. It resets on completed continuation,
  missing or mismatched structure, no-op/cancelled schedule work,
  cancelled/unavailable door menus, route/action cancellation, or actor-runtime
  reset. Existing
  player activation/approach commands bind that same owner before their shared
  pending-action continuation, retaining their original local-versus-replayed
  event provenance.
  Consequently a replayed delayed completion cannot emit `send_door`,
  `send_path`, or its AI completion stop.
  This slice does not claim lower-level action-item door changes, militia route
  requests, door-menu choices, animation keyframes, or schedule discovery. No
  save, map, item, XML, Lua, installed-content, or legacy multiplayer packet format changes;
  replay tag 30 extends the one unshipped current command-journal layout.
  The non-positional dialogue-effect audit covers all 32 bit values and all 33
  legacy exposed names (the UB Jerry Milo and Arulco militia-training names share bit
  `0x00002000`) in `DIALOGUE_EFFECT_INVENTORY.md`. Their priority chains,
  composable branches, face callbacks, modal UI, identities, campaign
  continuations, and dynamic Lua ingress are not one behaviorally closed
  command. The first-party stat-change notification now uses a private typed
  queue payload with exact `bool`/`INT16`/`UINT8` fields. The queue derives its
  existing `0x00400000` priority bit from that payload, while the raw numeric
  lane remains intact for Lua and legacy composites. The other 31 effects and
  raw stat-change compatibility remain legacy. In particular, `ENABLE_AI`
  remains legacy: its sole symbol-naming C++ producer is the live
  `HandleFirstHeliDropOfGame` completion helper, while the nearby manual
  helicopter pause is in dead `BeginMercEntering`. Lua can submit raw or
  composite values, its state domain is broader than that unowned pause, and a
  retained unpause would need to own the later effects of a composite queue item.
  It therefore remains named non-positional dialogue command debt.
- The JA2 adapter's `CommandReplayService` stores those journals in
  integrity-checked runtime
  persistence envelopes. Replay loads are transactional, incomplete bounded
  captures are refused, and whole batches are staged atomically so duplicate
  sequence IDs cannot leave a partially mutated simulation queue. Programmatic
  staging also rejects structurally invalid captured or normalized commands,
  so changing execution origin cannot launder invalid provenance. Playback
  retains recorded tick, sequence, value, and source in the diagnostic journal,
  while the stream's fixed playback policy derives a queued copy whose source
  is `Replay`. Callers cannot supply separate execution and journal batches.
  The data-free headless suite now runs
  the installed `MemoryTacticalSimulation`, rather than a parallel test-local
  battle model, for a mixed player, AI/script, and network tactical turn through
  `EngineRuntime`'s bounded command drain, including an authoritative retry. It
  encodes the completed journal, decodes and stages it into a fresh runtime,
  resets the same actor/world snapshot, and requires identical disposition
  observations, applied order, final state, and journal bytes. This exercises
  replay determinism without SDL presentation, audio, installed maps, or game
  data.
  The architecture check also pins each migrated multiplayer receive handler
  and AI/dialogue producer to its command ingress function and rejects the
  corresponding legacy event/path/animation calls outside the dedicated
  executor.
- `RuntimeCapabilities` replaces build-target identity at engine boundaries
  with portable, ordered feature IDs. Hosts contribute application traits and
  active packages contribute campaign, rules, extension, or tool traits;
  deactivation removes them automatically. The compiled JA2, UB, and editor
  defaults remain compatibility adapters, while live campaign decisions can
  now query the active package rather than a preprocessor branch.
- Package capability contracts are validated at registration and preflighted
  against that combined runtime view before configuration callbacks. Missing
  features produce structured diagnostics and a fault record without exposing
  campaign flags or application types to package code. `application.*`,
  `engine.*`, and `host.*` are host-owned provider namespaces: packages may
  require those capabilities but cannot contribute them and impersonate the
  application environment.
- `BinaryArchive` provides bounded, endian-defined, versioned persistence.
  `EngineHost` owns the `PersistenceService` bound to its configured byte
  storage, so package hosts, games, and tools share one persistence boundary.
  Established raw and versioned records retain their wire format; new records
  can opt into a bounded envelope with an explicit payload length and checksum.
  Loads publish caller-visible data only after the complete record validates.
  The legacy town-distance sidecar is the first live game path routed through
  this runtime-owned service without changing its on-disk bytes.
- `StateStack` represents base screens and modal overlays without scattered
  previous-screen globals.
- `StateController` owns current, previous, and pending application state above
  that stack. The JA2 loop routes immediate and requested transitions through
  it, including message/chat overlays. The duplicate current-, pending-, and
  previous-screen scalars have been deleted and callers query the controller
  through `GetCurrentScreen`, `GetPendingNewScreen`, and `GetPreviousScreen`.
  Four legacy operations that historically changed the scalar temporarily now
  use scoped controller-owned overrides which leave the transition/overlay
  stack untouched and do not record false navigation history. The composition
  root publishes its stable non-owning context address once, so these hot-path
  queries do not replay adapter/package registration guards.
- `StateRegistry` owns game-agnostic state lifecycle and dispatch callbacks.
  The live JA2 screen table is registered once as a compatibility adapter, and
  all initialization, handling, and shutdown now run through the runtime host.
  Callback failures and exceptions become explicit results instead of unchecked
  array dispatch. Handler failures retain their original exception for the
  application adapter, which returns it to the established SGP error-reporting
  boundary instead of replacing a useful startup diagnostic with a blank error
  screen. The established numeric screen IDs and ordering remain unchanged for
  existing game, editor, and mod code.
- `FrameDriver` owns the update/present/complete sequence and deterministic
  identity of every completed application frame. The live JA2 loop is routed
  through it while preserving its established screen-update, presentation,
  clock, and network ordering. Forced presentation from loading, progress,
  splash, fade, and legacy UI paths reaches the same bound presenter through
  source-compatible entry points. Headless hosts use the same driver and
  gateway with injected time and presentation services instead of a window or
  renderer. Fatal legacy assertions schedule the error screen and unwind to
  the SGP exception boundary; they never call `GameLoop` recursively from an
  active frame. This preserves the original assertion diagnostic and leaves
  the outer application loop as the sole frame driver.
- `FrameTelemetry` records bounded, value-only phase timings and input/package
  failure totals for every completed live frame. Recording is best effort and
  cannot fail a frame, while tools and headless hosts can copy stable snapshots
  without reaching into renderer or application state.
- `InputDispatcher` drains a bounded engine input stream before each frame and
  fans events out in deterministic subscriber order. The SDL adapter mirrors
  accepted legacy queue events, so engine packages receive live input without
  consuming or reordering the tactical/UI event queue. Runtime-started packages
  receive these events in activation order; callback exceptions are isolated.
- `RuntimeUpdateDispatcher` follows input delivery with a deterministic update
  hook for runtime-started packages. Each update carries engine frame identity,
  monotonic start time, and elapsed time since the previous simulation-advanced
  frame attempt; failed presentation/application completion cannot reuse that
  identity or replay its already-committed elapsed simulation interval;
  package failures are contained before the legacy application state runs.
- Package runtime health is retained in value-only catalog snapshots. Input
  and update callback counts and failures remain observable per package, while
  repeated exception logging is reduced from every frame to a logarithmic
  cadence so one broken extension cannot create an unbounded logging workload.
- `RuntimeMessageBus` provides bounded, deterministic value messages between
  hosts and runtime-started packages without campaign headers. Each frame
  drains one snapshot before input; messages published by a callback wait for
  the next frame, preventing reentrant and unbounded same-frame work.
  Packages may declare exact portable topic subscriptions; an empty declaration
  retains broadcast compatibility, while filtered traffic is counted without
  entering package code.
- `ServiceCatalog` is the versioned, type-checked extension point for optional
  host services that do not belong in the fixed platform adapter table. The
  live host publishes persistence, frame telemetry, and runtime messaging; the
  catalog seals before package bootstrap so package-held service references
  remain valid for the complete runtime session.
- `RuntimeConfiguration` is a typed, insertion-ordered startup property store.
  Applications can add or override same-typed values during composition; it
  seals with the service catalog before bootstrap and gives packages stable
  access without coupling Core to INI parsing or campaign option globals.
- `PackageStorage` maps portable record keys into per-package persistence
  namespaces and exposes only bounded checksummed envelopes. The live registry
  binds the active package identity for every lifecycle, input, update, and
  message callback, preventing new package code from constructing another
  package's record path through this API.
- `PackageMessagePublisher` binds outbound runtime messages to the registered
  package identity. Packages choose a topic and bounded value payload, while
  the host supplies the immutable source used by diagnostics and consumers.
- `PackageIdentity` is an opaque, copyable capability issued by the registry
  for every callback. Package-aware adapter services can bind a caller without
  accepting a forgeable package-ID string; retained identities do not bypass
  the active-package lifecycle check.
- `TacticalCommandClient` is the first adapter service bound with that
  identity. New packages submit commands without supplying an owner string;
  the raw service entry point remains temporarily source-compatible.
- Package descriptors declare minimum versions of required extension services.
  The registry validates the declarations at registration and checks the
  sealed host catalog before any configure callback, retaining the package,
  service, required version, and available version when preflight fails.
- `PackageRandomSource` gives each registered package bounded named streams
  derived from a host seed. Stream state is independent of activation and call
  order elsewhere, making replay, tests, and subsystem evolution less fragile
  without changing the legacy game's established random source.
- `SimulationTickDispatcher` converts monotonic frame elapsed time into a
  fixed-step package callback stream. Catch-up per frame is bounded, discarded
  ticks are explicit telemetry, and render-paced updates remain available for
  presentation work. Its ordered insertion point lets application-owned
  simulation adapters commit domain state before package observers without a
  global priority registry.
- `AssetSource::metadata` resolves normalized logical path, winning provenance,
  and byte size without copying payloads. Memory, overlay, and legacy VFS
  adapters implement the fast path; unsupported third-party sources report
  that explicitly rather than silently performing an expensive read.
- `CachingAssetSource` is the live package registry's bounded read-through
  asset view. Normalized hits avoid VFS/archive work, least-recently-used
  payloads are evicted by entry and byte budgets, allocation failures degrade
  to uncached reads, and every package mount change invalidates stale overlays.
- `RuntimeDiagnosticsSnapshot` captures lifecycle, frame telemetry, package
  catalog and health, cache statistics, services, sealed configuration,
  capabilities, and queue/tick counters as one pointer-free value. Every
  nested collection preserves an explicit deterministic order.
- `RuntimeReportService` reduces that snapshot to a privacy-conscious model,
  serializes bounded deterministic UTF-8 JSON, and writes it through the host
  persistence adapter. The JA2 application exposes opt-in startup and shutdown
  captures documented in [Runtime diagnostic reports](RUNTIME_REPORTS.md).
- `RuntimeCompatibilityFingerprint` streams a schema-tagged platform-stable
  digest over active package contracts and order, service/configuration
  contracts, combined capabilities, and versioned definition bytes. Dynamic
  frame, audio, and task state stays outside the digest so saves, replays, and
  multiplayer handshakes can compare the runtime that interprets their data.
- `RuntimeCheckpointService` persists that fingerprint with active package
  identities/versions and the completed frame/tick boundary in a bounded
  checksummed envelope. It can encode/decode in memory so the checkpoint is a
  typed section of an application-owned save transaction. Loads are
  transactional and require the exact current runtime before publishing data
  or invoking domain deserializers.
- `RuntimeSaveContainerService` owns the outer one-file save contract. It seals
  an opaque domain prefix together with bounded typed sections and a fixed
  trailer carrying exact region lengths and independent checksums. JA2 requires
  checkpoint and package-state sections and completes their strict preflight
  before dismantling live game state. This incremental boundary is documented
  in [Runtime save container](RUNTIME_SAVES.md).
- `PackageSaveArchiveService` carries bounded opaque state for packages that
  declare a non-zero per-save schema. The registry captures in activation
  order, validates every identity/version/schema before callbacks, runs a
  non-mutating validation pass, and restores only after the application-owned
  domain load succeeds. Its value model separates package-defined bytes from
  engine-owned per-package state such as deterministic random streams, without
  changing callback payload schemas. Archive v3 has one mandatory engine-record
  count and intentionally rejects older archive versions. Encoded engine
  records and streams share the aggregate package-save byte budget with opaque
  payloads; the persistence-envelope limit remains a final cap. The registry
  stages every replacement RNG map before callbacks, rolls callback draws back
  on capture or failure, and publishes state across the active set only through
  a final series of no-throw swaps.
- `RuntimeFaultJournal` records every contained package service, lifecycle,
  input, update, simulation, and message failure in a bounded sequence. It is
  separate from logarithmically rate-limited logs, so suppression reduces I/O
  without erasing failure evidence from diagnostics.
- `LocalizationCatalog` is a bounded ordered package layer for opaque UTF-8
  text. Package identity is host-bound, later packages override earlier keys,
  fallback is explicit, and configure rollback or shutdown automatically
  removes the package's entries to reveal the lower layer again. Indexed
  lookups avoid scanning every package layer, while per-entry and aggregate
  text budgets keep valid small records from accumulating without bound.
- `DefinitionCatalog` applies the same ownership and layering rules to bounded
  versioned byte definitions. Core validates identity, schema compatibility,
  per-record and aggregate payload limits, override order, and rollback
  lifetime while game/domain adapters remain responsible for decoding their
  own rules. Its override index is rebuilt safely after package removal.
- `EntityRegistry` supplies bounded generational handles without owning domain
  objects. IDs remain safe across messages, commands, saves, and diagnostics;
  destroyed slots increment generation, exhausted generations retire, and all
  identities owned by a package are removed during rollback or shutdown.
- `CampaignClockSession` is the first engine-owned strategic-state slice. The
  JA2 runtime owns total campaign seconds, the monotonic checkpoint, and the
  derived calendar as pointer-free values. The five former campaign-clock
  scalar mirrors have been deleted: `CampaignClockAdapter` binds the session,
  while the established `GetWorld*` accessors and coherent snapshots read it
  directly. Ordinary clock ticks, strategic-event warps, initialization, and
  save restoration all pass through that gateway. Existing saves retain their
  primitive field order and size, while failed loads no longer publish a
  partially read campaign-time identity. This is simulation time, not the
  injectable platform monotonic clock used for frame pacing.
- `CampaignClockScheduler` is the engine-owned fractional pacing state above
  that session. It deterministically converts fixed 16,667-microsecond ticks
  into JA2's established speed/resolution slices, bounds a malformed host tick
  to one real second, and resets rather than catching up across pauses, fades,
  unsupported screens, or turn-based combat. `CampaignSimulationHost` is
  registered before the package registry in the production composition root,
  so strategic events commit through the existing authoritative path before
  package `simulate` callbacks observe the same tick. `UpdateClock` no longer
  samples a platform clock or advances simulation; its retained compatibility
  entry point only maintains the clock UI.
- `CampaignClockService` exposes that state to packages and tools as a
  versioned, read-only, pointer-free capture. The application registers the
  provider owned by `EngineRuntime`; consumers can observe committed time or an
  in-progress event slice without gaining mutation authority or retaining a
  reference into the session. Memory and null providers keep package, replay,
  and headless tests on the same contract.
- `TacticalWorldSession` owns loaded sector identity, world generation,
  turn serial, turn-based/combat mode, current team, and the pending
  asynchronous combat-action count as one runtime value. It also owns the
  creature-encounter quote flags, strict tense-quote deadline, and next delay;
  JA2 still selects the quote and supplies randomized delays through the
  adapter, so engine state never samples the application RNG or wall clock.
  World loading, tactical combat transitions, team turns, multiplayer turn
  messages, editor mode, and save restoration pass through the application
  adapter. The duplicate world-loaded and generation scalars have been deleted;
  lifecycle consumers query the session directly through
  `IsJa2TacticalWorldLoaded` or `CaptureJa2TacticalWorld`. Turn-based mode,
  combat mode, current team, and pending combat work are also read directly
  from the session; their former `gTacticalStatus` fields and flag bits are no
  longer live mirrors. Save/load and the editor explicitly compose and restore
  the established flag/team/pending byte sequence at their compatibility
  boundaries. Bullets, explosions, physics, animations, air raids, recovery
  paths, and world teardown begin, complete, or reset work through the
  application adapter. The session rejects overflow and underflow rather than
  wrapping into a false idle state; persistence alone clamps the wider count
  when more than 255 effects overlap. Creature timing retains the established
  unsigned clock-wrap and strict `elapsed > delay` rule. Its five former
  `gTacticalStatus` fields are gone, while save/load visits the same boolean,
  16-bit delay, and 32-bit timestamp positions through the session snapshot.
  The same session now owns the pending improved-interrupt kind and the
  per-player-turn interrupt-suppression latch. Input, turn transitions,
  point deduction, and interrupt resolution use narrow adapter accessors; the
  two writable `gTacticalStatus` fields are retired. Save/load still visits
  their established trailing byte and boolean positions, and load publishes
  both values atomically only after the complete tactical-status section has
  validated. `InitOverhead` explicitly clears the extracted pair at the same
  reset boundary as the former whole-status `memset`; ordinary world
  commit/unload transitions otherwise preserve the legacy lifecycle.
  Tactical team in-sector population and activity are another session-owned
  value pair. All 11 teams retain the complete signed 16-bit count and signed
  8-bit activity domains at compatibility boundaries, while ordinary add and
  remove transitions publish both fields together. The rest of each
  `TacticalTeamType` record (ID range, side, color, radio owner, awareness,
  and human-control flag) remains application metadata. Save/load projects
  both halves into the exact historical 20-byte team record and restores the
  session only after that section validates. `InitOverhead` resets all 11
  values at the former whole-status reset boundary; world commit and unload
  preserve them. This additive installed session-state value changes the C++
  layout of `TacticalWorldSession`, so SDK consumers must rebuild, but it does
  not change `TacticalWorldSnapshot`, save format, wire data, or the
  package-facing service version.
  The sector-heavy
  compatibility names `gWorldSectorX`, `gWorldSectorY`, and `gbWorldSectorZ`
  are const-reference projections backed only by the application adapter:
  legacy reads retain their allocation-free lvalue path, while the compiler
  and architecture ratchet reject any second writer or mismatched declaration.
  `TacticalWorldService` captures these values without consulting split mutable
  turn globals.
- `TacticalEntityDirectory` owns the bounded slot/incarnation identity used by
  commands, observations, and stale-reference rejection, plus the latest
  committed pointer-free `TacticalActorSnapshot`, while JA2 retains its fixed
  `TacticalActor` compatibility storage. The host adopts, releases, and swaps pool
  entries atomically with both identity and state; reuse or release retires the
  old projection in the same operation. Production command execution commits
  the resulting primary and peer actor projections before returning, and the
  completed-frame capture reconciles animation, vitals, and other remaining
  legacy mutations once before observation. `TacticalWorldAdapter` consequently
  reads only the runtime directory—it no longer imports soldier storage or
  animation tables as a parallel package-facing state path. The former exported
  incarnation counter has been deleted; pre-composition allocations transfer
  the fallback directory's sequence directly when `EngineRuntime` is bound.
- `TacticalEntityRoster` provides fixed-capacity, pointer-free ordered
  membership above that directory. Inserts and exact-slot reconstruction reuse
  preallocated storage; erasure, stable compaction, and identity sorting also
  perform no hot-path allocation. The JA2 tactical host owns separate active
  and away scheduler rosters, while `StrategicSquadHost` owns the 40 bounded
  strategic squad rosters and `VehiclePassengerHost` owns ten fixed passenger
  seats plus an exact driver per vehicle. Strategic movement-group member
  nodes likewise retain an exact tactical identity beside their
  persistence-only profile value. Readers resolve one exact slot/incarnation
  only at the point of use, and stale entries fail closed.
  Whole-record portrait swaps rebuild directory identities and rebind every
  scheduler, squad, passenger, driver, and movement-group reference by
  canonical repository slot in the same operation, preserving the established
  fixed-address behavior without retaining `TacticalActor*`. Deletion captures
  identity before release and removes that exact actor even after directory
  resolution rejects it. The former `MercSlots`, `AwaySlots`, mutable
  high-water globals, global `Squad[][]` pointer matrix,
  `VEHICLETYPE::pPassengers` matrix, and `PLAYERGROUP` soldier pointer/slot
  pair are deleted, and architecture checks prevent their return. Squad
  save/load still emits and consumes the established 40-by-10 legacy
  soldier-ID block. Vehicle save/load likewise retains ten 32-bit passenger
  profile IDs and its 16-bit driver slot. Strategic movement groups retain
  their count plus 32-bit profile-only member payload. Both loaders reconstruct
  exact runtime identities without casting numeric data through pointers.
  Soldier/map content, saves, Lua, and network formats are unchanged.
- `Ja2SoldierRepository` is the application-owned live-storage seam paired with
  that directory. `GameContext` owns the repository, and its fixed record
  allocation and slot table are private implementation storage in
  `SoldierRepository.cpp`; the former process-global declarations and
  `Overhead.cpp` definitions no longer exist. Repository binding is independent
  from the tactical-entity directory binding, so legacy domains can depend on
  the narrower storage adapter without importing runtime entity-host concerns.
  Its bound-repository gateway is an inline pointer load, and bounded
  resolution is inline as well, so making lookups explicit does not introduce
  a function call in hot application UI or simulation paths.
  Soldier
  creation, save/load, entity adoption/release, completed-state publication,
  and whole-record swaps now resolve or mutate records through this boundary.
  The repository validates slot bounds and canonical record bindings before
  replacement or relocation. Strategic simulation, TacticalAI, TileEngine, and
  the outer application domains—Ja2 composition/save handling, Laptop, Utils,
  Editor, the Lua bridge, and Multiplayer—cannot name the backing storage
  directly. Former raw-array and character-list pointer walks resolve each
  numeric slot independently and no longer assume contiguous `TacticalActor`
  memory. Every implicit `SoldierID`-to-pointer conversion has been removed
  from the value type itself, so lookups must name the repository explicitly
  in every target without a transitional compile definition. This includes
  input and UI, combat, animation, items, soldier lifecycle and creation,
  roster handling, morale and food, projectiles and weapons, shopkeepers, save
  traversal, vehicles, sector entry, and the Unfinished Business tactical
  rules. Architecture checks cover production sources and the headless
  harness, rejecting retired global names and contiguous soldier-pointer
  walks. The fixed capacity, numeric slots, save byte sequence, map records,
  Lua values, network packets, and mod data remain unchanged.
- `TacticalInventoryUiSession` owns the actor identities retained by the
  selected-merc panel, item cursor, item description and attachment view,
  stack/keyring popup, and pickup/stealing menu. Its stable application host is
  a pointer-free producer boundary: callers capture a complete
  `TacticalEntityId`, copy identities directly between UI roles, and explicitly
  clear absent actors. Raw `TacticalActor` resolution is isolated in
  `TacticalInventoryUiLegacy.h` at compatibility consumption sites. Each
  resolution passes through `TacticalEntityDirectory`; if an actor is released
  or its pool slot is reused, the modal closes instead of following the
  replacement soldier or dereferencing stale inventory. Panel, cursor, world,
  and load teardown clear these runtime-only roles. Architecture checks prevent
  pointer setters or raw getters from returning to the stable host. No soldier,
  inventory, map, save, or content representation changes.
- `TacticalDoorUiSession` owns the single door-action modal's exact actor
  incarnation, tactical-world generation, structure grid, base-grid and
  map-local ID, value fingerprint, direction, and open/close mode.
  `OPENDOOR_MENU` now keeps
  presentation coordinates and resource-lifecycle flags only. Popup creation,
  rendering, button callbacks, and teardown resolve through the application
  adapter each time; an unloaded/replaced world, recycled actor slot, missing or
  changed structure, mismatched pending action, or partial button-allocation
  failure cancels without following stale pointers. Teardown releases only the
  captured pending door continuation, preserves newer actor work, removes every
  partially created button/overlay, and restores only the game pause, pause
  lock, timer pause, and scrolling states acquired by this menu; pre-existing
  owners remain unchanged. The Debug/headless fault-injection path initializes
  only empty quick-button registries and supplies an in-memory external image,
  so the real button creator and teardown run without loading generic STI
  artwork or installed game data.
  The eight established door choices still execute through their existing
  compatibility actions; this ownership slice deliberately does not change
  their command semantics, save data, map data, or network format.
- `TacticalWorldItemDirectory` gives reusable `gWorldItems` slots the same
  bounded incarnation protection without moving or reformatting game data.
  Storage grows only through an activated slot and is capped before allocation.
  Add/remove, Lua existence changes, and whole-vector strategic inventory
  replacement retire or rebuild liveness through the runtime-owned directory.
  `WORLDITEM` retains only a runtime mirror outside its serialized POD/object
  payload, so map, save, temp-item, asset, and command-journal versions do not
  change.
- `CampaignEventQueue` moves strategic-event allocation, ordering, stable
  identity, capacity, replacement, and destruction into `EngineRuntime`.
  Equal timestamps remain FIFO and legacy `STRATEGICEVENT` callers retain
  stable node addresses. The former `gpEventList` compatibility mirror has
  been deleted; established traversal code queries the runtime-owned head when
  it begins, so queue mutation cannot leave a duplicate pointer stale.
  Scheduling, deletion, reposting, processing traversal, and save restoration
  all mutate the runtime-owned queue. Its EVQ2 save
  section is bounded and loaded transactionally, so malformed or incomplete
  input cannot erase the active campaign.
- `CampaignEventService` projects that owned queue into bounded, pointer-free
  snapshots for packages and tools. Numeric type/callback values remain opaque
  for mods, and capture failures preserve the consumer's last complete view.
  Packages receive observation authority only; the node bridge is a host-side
  compatibility surface rather than a package ABI.
- `AudioGroupService` binds new audio playback to package identity and logical
  groups above the existing platform output. Assets are normalized, playbacks
  are bounded and inspectable, packages cannot control another owner's sounds,
  and rollback or shutdown stops everything they still own. Legacy JA2 callers
  retain their `Sound*` signatures and handle semantics through a bounded
  gateway into the same `AudioOutput`; raw mixer handles cannot escape the
  legacy platform adapter.
- `PackageTaskQueue` is the live bounded main-thread deferral path for package
  callbacks. Each frame drains only work that was already queued, exceptions
  become fault records, recursive scheduling waits for a later frame, and
  rollback or deactivation cancels callbacks before package state is released.
- `PackageResourceUsageSnapshot` joins the engine's ownership records into one
  deterministic per-package view: localization and definition counts/bytes,
  entity identities, audio playback, deferred work, and random-stream use. It
  also reports totals and any invariant-breaking unattributed record, giving
  tooling evidence for future per-package quotas and legacy-code retirement.
  A full diagnostic capture now takes each owned snapshot once and reuses it
  for resource accounting and the compatibility fingerprint; package,
  dependency, resource, and fingerprint joins use indexed identities.
- `PackageRandomSource` exposes a versioned, value-only checkpoint of its
  package identity and every named stream's generator state/counter. Restore
  validates identity, bounds, and uniqueness before an allocation-safe swap;
  exhausted counters fail explicitly instead of wrapping deterministic history.
- `PackageLifecycle` advances package configuration, content loading, and
  runtime startup as one engine-owned transaction. JA2 retains its established
  loading boundaries, while a failed later phase now unwinds every earlier
  phase automatically. Initialization cancellation uses the same structured
  reverse-order rollback without deactivating packages, so a corrected startup
  can retry the active package set. Final shutdown rolls back once before
  package deactivation and reports callback failures separately.
- `RuntimeSession` owns the application lifecycle state and is the live gateway
  for package bootstrap and shutdown. Established JA2 loading boundaries still
  advance phases at the same points. Running requires all three bootstrap
  phases, Stopped requires a successful package shutdown, and cancellation
  cannot discard completed phases. Existing boolean transition methods remain
  compatibility wrappers over structured `try*` results.
- JA25 tactical, strategic-AI, and update modules are compiled into every game
  host as the first campaign-identity extraction slice. Shared quest and fact
  vocabularies retain their established numeric slots through campaign-named
  aliases, so this does not rewrite maps, XML, Lua, or other game data. Campaign
  startup, UB option loading, multiplayer intro policy, and UB cinematic-name
  registration now select behavior from `GameCapabilities`; the separate JA2,
  UB, and editor executables still provide the same defaults while remaining
  preprocessor branches are migrated incrementally. The architecture check
  prevents the dedicated modules and migrated composition callers from
  regaining a `JA2UB` build guard.
- The common application shell now selects campaign content and tactical flow
  through the value-only `CampaignApplicationPolicy`. Rules content loading
  chooses the established MercStartingGear, profile/opinion, merchant, and
  enemy-deployment files at runtime; tactical entry and frame handling choose
  meanwhile, JA25 strategic-AI, power-generator, sector-notification, and
  helicopter-crash hooks the same way. Underground loading screens retain the
  distinct Arulco mine/cave mapping and UB tunnel/stair/complex mapping without
  a compiled branch. The main-menu reinitialization and common game-start
  paths also use the policy for the only two production UB-options loads,
  preserving rebel-command settings before the optional UB load and tactical
  visibility-range initialization after it. Both campaigns' XML path constants
  and four alternative dealer inventory buffers are emitted in every host.
  `CampaignDealerPolicy` now separates semantic dealer identities from their
  raw persisted positions:
  it resolves both complete rosters, including the different meanings of slots
  5-18, while the 19 original slots, Tina at 19, the first extension at 20, and
  the total 80-slot save/XML layout remain unchanged. Dealer restocking,
  simulated sales, repairs, death handling, inventory routing, and shopkeeper
  quotes, pricing, transactions, and quest facts select the active roster at
  runtime. Dedicated data-free tests exercise the application and dealer policy
  decisions, and architecture CI prevents these migrated sources from regaining
  `JA2UB` or raw campaign-colliding dealer aliases. This changes no data
  filename, raw item/dealer record, loading-screen ID, save record, map, XML,
  Lua, or package format.
- Tactical meanwhile-scene follow-through now uses the same value-only
  `CampaignApplicationPolicy`. Arulco keeps dynamic-dialogue and martial-idle
  suppression, the Elliot/queen response, death-sound suppression, forced
  melee hits, and radar-map suppression while its scene state is active. UB
  keeps the exact no-meanwhile alternatives, with every converted
  `AreInMeanwhile()` call behind a left-hand `hasMeanwhileScenes()` gate.
  All eight former `JA2UB` guards across `DynamicDialogue.cpp`,
  `Soldier Ani.cpp`, `Weapons.cpp`, and `Radar Screen.cpp` are gone.
  Dependency-free truth tables pin both campaign paths and probe gating;
  architecture CI prevents the guards or ungated converted calls from
  returning. RNG, animation and dialogue order, records, saves, and artwork
  remain unchanged.
- Campaign progress and its scientist-AWOL threshold event now use the
  value-only `CampaignProgressPolicy`. Arulco keeps editor suppression, its
  complete mine/kills/control/visited calculation, modifiers, and Madlab
  meanwhile trigger. UB keeps the effective signed `INT8` strategic-sector
  lookup exactly, including the established 50-percent fallback for later
  surface-sector constants outside that key domain. The UB-only strategic-AI
  probe and Arulco-only Madlab threshold read are behind left-hand runtime
  campaign gates. The first three former `JA2UB` guards in
  `Tactical/Campaign.cpp` are gone through this progress policy.
  `CampaignLaptopCommunicationsPolicy` now owns the remaining unhired-A.I.M.
  death and delayed M.E.R.C.-level email content. Arulco retains death record
  206 and its XML/legacy level-up identities, including byte wrapping and the
  special 165-168 selectors; UB retains its laptop/death-option conditions,
  Arulco-catalog substitution tag, and no-level-up behavior. UB configuration
  reads remain behind the runtime UB gate, while UB returns before Arulco XML,
  profile, and Speck probes. All six former `JA2UB` guards are gone from
  `Tactical/Campaign.cpp` without changing the death counter, strategic-event
  delay, email send time, IDs, saves, maps, XML, or progression tuning.
- Quest/fact campaign decisions now use the value-only
  `CampaignQuestPolicy`. Arulco keeps all twelve campaign-gated fact
  evaluations, the 25-point kill-Deidranna reward, deliver-letter startup, and
  POW state handling. UB keeps those fact slots unchanged, the 4-point reward,
  destroy-missiles startup, no POW processing, and the exact fix-laptop
  completion effects and order. The runtime campaign test remains left of the
  quest and typed laptop-option probes. Thus all sixteen direct
  campaign-identity checks in `Strategic/Quests.cpp` and its raw option read
  are retired while effects and state stay in their established source. A
  lazy application bridge resolves the policy at each former campaign check;
  it does not initialize `GameContext` eagerly for unrelated fact cases or
  ahead of established quest effects.
  Dependency-free truth tables cover both editor hosts, every Boolean
  short-circuit combination, unchanged fact values, rewards, initial quests,
  laptop effects, and POW support; architecture CI pins the single bridge,
  all sixteen lookup sites, twelve fact gates, effect order, and zero raw
  identity/option reads.
- JA25 new-gun dialogue now uses the value-only `CampaignGunCommentPolicy` in
  both tactical item paths. UB keeps the ground-pickup path's raw nonzero
  world-item index and `TRUE` source flag, including `ITEM_PICKUP_SELECTION`
  (31000) and `ITEM_PICKUP_ACTION_ALL` (32000), and the inventory-placement
  path's pre-placement `pObj->usItem`
  read with a `FALSE` source flag. Arulco gates both routes before either
  comment argument is evaluated or its dialogue effect is called. All five
  former `JA2UB` guards in
  `Tactical/Handle Items.cpp` and `Tactical/Items.cpp` are gone, including the
  two include guards and unused local; dependency-free truth tables, all-host
  syntax coverage, and architecture CI pin input identity, ordering, and
  short-circuiting without changing item IDs, quotes, saves, or content.
- NPC script loading and tactical-AI campaign choices now use the value-only
  `CampaignNpcPolicy`. Arulco retains the PETER/ALBERTO/CARLO-to-Herve fallback
  at the head of its quote-file else-chain, meanwhile quote overrides, the
  pre-version-92 Auntie repair, and both enemy-surrender offer paths. UB retains
  its historically independent general quote-routing pass, direct files for
  the exact twelve UB NPC profiles, and Morris's pending hurt-player turn quote.
  Each campaign gate remains left of the other campaign's profile/save,
  meanwhile, quest, and team probes. All eight former `JA2UB` guards across
  `NPC.cpp`, `AIMain.cpp`, and `DecideAction.cpp` are gone; dependency-free
  truth tables, live-capability headless coverage, all-host syntax checks, and
  architecture CI pin the branch shape and short-circuiting without changing
  NPC files, records, quests, quotes, saves, or AI condition order.
- Lua global initialization now selects through the value-only
  `CampaignLuaGlobalPolicy`. The always-present arrival alias reads only the
  active campaign's source value. UB retains exactly 92 guarded push/set pairs
  in the established order and with the established integer/boolean push
  types: 91 expose UB-only names and one repeats the common `difficultyLevel`
  write at its legacy early position. Arulco retains the common write and the
  other 91 names' absence. Every push/set pair and all 34 executable initializer
  calls are unchanged, preserving Lua stack balance, names, values, and error
  behavior. Five textual calls remain only in disabled legacy block comments.
  All five former `JA2UB` guards in `Strategic/Luaglobal.cpp` are
  gone; dependency-free truth tables, live-capability headless coverage,
  all-host syntax checks, and an exact 92-entry export ratchet pin the boundary.
- Tactical door behavior now selects through the value-only
  `CampaignDoorPolicy`. The common implementation preserves Arulco's
  boot-door AP charge, ordinary force attempt, and failed-unlock curse
  opportunity, while preserving UB's open-door AP charge, tunnel quote
  interception, and forced-gate strategic flag. All eight former `JA2UB`
  branches in `Handle Doors.cpp` are gone; a data-free policy test exercises
  both paths and architecture CI prevents their return. The adjoining door
  menu now follows the same live policy for cancel, open, explosive, and
  crowbar actions. Arulco keeps its calculated open/bomb AP costs and never
  evaluates the UB tunnel callback; UB keeps its fixed AP costs and exact
  quote-consumes-action behavior. All five former guards in `Interface.cpp`
  are gone.
- Tactical scenario coordinates and decisions now cross the application
  boundary as `CampaignTacticalScenarioContent` and the value-only
  `CampaignTacticalScenarioPolicy`. The legacy UB configuration adapter
  projects fan and missile sectors, all nine fan grids, the two depth-one
  tunnel alternatives, the fortified-door sector, and distinct surface and
  underground mine targets. Sector coordinates retain their legacy unsigned
  32-bit domain, and signed world coordinates use the same modulo projection
  as the former comparisons, including negative sentinels.
  `Explosion Control.cpp` has no direct campaign
  selector or UB-option read; the mine block in `Interface Dialogue.cpp`
  likewise receives only typed values. Arulco exits before the adapter is
  evaluated. UB preserves exact dialogue, save-flag, map-temp, rendering, and
  movement-cost effect order. The save-restored tunnel-enemy option stays a
  separate live read rather than entering the content snapshot. A data-free
  sentinel test covers every typed coordinate/grid and both live option states;
  at that milestone architecture CI reduced the executable raw-selector
  inventory to 114 sites (109 live-context calls, four cached-campaign
  comparisons, and one active-package capability leaf) and the raw UB-option
  inventory to 33 consumer files; the strategic slice below advances the
  option-occurrence and wrapper-call ratchets again.
- The contiguous UB sector script in `Strategic/strategicmap.cpp` now consumes
  `CampaignStrategicSectorScriptContent` through the value-only
  `CampaignStrategicSectorScriptPolicy`. Its adapter reuses the tactical fan,
  missile, and fortified-door sectors and projects the other 41 immutable
  fields once into a fresh invocation-owned value. Six raw campaign wrappers
  and all 126 direct option reads are gone from the bounded block. The laptop
  switch stays a separate live helper behind its original quest/fixed-state
  short circuit. Sentinel tests and lexical ratchets pin quote/email and map-
  effect ordering, the literal fallback, the legacy X-as-Z comparison, money
  and difficulty order, door grid, roof self-move aliases, and repeated time
  reads. The strategic helper now has 20 unrelated callers, while the global
  inventory remains 114 raw selector sites (109 live-context, four cached-
  campaign, one active-package) because those wrapper callers share one
  underlying context selector. The UB boundary now has 316 executable/318 raw
  external option occurrences across 33 consumer files.
- JA25's built-in-versus-custom strategic-AI origin now uses the value-only
  `CampaignStrategicAiScenarioPolicy`. It is deliberately independent of
  `GameCampaign`: runtime campaign routing still keeps Arulco left of the live
  UB adapter, while one origin read inside each of 15 JA25 functions selects
  built-in sector-AI behavior, custom strategic state, or neither for a
  noncanonical saved byte. The H8 warning chooses the built-in H9 record or the
  default-arrival strategic record without evaluating the other source. The
  complex-history path likewise preserves its built-in K15 record, custom
  `SectorInfo` plus depth-one test, and source-before-player-probe order.
  Thirteen other built-in-only gates retain their exact no-op, sentinel,
  untouched-output, and saved-flag behavior outside origin one.
  `ub_config.cpp` owns the sole live getter/setter pair. Configuration still
  defaults the legacy byte to one, and the unchanged `BOOLEAN` save slot
  round-trips all 256 byte values before the common JA25 strategic section is
  loaded. The resulting UB boundary has 297 executable/299 raw external option
  occurrences across the same 33 consumers and 561 executable/563 raw total
  occurrences across the same 35 files.
- The strategic map screen now selects campaign behavior through the
  value-only `CampaignMapScreenPolicy`. Arulco keeps its meanwhile-scene
  polling; UB keeps Jerry Milo's initial and full-load scheduling, quote pump,
  no-mercenary and time-compression guidance, custom-map regeneration,
  strategic-AI update, and delayed helicopter-crash loss message. All twelve
  former `JA2UB` branches in `mapscreen.cpp` are gone; dependency-free truth
  tables exercise both campaigns and architecture CI prevents their return.
  The strategic map shell now uses that policy for contested San Mona,
  UB loss dialogue, configurable border buttons, pre-battle auto-resolve, and
  helicopter-landing meanwhile scenes. Initial Enrico congratulations mail is
  selected by `CampaignLaptopCommunicationsPolicy`, and the UB-only globals
  remain behind left-hand runtime gates. The nine former guards across the
  four shell implementations and map header are gone. The map-bottom
  availability and exit functions now use the same value policy at all four
  former raw selectors. Arulco alone polls pending meanwhile state and rejects
  the UB intro destination; UB alone reads initial-sector entry state before
  asking Jerry for time-compression permission and permits that intro exit.
  Generic early returns, main-menu precedence, and the sector-before-Jerry
  probe order are pinned by bounded lexical checks and dependency-free probe
  tests. At that milestone the executable raw-selector inventory was 110 sites
  across 33 files: 105 live-context calls, four cached-campaign comparisons,
  and one active-package capability leaf.
- `ExecuteStrategicEvent` now routes its complete campaign-specific callback
  set through the value-only `CampaignStrategicEventPolicy`. Its fourteen
  typed event kinds form an exhaustive 9-Arulco/5-UB partition. Campaign
  ownership stays left of M.E.R.C.'s live day-one option, UB's live initial-
  sector attack option, the Arulco battle-delay probe, and every callback
  effect. The dispatcher still owns those options, probes, early returns, and
  effects; the policy owns only the immutable route table. Dependency-free
  truth tables exercise both campaigns, editor composition, every event kind,
  and rejected-probe behavior. Bounded comment/string-aware source ratchets
  pin the fourteen case associations and their effect order. The executable
  raw-selector inventory is now 109 sites across 32 files: 104 live-context
  calls, four cached-campaign comparisons, and one active-package capability
  leaf. UB-option baselines remain unchanged.
- The final seven `JA2UB` guards in the five Strategic gameplay sources now
  route through the value-only `CampaignStrategicContentPolicy`. Its closed
  six-effect vocabulary owns only campaign selection: first-battle town
  loyalty, creature-release meanwhile publication and debug reset, the Enrico
  progress-email cycle, militia continuation dialogue, and Speck's employee-
  death reaction remain in their established implementations. Arulco keeps
  every effect; UB short-circuits each before its campaign-specific probes or
  writes. Common first-battle facts and sector publication, creature quest
  initialization, current/highest progress reads, militia continuation state,
  daily sector reset, and buddy comments retain their exact order. Nine
  campaign-qualified Enrico record/length pairs make Arulco's established
  Email.edt content available in every host and static-assert against the
  original aliases. The Speck declaration is likewise compiled everywhere and
  its implementation remains in the common Laptop source partition. The
  dependency-free test exhausts both campaigns, both editor compositions, all
  six routes, every Boolean probe combination, early-return behavior, and
  effect traces; bounded source ratchets keep all five callers guard-free.
- Both application bootstrap entry points now gate their sole
  `LoadGameUBOptions` effects through
  `CampaignApplicationPolicy::shouldLoadUnfinishedBusinessOptions()`. Arulco
  skips the effect and UB performs it once; both retain rebel-command settings
  before the decision and tactical visibility-range initialization afterward.
  Dependency-free traces and bounded lexical checks pin those effects and
  their order. The executable raw-selector inventory is now 107 sites across
  30 files: 102 live-context calls, four cached-campaign comparisons, and one
  active-package capability leaf. UB-option occurrence baselines remain
  unchanged.
- Mercenary hiring and initial-sector setup now consume
  `CampaignMercenaryArrivalContent`, a fresh invocation-owned value containing
  both exact seven-entry helicopter arrays and the six arrival/Jerry switches
  and grids used by `Tactical/Merc Hiring.cpp`. The narrow read-through adapter
  in `ub_config.cpp` is the only projection from the mutable legacy option
  record. `HireMerc`, `MercArrivesCallback`, helicopter initialization, Jerry
  profile initialization, and Jerry's initial-sector update all keep the live
  campaign decision left of that adapter. The current-sector and off-screen
  callback branches are mutually exclusive and each take one fresh value at
  its former option-read point. Repeated InJerry, JerryGridNo, helicopter, and
  laptop decisions within that invocation intentionally use the same frozen
  projection across intervening actor, quest, and random effects; a later
  invocation refreshes it. Future mutations remain separate `ub_config`-owned
  APIs rather than exposing the legacy record. This also removes the two eager
  UB reads that previously occurred while evaluating `usesGroundArrival` and
  `shouldStartArrivalHelicopter` arguments in Arulco. The first-crash flag,
  arrival-time and insertion decisions, full grid-before-time copy order,
  initial ownership writes, Jerry lookup/null return, laptop quest, random
  get-up/animation samples, visibility updates, and interface lock retain their
  established order. `Merc Hiring.cpp` has no direct option read and no direct
  campaign selector. Dependency-free traces cover both campaigns, every
  scalar branch, fresh reads, all fourteen array positions, early
  returns, and effect order; bounded source checks pin the production wiring.
  The executable raw-selector inventory is now 104 sites across 29 files: 99
  live-context calls, four cached-campaign comparisons, and one active-package
  capability leaf. At that snapshot the UB boundary was 268 executable/270 raw external
  option occurrences across 32 consumers and 552 executable/554 raw total
  occurrences across 34 files.
- `Strategic/LuaInitNPCs.cpp` now compiles its exact 40 formerly guarded UB
  callback definitions, declarations, and required JA25 dependencies in every
  host, and has no remaining `JA2UB` guard. `IniFunction` retains all
  40 + 2 + 28 public-name/function mappings at their original three positions,
  but reads one fresh value-only `CampaignLuaGlobalPolicy` immediately after
  `InitMercFace`, caches one registration decision, and reuses it across all
  three direct gates. Arulco exports none of those names; UB exports all 70 in
  the established order. Editor state is orthogonal and unknown campaign
  values fail closed. The 512 common registrations, exact 34 live callers,
  two `bQuests` gates, and overwrite order of four duplicate common names are
  unchanged.
  A dependency-free fake registrar pins the 70 unique names, 42 callbacks,
  28 compatibility alias pairs, late single read, and invocation freeze and
  refresh; source ratchets pin the complete 582-entry sequence. Fourteen
  arrival-setting callbacks keep their exact Lua argument-count checks,
  integer/Boolean conversions, and return counts while eight typed semantic
  APIs move all sixteen direct `gGameUBOptions` writes into `ub_config.cpp`.
  A strong seven-slot enum owns the helicopter array. Jerry's dependency-free
  mutation plan preserves positive requested grids, negative fallback 15943,
  and zero grid preservation independently of its enabled-state update. No
  mutator exposes the legacy record, returns a reference, or accepts a generic
  field selector. The two default-arrival branches take a fresh value-only
  `CampaignLuaGlobalPolicy` at their original points: Arulco still avoids the
  JA25 mirror and owns fallback 9,1, while UB mirrors valid input and owns
  fallback 7,8. The selector ratchet remains 104 sites across 29 files. The UB
  boundary is now 252 executable/254 raw external occurrences across 31
  consumers and 552 executable/554 raw total occurrences across 33 files.
  The campaign compile-guard baseline is now 28 conditionals across 13 files,
  with zero remaining in Strategic.
- Full-engine multiplayer hosting now routes both GUI and headless PvP hosts
  through `MP_CONNECT_SCREEN`, establishing the listener, transitional
  self-client, and canonical settings before `InitNewGame()`. The dedicated
  command line distinguishes `pvp` from `coop` and never aliases co-op to
  legacy `GAME_TYPE=2`. Co-op startup acquires its campaign lease, precreates
  fixed empty save-scratch entries, installs its private writable profile and
  manifest-bound simulation RNG before VFS discovery. SGP then starts
  `InitializePackageBoundary`, a distinct rollback-safe
  `InitializeCoopContentManifestBoundary`, `InitializeLegacyContentBoundary`,
  and `InitializeGameBoundary` in that exact order. The manifest boundary
  captures and caches installed-content identity after package mounting and
  before legacy cache writes; a failure unwinds the active package subsystem.
  It validates and counts every occurrence before omitting exclusive VFS
  runtime directories, the separately allowlisted exact root-level
  `Strategic Decisions.txt` and `DebugMessage.txt` logger outputs, and the
  files an operating system adds to folders by itself
  (`.DS_Store`, `Thumbs.db`, `desktop.ini`, `.directory`, `._*`), accepts
  case-only spellings across different read-only layers as normalized overlays
  selected by the smallest layer, and rejects
  same-layer ambiguity/duplicates or any remaining writable shadow. Late open
  consumes the cached digest without VFS recomputation, binds the runtime
  fingerprint, and opens the A/B store. Resume materializes the selected
  checkpoint into the precreated scratch entry only after that identity/open
  succeeds and before the legacy save load begins. Both co-op modes
  bypass the ordinary `InitMainMenu` transition during INIT: the dedicated process reaches
  its stage-four campaign-entry request and the passive client reaches its
  worldless screen before a pending main-menu transition can commit. The
  dedicated new-campaign branch alone runs `InitGameOptions()` immediately
  before `InitNewGame(FALSE)` because a bypassed settings screen otherwise
  leaves invalid zero difficulty and squad capacity. The canonical defaults are
  installed difficulty 2 and a six-actor squad; resume retains checkpointed
  options. The live listener
  admits and transport-binds permissionless peers on the configurable
  `--dedicated-coop-bind`/`--dedicated-coop-port` endpoint, defaulting to
  private loopback `127.0.0.1:60005`; LAN hosting requires an explicit reachable
  bind. OS-CSPRNG session epochs and bearer credentials do not turn
  the plaintext transport into user authentication. Periodic and final strategic
  checkpoints stop the listener and require the command host and tactical
  server to drain before saving. The late tactical composition registers a
  value-only execution host on the runtime message bus, keeps legacy live-state
  inspection in a separate adapter, gates actor ACLs on exact baseline ACKs,
  publishes committed observer deltas before terminal receipts, and restarts
  transport across world generations. SGP's final equal-priority subsystem
  entry detaches the runtime-message sink before the game entry destroys
  `GameContext`; an exceptional `DispatchInProgress` result stops transport and
  intentionally leaks the still-live composition rather than freeing an active
  callback target. The authoritative server path uses global co-op protocol v1
  and is wired through campaign sync and fourteen tactical intents: move, face,
  stance, stop, end turn, exact-target aimed single-shot firearm attack, and
  selected-actor reload, plus synchronous visible adjacent-door open/close and
  exact-serial interrupt pass, native adjacent teammate first-aid initiation,
  a bounded same-actor inventory slot swap, same-owner whole-stack transfer,
  exact-tile ordinary ground pickup into an empty pocket, and ordinary
  whole-stack pocket drop onto clear empty ground.
  First aid requires an already equipped usable medical kit and a distinct
  wounded teammate; authority revalidates exact identity, native adjacency and
  obstruction, skill, service, kit, and AP before starting treatment. Applied
  proves initiation, not completed bandaging. Public medical state includes
  bleeding, usable equipped hand-kit points and native providing/receiving
  activity with an optional exact published patient identity. Owner-only inventory summaries
  support equipping/unequipping complete ordinary carried stacks through one
  retained native command. Same-owner giving moves a whole ordinary stack into an
  empty supported hand/pocket on a conscious nearby human merc. Both private
  revisions must have been sent to that owner; both pending replacements precede
  terminal receipts. Changed assignments defer while native commands are pending.
  Native transfer repeats both actors' pose/object/turn proofs, distance/LOS and
  capacity, requiring 3 AP each in combat and charging 2 AP each after placement.
  The passive inventory's `G` recipient flow retains choices only, with no local
  inventory mutation. Attachments, active LBE graphs, partial moves, cross-owner
  transfers, self-treatment, surgery, and auto-bandaging are not added. Precise
  scope and current verification are tracked in [COOP_COMPLETION.md](COOP_COMPLETION.md).
  Reload is a zero-payload client request; the main-thread
  bridge prepares an exact `ReloadWeaponCommand`, and the executor revalidates
  live weapon, ammunition/chamber, action points, and native `AutoReload` policy.
  The attack executor revalidates live identity, target position, turn/interrupt,
  visibility, hand weapon/ammunition, aim, and action-point state and commits a
  local-only fire event. The six reused legacy shapes—end turn, move, face,
  stance, stop, and reload—carry
  `TacticalCommandAuthorityPolicy::DedicatedCoop`; only `NetworkPeer` or
  `Replay` may carry it. Simulation-command journal wire v1 preserves the
  policy when playback substitutes Replay provenance. Their execution repeats
  live-world and controllable on-foot actor validation plus, in combat, the
  player-turn/no-pending-action gate. Resolving interrupts block input; active
  player interrupts permit actions only by eligible actors, reject ordinary end
  turn, and bind each pass vote to the actor incarnation and interrupt serial.
  The final eligible vote resumes native flow, while AI interrupts remain under
  native AI control. Outside that phase, end turn rechecks its exact next team
  and reload repeats its stricter weapon/ammunition/chamber/AP
  resolver. Default `Legacy` commands retain established replica and system
  semantics, while aimed fire remains on its strict synchronization-source
  resolver. The server also enforces one pending command per peer before
  replication, reservation, or gameplay. Exact-next pipelining receives a
  non-consuming `InvalidCommandSequence` and can retry after the earlier
  terminal result without cursor drift. By contrast,
  `AuthoritySequenceExhausted` reason 20 consumes the peer cursor; the server
  remains live long enough to flush that terminal receipt, and the client
  retains its exact history/cursor before failing and closing.

  Protocol v3 also adds authenticated voluntary self-retirement. Its 24-byte
  request carries only version, epoch, and request ID, so the transport binding
  resolves the caller's own identity and there is no selectable victim. The
  admission registry preflights one of 64 same-epoch tombstone slots, then marks
  the peer Pending and closes gameplay authority while retaining transport
  authentication. The listener freezes admission, tactical, and campaign input
  globally and discards both inbound FIFOs; the runtime waits only for locally
  authorized command correlations, inbox entries, receipts, cancellations, and
  tracked commands to drain. It copies the bearer into the retired tombstone and
  releases the seat before a truthful best-effort 48-byte result can be sent.
  Exact pending/complete replay is idempotent, an authenticated reconnect
  distinguishes `CredentialRetirementPending` from `CredentialRetired`, and a
  wrong token still reveals only `InvalidReconnectToken`.

  Admission then stops and reconciles all network mappings to Offline before
  stable compaction removes only the retiree's replication, command, ACL,
  authority-sequence, campaign Ready, and world-participant records. Surviving
  cursors, receipt history, and replication state remain exact; assignments are
  republished behind fresh baselines. Full-roster coverage proves four seats
  compact to three and a distinct fifth identity takes the freed slot with
  command cursor one. Ordinary disconnect still preserves ownership, while
  operator eviction and transfer remain unimplemented.

  The exact untouched initial
  campaign receives the four cheapest eligible healthy A.I.M. profiles by
  charge/profile ID as normal seven-day hires, then a durable roster/arrival-
  event checkpoint before the ordinary first-arrival machinery launches the
  configured hostile encounter for four campaign-ready peers or, after a
  bounded gather grace, at least one; all four actors must become controllable
  within two minutes. An initial-state resume either accepts
  the exact prepared in-transit roster/event shape without rehiring or applies
  the same one-time bootstrap to an exact empty checkpoint. A cold non-initial
  strategic checkpoint with at least one valid live on-foot squad mercenary
  resumes byte-preserved at entry, then starts admission/campaign sync without
  starter mutation. It enters the canonical hostile sector occupied by such an
  actor after a peer becomes campaign-ready; peaceful-only established campaigns
  remain connected and worldless in `StrategicIdle`. Vehicle bodies, drivers,
  passengers, vehicle-duty assignments, and other non-squad duties are excluded
  consistently from sector selection, controllable-actor counting, and the live
  tactical ACL. Ambiguous or partial initial shapes fail closed.

  An automatically entered hostile world arms one process-local post-combat
  return; a possibly stale serialized victory flag is never sufficient alone.
  The first committed trigger requires exact victory plus drained combat actions, interrupts,
  projectiles/explosions, dialogue/trigger work, autoresolve/meanwhile/traversal,
  auto-bandage, boxing, save/load, and UI/custom timers. It immediately stops
  admission, reconciles both Ready sets away, and discards inbound work so ACK or
  intent traffic cannot starve return. A pure three-way recheck restores
  `Playable` plus same-epoch admission if evidence regresses, waits if stable
  evidence lacks the fresh assignment/receipt/replication boundary, and calls the
  dedicated strategic unload wrapper only when both are true. That wrapper bypasses only the occupied-player guard while reusing the
  normal sector-temp/`HandleDefiniteUnloadingOfWorld`/`TrashWorld`/world-
  notification tail. Native teardown owns tactical-only temporary schedules;
  the required cold checkpoint verifies that none survive. Admission remains
  held through command-host/server world drain and the deferred `MAP_SCREEN`
  transition. That checkpoint then supersedes campaign sync before admission
  reopens in the same epoch. Dedicated co-op victory paths also suppress
  interactive auto-bandage prompts.

  The passive client is also composed into normal `JA2`. After SDL but before
  random, `GameContext`, and VFS initialization, it obtains the one-shot server
  descriptor, leases private scratch/profile storage, and installs the exact
  campaign seed. After exact outer campaign-identity validation, restart
  atomically quarantines every nonempty disposable client VFS profile to a
  strict private `profile.orphan.<pid>.<seq>` sibling, requires a freshly empty
  replacement, and recreates only its two scratch files. `Temp`, `ShadeTables`,
  settings, and prior load output are disposable; reconnect/retired evidence
  remains in the held parent, and old quarantine siblings are legal only with
  the identity record. Its separate post-package, pre-legacy manifest subsystem
  captures, descriptor-verifies, and caches installed-content identity; late
  composition open reuses that digest and verifies the runtime fingerprint
  without re-enumerating the VFS. The passive client bypasses `INTRO_SCREEN`
  and enters INIT state zero directly, so its INIT-only frame policy cannot loop
  before `InitializeJA2` opens live transport. It then loads a private 224-byte canonical bootstrap +
  `AdmissionAck` + SHA-256 reconnect record outside the mounted profile: an exact
  same-epoch bearer is restored before connect, an epoch-only stale record is
  erased, and corruption/unsafe storage/non-epoch binding mismatch fails closed.
  Atomic private staging publishes accepted credentials synchronously before ACK;
  the live hello is preflight-epoch-pinned before any admission request. An
  already admitted durable same-epoch bearer may retry without an
  attempt cap through intentional admission blackout, with a saturating unsigned
  counter. Never-admitted credential-less startup remains limited to eight
  attempts, and epoch mismatch fails closed.

  The worldless UI exposes retirement only through a two-step `L` gesture:
  key-down, physical release, then a later second key-down inside a bounded
  window. Repeats cannot confirm, other commands/mode changes cancel, and both
  screen states drain their complete input FIFO. The client publishes the
  request ID in RAM before sending and, after a same-process disconnect, sends
  its normal reconnect ACK before replaying that exact leave request rather
  than resuming gameplay. A lost direct result converges through the
  bearer-authenticated Pending/Retired admission reasons.

  After committed success, the core atomically renames the exact private
  224-byte bearer to `client-reconnect-credential.retired` before it clears the
  credential, enters clean `Retired`, or closes the socket. The no-replace
  marker is idempotent and terminal at startup before network composition, even
  across epoch changes; corrupt, unsafe, or simultaneous active/retired evidence
  fails closed. The explicit narrow combined-failure boundary is earlier: if
  the server commits, marker storage fails before rename so the active `.bin`
  remains, and the server independently rolls epoch before convergence, late
  verified startup may classify that record `StaleSession`, erase it, and fresh-
  admit. Same-epoch remains fail-closed, and cross-epoch terminality begins only
  when `.retired` publishes.

  It then
  connects the real SDL3_net adapter, hash-verifies and
  atomically commits the transferred checkpoint, cold-loads it, and gates all
  tactical publication on campaign Ready. Dedicated cold loading holds
  `ScopedSavedGameFaceReconstruction` over the complete synchronous load, so
  reconstructed soldier/static-NPC faces use profile presentation timing and
  consume no canonical RNG; ordinary face creation retains all three legacy
  draws. Strategic AI uses `StrategicAILoadPolicy::DedicatedExactRestore`:
  current SAI save v29 bypasses compatibility and repair gameplay, and a stale
  version is rejected. Interactive loads retain their repair policy. The
  generic SdlNet peer keeps a
  256 KiB/s sustained inbound rate and a 1 MiB burst;
  `SdlNetInboundMessageBudget` is settable only before `Start()` and capped at
  32 MiB/s and 4 MiB. Only a full-engine client with a non-null campaign sink
  selects that maximum profile, while bootstrap/core-only/legacy peers retain
  strict defaults. Its static bound covers one campaign window at 144 FPS, and
  the production E2E transfers an exact 11,796,517-byte checkpoint twice,
  193 chunks per transfer, at 7 ms pacing. Tactical snapshot wire v1 supplies
  exact dimensions, the path-safe exact loaded-map asset basename, canonical
  hostility, the visible-door projection, the
  public `commandsBlocked` bool, compact interrupt phase/serial, per-actor
  interrupt-action eligibility, and five bounded 12-byte combat-equipment
  records: primary hand, secondary hand, helmet, vest, and legs. Each record
  captures only the first object's item ID, stack count, and condition. For an
  ammunition-bearing hand object it also captures loaded-ammunition item/count,
  signed ammunition condition (including a negative jam state), and chambered
  state; those fields stay canonical zero for ordinary equipment. The adapter
  exposes no native interrupt list or hidden interrupter. Delta wire v1 carries
  ambient-light changes, coalesced full actor updates, door changes, and
  same-serial interrupt-phase changes, while
  older snapshot layouts are rejected rather than inferred. Its separate passive game-
  loop branch skips JA2 clocks, frame simulation, package dispatch, messages,
  commands, observer, and AI. `INIT_SCREEN` renders a worldless committed
  sector/turn view with an exact-dimension logical isometric diamond, friendly
  actor markers, and an actor table fallback. Authority capture retains every
  player-team actor but includes a non-player actor only for exact player-team
  public `SEEN_CURRENTLY` knowledge; loss/reacquisition produces actor-left/
  actor-entered deltas. Outside modals, Up/Down/Left/Right submit allocation-free
  exact-grid isometric moves with row/column deltas -1/-1, +1/+1, +1/-1, and
  -1/+1 respectively. Both grids are dimension-bounded and the replica is not
  predicted. Tab or `]` selects the next assigned actor, `[` selects the
  previous, and `M` retains numeric-grid entry. The controls produce all ten
  typed intents, including bounded opposing-actor/aim selection and selected-
  actor reload without speculative AP spend or damage; `T` ends an ordinary
  turn or passes the selected actor's active interrupt. `commandsBlocked`
  disables every input action and closes move/fire/door modals. `D` opens a modal projected-
  door selector; Up/Down/Tab cycle, Enter sends the exact inverse open state,
  and Esc cancels without local mutation. A campaign-ready late peer joins the active grow-only
  participant set only after command, receipt, and replication obligations drain;
  fresh assignment baselines must be ACKed before its ACL opens, while disconnect
  preserves ownership. A real-socket end-to-end test destroys/recreates the
  client composition, restores the same identity without a second issuance, and
  reaches Move, aimed fire, reload, and exact-serial interrupt pass, committed movement/AP/damage delta
  application, and their Applied receipts. It then proves commit-before-result,
  durable bearer retirement before clean socket stop, and removal of that peer
  from tactical state before world and epoch teardown.
  Snapshot-v1 records are exactly 314/148/7 bytes for header/actor/door. The
  header includes the authority's fixed-width, path-safe exact `.dat` map asset
  basename and ambient light; actors include five 12-byte combat-equipment
  records and a 44-byte render presentation followed by signed 16-bit bleeding
  and unsigned 16-bit equipped hand-kit points plus an eight-byte service
  descriptor, with a 617786-byte generic
  ceiling. Delta v1 permits 10243 generic events and its same-serial interrupt-phase
  turn event is
  exactly 43 bytes. Co-op limits are 256 actors, 1024 doors, and 2563 events,
  with baseline payload/envelope 45626/47238 and delta payload/envelope
  54109/54181 under 64 KiB.
  Intent wire v1 is bounded at 72+26=98 bytes, inner tactical wire is v1,
  both tactical-world services are 3.0, observer `DoorCapacityReached` is 12,
  and pointer-free door/pass commands use journal tags 33/34. First-aid
  intent kind 10 has a six-byte exact patient payload; `BeginFirstAidCommand`
  appends journal tag 35. Inventory swap kind 11 carries two slots and the
  private-view revision; its server-prepared command appends tag 36 and repeats
  exact actor/world/turn/pose/object/AP proofs. Transfer kind 12 carries an exact
  recipient identity, two slots and both private revisions in 26 bytes;
  `TransferInventoryItemCommand` uses journal tag 37. Pre-release, every co-op wire format is version 1;
  host and clients must run the identical build.

  The tactical wire retains same-connection replica recovery. The client keeps the
  last committed view immutable and disables input while sending an
  authenticated exact 88-byte self-only request for a delta-sequence gap,
  payload-checksum mismatch, state mismatch, replica rejection, invalid
  envelope, or baseline rejection. The server validates the last committed
  checkpoint across rotated replacement-baseline retries and retains the
  peer's admission, socket, identity, assignment, authoritative command cursor,
  pending commands, and receipt history. Its bounded connection-scoped proof
  ledger records only baselines and deltas successfully sent to transport.
  Exact late ACKs may advance committed recovery evidence without changing the
  current phase or staged send; monotonic send ordinals prevent equal-revision
  regression. A newly accepted resync request purges prior sent proofs after
  validating its committed checkpoint. Only the normal baseline ACK restores
  live replication; input remains frozen while a consumed outstanding command
  is causally incomplete. Exact cursor reconciliation clears only a command
  proven unconsumed by an unchanged cursor. Otherwise its lock survives
  baseline ACK until retained Queued and terminal receipts replay in that
  tactical world. A newer-world baseline adopts its authoritative cursor and
  retires the obsolete lock, leaving any late old-world receipt idempotent. A
  reconnect baseline waits behind a retained pending command, while same-
  connection resync remains baseline-eligible with that lock intact. Three
  failed replacement-baseline attempts close that connection. Reconnect remains
  necessary for transport recovery, but is no longer the only tactical-state
  recovery boundary. Focused and real-socket tests validate the implemented
  path.

  The native door authority revalidates visibility, cardinal adjacency, AP/BP,
  exact world/turn and actor/object fingerprints, and rejects stealth, lock/trap,
  busy/tin-can, animation, pending, and legacy-network states. It computes pure
  explicit-grid noise, preflights door status/graphic, swaps and verifies the
  partner, commits status plus `LEVELNODE`, recompiles movement, runs POW and
  flashlight maintenance, and returns before any AP/BP deduction or exactly one
  `OurNoise` plus sight/opponent-list/interrupt/AI update. Integrity failure
  latches the world with no points or noise and fails replication closed.

  This is a functional technical slice, not a full JA2 tactical client: the
  passive static-map and actor renderer does not provide the complete interactive
  tactical interface. The five-slot combat-equipment
  projection is not the future authorized, chunked full 55-slot inventory
  domain: reserve
  ammunition, remaining equipment-stack objects, attachments/LBE, other items,
  general structures, door lock/key/trap/
  asynchronous interaction, per-peer visibility, broader-combat replication,
  general strategic mission/session control, and public
  authentication/TLS remain open. The opt-in installed-data independent-process
  smoke is absent from default CTest and registers only when both absolute cache
  paths `JA2_COOP_INSTALLED_SMOKE_EXECUTABLE` and
  `JA2_COOP_INSTALLED_SMOKE_DATA_ROOT` are configured. On POSIX it uses
  free loopback ports and private temporary roots to prove create/Ready,
  independent same-root reconnect with a byte-identical 224-byte credential,
  then clean worldless final checkpoint/resume into one tactical world where two
  clients each commit a non-empty assigned baseline. Its separate bounded
  tactical deadline includes both client cold loads and starter-actor arrival.
  Active-world shutdown rejects its unsafe cold checkpoint as designed. The
  harness fingerprints installed inputs and cleans process groups and temporary
  state. Without the optional gameplay driver it submits no gameplay action.
  With that driver, explicit fire/reload/turn-cycle options add bounded native
  action certificates. The complete installed lifecycle passed the turn-cycle
  option on 2026-09-05: ordinary player turn 4 to 7 with one explicit interrupt
  pass. This pre-medical-binary result does not certify first aid or active-battle
  persistence; the [multiplayer evidence record](MULTIPLAYER_ARCHITECTURE.md#installed-turn-cycle-evidence)
  preserves the exact artifact path. A full playthrough and soak remain open.
  This removes the presentation-only campaign selector
  formerly used to choose an intro route. The raw-selector inventory is now 103
  sites across 28 files: 98 live-context calls, four cached-campaign
  comparisons, and one active-package capability leaf.
- Civilian tactical dialogue now selects through the value-only
  `CampaignCivilianQuotePolicy`. Every host emits both quote catalogues and
  dedicated civilian-group ranges. Arulco retains its surrender completion,
  enemy-action set, town loyalty, hints, miners, and all-purpose records; UB
  retains records 40-49, its narrower enemy-action set, and record 255 as its
  unavailable sentinel. The two legacy new-record markers stay explicitly
  qualified at 1029 and 1039, and the common arrays merely reserve the larger
  capacity; quote records, EDT files, and save layouts do not change. All six
  former `JA2UB` branches across `Civ Quotes.cpp` and `Civ Quotes.h` are gone.
- IMP activation and text selection now use the value-only
  `CampaignImpPolicy`. Arulco keeps XEP624 plus its new-laptop gate. UB keeps
  independently configurable XEP624 and GP97SL passes, including the legacy
  precedence that gates only GP97SL on new-laptop state, and keeps invalid
  input distinct from a recognized but unavailable pass. Every host emits the
  exact `IMPText25.edt` to `IMPText.edt` UB fallback and the Arulco
  `IMPText.EDT` path; the UB probe is left-hand campaign-gated. All six former
  guards are gone from `IMP HomePage.cpp` and `IMP Text System.cpp`, which are
  now part of the 84-common/14-variant Laptop partition. IMP text records,
  profile data, activation strings, and saves do not change.
- Mercenary lifecycle decisions now use the value-only
  `CampaignMercenaryPolicy`. Profile loading selects `Prof.dat` or
  `JA25PROF.DAT` at runtime; hiring gear, initial arrival and helicopter
  behavior, John Kulba delays, initial away assignments, RPC recruitment,
  sector coolness, AIM availability notices, medical-deposit refunds, and
  daily Slay/contract rules are all emitted in every host. The Assignments
  dismissal path now also keeps UB's tunnel-column restriction and qualified
  versus unqualified refusal quotes behind this live policy; Arulco remains
  unrestricted. All four former guards in `Assignments.cpp` are gone. The
  semantic-profile
  migration now covers tactical AI, strategic events, laptop/personnel UI,
  multiplayer, save migration, and tactical gameplay too. Semantic roles
  resolve the established Miguel-through-Slay one-slot shift without changing
  raw profile data; the shared profile enum no longer declares campaign-
  colliding raw aliases or selects them at compile time. Campaign-qualified
  email and Speck quote IDs retain their existing records. Data-free tests pin
  all eight role mappings in both campaigns, while architecture CI rejects
  compile-time campaign identity, restoration of the raw aliases, or removal
  of runtime role routing from the migrated implementations.
- The complete M.E.R.C. laptop domain now uses the value-only
  `CampaignMercSitePolicy`. Landing, account, hire, files, and Speck-dialogue
  paths select immediate versus player-created accounts, deferred versus
  up-front billing, mission fees, the free first equipment kit, account
  warnings, server outages, recruitable Arulco mercs, and UB important quotes
  at runtime. `CampaignSpeckQuoteCode::Role` resolves the eight dialogue roles
  whose records are 76-83 in Arulco and 94-101 in Unfinished Business; the
  exact 19- and 20-entry idle-dialogue rosters remain campaign data rather than
  host identity. Campaign-qualified constants also pin the existing Arulco
  warning email offsets. Data-free tests exercise both complete policy paths
  and every colliding quote role, while architecture CI keeps all six M.E.R.C.
  implementation/header files guard-free and rejects restoration of ambiguous
  raw quote aliases. Account/save fields, profiles, finance records, laptop
  text, speech, email data, images, XML, Lua, and package formats are unchanged.
- The complete A.I.M. links/member cluster now uses the value-only
  `CampaignAimSitePolicy`. The links page keeps a typed, table-driven lifecycle
  for Bobby Ray, the mortuary, and insurance; Arulco enables all three while UB
  applies its existing configuration values. Member pages select detailed
  salaries and contract choices versus the fixed UB mission fee at runtime,
  including the established medical-deposit/equipment arithmetic, one-time
  offer, selection lights, forced equipment, and hidden controls. Data-free
  tests exercise link overrides and exact one-day, one-week, two-week, invalid,
  deposit, equipment, and UB charge paths. Architecture CI keeps both pages
  guard-free and requires their typed lifecycle helpers and runtime routing.
  Bookmarks, artwork, localized text, profiles, salary values, finance records,
  save fields, XML, Lua, and package formats are unchanged.
- Laptop communications now use the value-only
  `CampaignLaptopCommunicationsPolicy`. Email subject/body loading selects
  Email.edt or Email25.edt from runtime capabilities; insurance and shipment
  producers select exact catalog offsets, substitution tags, and availability
  rules without host compilation. The same policy closes Tactical's
  unhired-A.I.M. death and M.E.R.C. level-up producers while preserving record
  206, substitution tag 1, XML sender/message arithmetic, the wrapped legacy
  byte offset, and extended selectors 165-168. Semantic classification resolves
  the legacy collision where UB assigns offset 198 to both IMP profile results
  and Bobby Ray shipment text. `email.cpp`, `insurance Contract.cpp`, and
  `PostalService.cpp` are consequently shared Laptop translation units in all
  hosts, and architecture CI prevents them from regaining `JA2UB` guards.
  A data-free test pins both campaigns' catalog, insurance, shipment, IMP, and
  index-boundary decisions. The accompanying Laptop safety walkthrough fixed
  exact-end vector access, end-iterator dereferences, shipment callback and
  item-array leaks, a mail-order region use-after-free, invalid Intel shifts,
  uninitialized biography/email data, and missing image-object validation.
  The ongoing audit and follow-up priorities are recorded in
  `LAPTOP_CODE_WALKTHROUGH.md`.
- Bobby Ray commerce now owns its fixed-capacity and persisted-count rules in
  the dependency-free `BobbyRayCommerceModel`. The model clamps the external
  cart setting to the 100-record legacy storage contract, bounds inventory and
  shipment views, validates old order counts before allocation, derives active
  counts from owned records, and saturates byte-sized stock arithmetic. The
  storefront, mail-order, shipment, PostalService, and save adapters preserve
  the existing structures and on-disk layouts, but load into temporary owned
  storage and publish only after a complete validated read. This removes the
  exact-end inventory sentinel writes, configuration-sized cart overruns,
  corrupt-save allocation/write paths, stale shipment snapshots, and stock
  underflow/overflow. `BobbyRMailOrder.cpp` is now campaign-neutral as well,
  leaving Laptop with 72 shared and 26 per-application translation units.
  Focused data-free boundary tests, architecture checks, all-host builds, and
  the sanitizer matrix protect the extraction.
- Laptop XML/localization input now crosses one dependency-free
  `LocalizationInputModel` and one legacy UTF-8 adapter. All 13 Laptop XML
  readers accumulate arbitrary Expat chunks with fixed-capacity checks, parse
  integral and boolean fields without narrowing (including explicit mapping of
  documented `-1` byte sentinels), validate signed/exact-end indices, and stage
  records before publishing global arrays, vectors, or
  PostalService collections. This removes the Old A.I.M. archive index-255
  write, localized shipping end-iterator dereference, briefing raw-array and
  page/image overruns, inherited/duplicated IMP voice records, and partial
  global state after malformed or truncated documents. The XML schemas,
  external IDs, fixed game structures, and save layouts are unchanged. A
  data-free boundary test and architecture-wide parser ratchet are included in
  normal and AddressSanitizer CI; the detailed fault inventory remains in
  `LAPTOP_CODE_WALKTHROUGH.md`.
- IMP creation navigation and bounded selection now use the dependency-free
  `ImpCreationStateModel`. `CharProfile` is the sole page-state owner and
  exposes only a read-only compatibility view plus validated transition
  requests; portrait, voice, and free-profile selection use finite searches
  that represent an empty result explicitly. Character creation and imported
  IMP loading validate the profile slot, gender-compatible portrait, complete
  file records, version, profile type, and balance before publishing live
  state. Import failure restores the prior profile and draft selectors, while
  successful creation charges and records history only after hiring succeeds.
  Full draft reset now clears accumulated traits, attribute increments,
  portrait/voice choices, and both legacy and selected-gear state. The legacy
  `.dat`/`.dat2` layout, profile records, portrait XML schema, finance/history
  records, and campaign behavior are unchanged. Focused data-free tests cover
  negative/exact-end navigation, empty and wrapping selections, preferred/free
  slots, and fully occupied sets. All IMP-site user, XML, and localized text is
  rendered through an explicit string format rather than being interpreted as
  a variadic format string. Architecture CI prevents direct page writes,
  variable render formats, retired face-offset indexing, fixed import filename
  buffers, or removal of the staged import boundary.
- Laptop file-viewer and history campaign content now uses the value-only
  `CampaignLaptopContentPolicy`. The policy selects the Arulco/UB briefing
  catalog and record count, Arulco/Tracona map artwork, Arulco-only biography
  artwork, and exact quest start/completion text record from runtime
  capabilities plus explicit optional-asset availability. `files.cpp` and
  `history.cpp` retain only probing, encrypted-text loading, and rendering and
  are compiled once in the 74-source shared Laptop partition, leaving 24
  per-application variants. Missing `RIS25.edt` now falls back to `RIS.edt`
  rather than retrying the absent file, and missing `quests25.edt` selects the
  paired odd completion record rather than the even start record. Missing-
  profile killed-merc history records now render the established diagnostic in
  every host instead of leaving release/shared output unset. Data-free tests
  cover both campaigns and all absent-asset paths; architecture CI keeps both
  callers guard-free, shared, and routed through the policy. The later ledger
  ownership batch supersedes the former manual history-file close ratchet with
  scoped exact I/O. Existing artwork/
  text paths, briefing/history records, saves, XML, Lua, and package formats
  are unchanged.
- Finance and history record pages now share the dependency-free
  `LaptopRecordPageModel` for file-layout validation, page counts, stale-page
  normalization, checked byte offsets, exact-end views, signed balance bounds,
  saturating summaries, and overflow-safe legacy day buckets.
  `LaptopRecordFile` scopes legacy FileMan handles and requires exact field
  reads and writes. A create-or-open finance writer explicitly admits the
  zero-byte state of a newly created ledger so it can publish the balance
  header and first starting-cash record; every pre-existing file must still
  satisfy the complete header-plus-record layout. Both pages stage complete
  render/input resources through
  `LaptopPageResourceOwner`, and history owns the render handles it previously
  borrowed from finance. Finance no longer truncates its transaction ledger
  while updating the balance and publishes campaign side effects only after a
  checked append. Record-driven profile, town, and quest indices are bounded;
  arbitrary quest text is rendered as data, and signed display/projection
  arithmetic cannot overflow. History rejects malformed tails and allocation failure, its
  active full-ledger update starts at the headerless byte-zero layout, and the
  unused writer with the corrupt four-byte offset is retired. Direct page-count
  bounds replace destructive navigation probes. Focused data-free tests and
  architecture/ASan ratchets cover malformed, empty, stale, exact-end,
  overflow, and early-campaign cases while preserving all established finance,
  history, quest, save, XML, Lua, and campaign-content records.
- Laptop email now owns the base inbox, opened-message viewer, new-mail modal,
  and delete confirmation as four independent resource transactions.
  `LaptopEmailListModel` provides dependency-free inbox/body pagination,
  stale-page and signed/exact-end bounds, fixed-width persistence checks,
  bounded text operations, Wildfire subject mapping, and stable newest-unread
  ordering. Message insertion, deletion, explicit page rebuilding, and save
  replacement stage a complete page topology before publishing it; failed
  allocation or malformed input therefore leaves the live inbox intact.
  Scoped exact FileMan adapters validate subject byte sizes, termination,
  unique IDs, counts, and metadata before replacing saved state. Viewer paths
  bound profile and record indices, cap the fixed body-page table, and force
  pagination progress for an oversized record. Sorts move the complete message
  payload, and all localized/saved text is bounded and rendered through an
  explicit format. Focused data-free tests plus architecture and ASan ratchets
  cover those boundaries while preserving `Email.edt`/`Email25.edt`, XML IDs,
  sender bytes, substitution tags, save structures, campaign policy, artwork,
  and the 82-common/16-variant Laptop partition.
- Laptop Personnel now separates live UI state from legacy actor and save
  storage through the dependency-free `PersonnelRosterModel`. Live and
  departed views share bounded cursor/page rules; departed-list construction
  filters corrupt IDs and duplicates, and category changes stage all three
  fixed arrays before publication. Inventory windows and sliders normalize
  empty, exact-page, and stale offsets without zero divisors. Main-page,
  departed, inventory, ATM, tooltip, and transient render resources publish as
  scoped transactions through `LaptopPageResourceOwner` or move-only handles.
  Profile, item, graphic, class, and personality-table access is checked;
  currency totals saturate; and Personnel text uses bounded formatting,
  terminating append/copy helpers, and explicit render formats. Focused
  data-free tests plus architecture and ASan ratchets cover those contracts.
  Existing actor/profile identities, departed `LaptopSaveInfo` arrays and
  `-1` sentinel, save layout, artwork, text, records, and campaign behavior are
  unchanged.
- Laptop Campaign History now separates incident navigation, configured report
  retention, exact-transfer validation, saturating statistics, picture-frame
  selection, direction composition, and bounded text through the
  dependency-free `CampaignHistoryModel` and the legacy-facing
  `CampaignHistoryText` adapter. Landing, summary, incident-detail, and news
  resources publish as complete `LaptopPageResourceOwner` transactions;
  missing optional picture libraries no longer alias shared ownership or block
  text rendering. Incident and campaign loads stage against the prior live
  value and publish only after every expected byte and retained report has
  loaded, while saves require exact writes. Live vector size is the sole page
  bound, so empty, stale, and exact-end state cannot underflow or index a
  serialized count. Focused headless tests plus architecture and ASan ratchets
  cover those contracts. Existing incident POD/header order and widths,
  configured tail-retention semantics, artwork, text, XML, Lua, and campaign
  behavior are unchanged.
- The scheduled Laptop safety refactor is complete across all 98 translation
  units. The shell, shared table/drop-down/dialogue widgets, every IMP page,
  Briefing Room, Facility Production, Intel Market, militia, PMC, WHO, Files,
  Postal Service, and Merc Compare now share transactional resource ownership
  and the dependency-free `LaptopUiStateModel` boundary for signed/exact-end
  selection, page/window normalization, adjacent traversal, sentinel repair,
  bounded text, and exact binary transfers. IMP's legacy numeric graphics are
  retained behind a per-page ownership facade; temporary faces, maps, and item
  artwork use move-only handles. The dormant Encyclopedia path is bounds-safe
  and compiled with `ENCYCLOPEDIA_WORKS` in every host so disabled code cannot
  decay unnoticed. Focused model/resource tests plus architecture,
  compile-guard, string-sink, all-host, headless, and ASan ratchets protect the
  closure. Save layouts, page and data IDs, resource paths, localization,
  XML/Lua inputs, and campaign behavior remain unchanged. The detailed fault
  inventory and closure criteria live in `LAPTOP_CODE_WALKTHROUGH.md`.
  Post-closure validation additionally routes derived IMP button images into
  the per-page owner, latches acquisition failure until the next page, gates
  failed-page rendering/input, checks clicked-state compatibility handles, and
  renders IMP EDT text only after an exact successful load.
  Post-closure Laptop graphics maintenance uses the dependency-free
  `LaptopLayoutModel` vocabulary across typed site models.
  `AimMemberProfileLayoutModel` drives profile drawing, mouse hitboxes,
  invalidation, navigation, help text, and both equipment variants;
  `AimWebsiteLayoutModel` drives A.I.M. default artwork, the complete stateful
  video-call overlay and title animation, Facial Index grid/pagination, and
  Policies controls. It also owns Sort's bounded fifteen-control panel and
  navigation geometry and Archives' 5-by-4 portrait grid, dynamic popup, page
  discovery, and sparse-page navigation. Sort no longer derives coordinates
  through a flat mode-indexed array; Archives no longer decides that a page is
  empty solely from its first profile slot. `MercFilesLayoutModel` and
  `FloristSiteModel` similarly unify their equipment, card, and gallery
  drawing/input geometry. Focused
  geometry tests plus architecture and ASan ratchets pin exact authored pixel
  positions, row-major mapping, animation/pagination edges, page containment,
  centered-screen translation, and non-overlapping controls.
- The post-Laptop Utils refactor now has six larger shared infrastructure
  batches. `UtilsUiStateModel` is the dependency-free boundary for
  signed/exact-end UI indices, slider geometry, and bounded callback-ID
  mappings. Popup callbacks and definition trees now have explicit unique/deep
  ownership. Popup labels use value/reference semantics and Windows stack-trace
  logging keeps a named logger value, allowing the legacy address-of-temporary
  compiler exemption to be removed. Popup boxes, progress bars, sliders, merc
  text boxes, nested text input, and wrapped-string lists validate handles and
  release partial state.
  LBE popup XML parsing stages a complete definition map before publication.
  `TextInfrastructureModel` now provides the corresponding signed-index,
  bounded-copy/append, serialized-text, and retryable localization-load rules.
  Message formatting is explicitly capacity-counted across Windows and POSIX;
  saved map messages publish only after all 256 entries validate and allocate;
  localization common/section cache states remain distinct; item, font, and
  developer-tool paths validate indices, pointers, lengths, and lifecycle
  restoration. `MediaLifecycleModel` now owns callback epochs, clipped frame
  geometry, PCM bounds, saturated volume, positional registry recount, and
  attenuation. Smacker file/source/decoder/SDL resources publish transactionally
  and release in borrowing order; Bink remains an explicit safe unsupported
  adapter; music lists have private string ownership and stale-callback
  rejection; sound and positional gateways validate IDs, pointers, capacity,
  retry, and shutdown state. Focused model tests, real-engine headless
  ownership/persistence and media lifecycle tests, AddressSanitizer, and
  architecture ratchets cover these contracts. The encrypted text-record
  boundary now clears output before I/O, accepts only exact complete records,
  terminates decoded text in bounds, and rejects invalid or empty random
  ranges while sampling every complete record. Real VFS/FileMan tests cover
  complete, unterminated, truncated, and missing data. `DataBoundaryModel`
  now owns locale-independent scalar and list conversion, bounded copies,
  transactional publication, unknown-subtree depth, XML escaping, and exact
  transfer checks. INI overlays and property XML publish only complete staged
  state; XML output escapes text and attributes, serializes numbers with a
  locale-independent XML representation, and rejects incomplete or failed
  documents before truncating a destination. `IndexedXmlModel` now gives the
  language and sender-name XML loaders strict bounded indices,
  terminator-aware text capacities, ordered sparse staging, and explicit
  publication. The loaders retain duplicate-last-wins and localization-overlay
  semantics without exposing partial tables after malformed input.
  `ItemDataStagingModel` applies the same boundary to the high-fanout
  `Items.xml` reader without unconditionally allocating a second live-size item
  table: required base loads own only sparse authored nonzero-class records,
  compact index-to-slot metadata, and auxiliary staging, so item working
  storage follows authored content rather than compiled capacity. The adapter
  separately reuses one per-record `INVTYPE` parser candidate. Allocation or
  record-copy failure is contained inside staging rather than unwinding through
  an Expat C callback. Optional localization owns field-presence patches, and
  the production Expat adapter publishes only after the complete document
  passes its structural, checked index/auxiliary numeric, text, scalar, and
  overlay validations. Base publication clears the complete live item capacity
  before applying the sparse records. Valid out-of-range records are ignored
  before table access, while malformed checked fields still poison the
  document. Duplicate payloads use the last nonzero-class item, and authored
  auxiliary fields merge independently. Its invocation-local character buffer
  covers the largest destination's worst-case UTF-8, strict decoding rejects
  invalid or over-capacity text, and every scalar is a complete
  locale-independent token with schema-specific decimal, C-style,
  exact-`UINT64`, signed-boolean, finite-float, or wide-clamp semantics. String
  allocation and staging-copy failures are contained inside the Expat C
  callback boundary and reject the transaction before publication; later
  callbacks only balance document depth without revisiting failed parser state.
  The shipped `usPrice=70000` modulo result is the single documented narrowing
  compatibility rule. The reader accepts the shipped canonical `<Cigarette>`
  spelling plus its lowercase compatibility alias, and validates excess
  `DefaultAttachment` tokens even after every storage slot is occupied. The
  public legacy loader is a `noexcept` BOOLEAN boundary, so setup, allocation,
  or failure-reporting exceptions reject the transaction even when early
  startup has not registered the live logger yet. Real-VFS tests pin malformed
  and late-field rollback, missing indices, auxiliary overflow, malformed
  checked fields at ignored indices, UTF-8 and scalar boundaries, parser-state
  isolation, sparse/duplicate/unsorted and empty documents, exact-end indices,
  localized partial overlays and ignored auxiliary publication, and
  required-versus-optional missing resources.
  The paired item exporter now preflights the complete requested range before
  building XML or touching its destination, and clamps every requested count
  to `MAXITEMS`. It rejects values the production reader would clamp, inherit,
  reinterpret, or fail to reproduce: reserved flag bits, attachment holes,
  stance sentinels, invalid class/index and high-water layouts, non-finite or
  out-of-domain scalars, unavailable spread patterns, and AP bonuses without
  an exact representable inverse. Fixed-capacity `CHAR16` text is validated and
  converted explicitly to UTF-8; literal carriage returns use `&#13;` so XML
  newline normalization cannot change the live text. Integral promotion keeps
  all four 64-bit masks exact, while finite floats use classic-locale 17-digit
  `max_digits10` precision, including both signed `FLT_MAX` endpoints. The
  canonical schema includes attachment points, every stance `PercentAim`,
  spread pattern, robot/transport fields, `TripWireActivation`, and
  installed-data `Cigarette`; the four reader-recognized no-op tags remain
  intentionally absent.

  Path publication now crosses a VFS transaction rather than truncating the
  live file. A same-directory sibling is exclusively created, written exactly,
  flushed, and closed before native replacement; a prepared virtual-file entry
  is committed only after physical publication, or restores the prior/lower
  catalogue entry without allocation on failure. Mount-relative creation uses
  the matched physical directory spelling, and one CVFS lock serializes the
  replacement against CVFS lookup/mutation entry points. Iterator traversal,
  direct profile-stack mutation, and file objects previously returned to an
  external caller remain outside that protection and must not race it. POSIX
  uses same-directory `rename(2)`; Windows uses same-volume `MoveFileEx`
  without copy fallback and claims only ordinary local-filesystem rename
  behavior. Neither path claims directory-metadata power-loss durability. The
  caller-owned writable-file overload remains a deliberately destructive test
  seam: it requires a closed stream, opens fresh with truncation, checks the
  exact transfer and explicit close, and cannot roll back bytes after failure.
  Real-VFS tests cover canonical preflight, escaping and exact-capacity text,
  locale independence, high indices, corrected mappings, strict round trips,
  stream failure containment, shorter replacement, catalogue rollback, mount
  casing, exclusive inheritance, and native temporary cleanup. The first Event
  Pump slice now defines `TacticalEventQueueModel` as the dependency-free
  replacement contract for its raw packet containers. Explicit
  legacy-compatible `EventKind` values and exact `EventSchema` sizes cross one
  copying ingress into move-only `OwnedEvent` payloads. Primary and demand
  queues retain FIFO behavior; delayed records retain insertion order and the
  strict unsigned `now - scheduledAt > delay` clock-wrap rule. Successful
  enqueues receive deterministic sequence numbers. Per-queue counts,
  per-payload bytes, aggregate queued bytes, sequence exhaustion, allocation
  failure, and retryable primary-to-delayed promotion all have explicit,
  non-mutating failure results. Execute and discard drains preserve the legacy
  control flow, while one idempotent clear owns all three queues. Standalone
  normal and AddressSanitizer tests pin copy isolation, schemas, ordering,
  boundaries, wrap, capacity, retry, discard, and teardown. Production
  `Event Pump.cpp` now binds every legacy value to one exact schema and copies
  accepted bytes directly into that owned model. Sentinel/exact-end IDs, null
  payloads, and bounded queue failures return through the existing BOOLEAN
  API. `S_WINDOWHIT` uses its actual payload size. Dispatch revalidates the
  schema and uses invocation-local compatibility records; raw containers,
  manual payload allocation, global decode scratch state, invalidated delayed
  references, and partial queue cleanup are gone. Headless/ASan integration
  covers immediate, delayed, demand, discard, WindowHit size, malformed ingress,
  diagnostics, and all-queue teardown while established gameplay callbacks and
  optional network routing retain their public boundaries. The
  offline image/developer-utility batch is also closed.
  `ImageUtilityModel` supplies checked image byte counts, 32-bit STI staging
  limits, subimage containment, and deterministic integer palette distance.
  Quantization owns nonthrowing octree nodes with 64-bit accumulation and
  publishes complete staged palettes/pixels. Radar-map RGB storage is tightly
  packed independently from video-surface pitch, and all surface locks,
  conversion results, and bounded filenames are checked. STI output validates
  geometry and metadata, owns compression products, builds the exact legacy
  little-endian byte sequence without compiler-layout assumptions, and uses
  the same atomic VFS replacement boundary;
  malformed input and failed publication cannot delete or truncate the live
  radar image. Focused model and real-adapter tests run in CTest and ASan.
  `Utilities.cpp` now exposes counted filename/wrapping boundaries, stages
  split/path decisions in `LegacyUtilitiesModel`, owns palette/media-probe
  files, and publishes a COL palette only after an exact complete read. Dead
  Win9x/demo/CD branches and the uncompiled DirectSound-era `Win Util` pair are
  retired. Dependency-free model tests and real-FileMan palette rollback tests
  pin that compatibility boundary. `CursorStateModel` now keeps cursor IDs,
  NCTH surface selection, animation, flashing, mouse levels, AP shades, and CTH
  bar geometry dependency-free. The legacy cursor catalogue has compile-time
  enum/cardinality checks; its production adapter validates every catalogue,
  video-object, and subimage boundary, stages geometry before publication, owns
  temporary image loads with RAII, rolls back newly acquired surfaces, and
  propagates missing-asset failures. Chance bars clamp their ten-sample source
  and clip signed coordinates to the fixed mouse surface. SDL3 window and
  native cursor-buffer ownership stay below this layer in `sdl_video.cpp`.
  Focused model and real headless failure-path tests run under ASan. With this
  final slice, every Utils translation unit has received the ownership, bounds,
  and failure-path audit; no unaudited Utils inventory remains. The detailed
  findings and enforced compatibility constraints live in
  `UTILS_CODE_WALKTHROUGH.md`. Resource paths, callbacks, localized content,
  visual layout, XML schema, and gameplay behavior remain unchanged.
- A.I.M. page resources now cross one transactional ownership boundary.
  `ResourceHandleSet` is dependency-free and commits move-only handles as a
  complete set; `UniqueResourceHandle` supports both unsigned-zero and signed
  `-1` invalid sentinels. `LaptopPageResourceOwner` adapts that contract to
  legacy video objects, surfaces, button images, buttons, and static mouse
  regions, preserving the numeric compatibility views while releasing input
  registrations and buttons before their backing images and render assets.
  Landing/default/menu, Archives, Facial Index, History, Links, Members,
  Policies, and Sort all stage acquisition before publication. Members also
  applies the boundary to modal and video-conference mode transitions, which
  commit their state only after complete creation. This removes partial-entry
  leaks, sparse-region over-removal, image-before-button teardown, an Archives
  graphic leak, and non-retryable half-created conference modes. Facial Index,
  Links, and Members consequently join the campaign-neutral partition, leaving
  Laptop with 77 shared translation units and 21 variants. Headless ownership
  tests and architecture ratchets cover rollback, commit, signed sentinels,
  destruction order, callers, and common build ownership.
- The complete M.E.R.C. site now uses that transactional ownership boundary as
  well. Landing, Files/gear, Account, and No Account stage their background,
  video objects and surface, button images, buttons, portrait/help/subtitle
  regions, and transient Speck video controls before committing a complete
  page. Files also scopes its transient portrait and owns the previously leaked
  gear-kit image. Failed page entry, button creation, face allocation/rendering,
  and framebuffer locking now stop without publishing an active video mode or
  dereferencing an invalid handle. `MercSiteNavigationModel` clamps stale or
  corrupt roster selections and prevents alternate-profile navigation from
  decrementing index zero to 255; Account callbacks likewise cannot step past
  their page range, and leaving the site clears its active-site flag. The final
  John availability compile branch is runtime-selected by
  `CampaignMercSitePolicy`, so all four implementations join the shared Laptop
  partition: 81 common translation units and 17 variants. Data-free navigation
  tests plus architecture ratchets pin the bounds, failure checks, owner use,
  runtime policy, raw-lifecycle exclusion, and common build ownership.
  `MercFilesLayoutModel` additionally gives equipment backgrounds, item/count
  drawing, tooltip hitboxes, and all five kit controls one tested 7-by-3
  geometry, preserving their exact artwork and centered-screen offsets.
- Florist and Funeral are treated as one connected service-site ownership
  boundary. The home, flower gallery, card gallery, order form, and Funeral
  page stage their images, button images, buttons, and mouse regions before
  publication. Gallery flower controls and the order form's XML-sized
  destination regions use independent transactions because callbacks replace
  them while the surrounding page remains active. `FloristSiteModel` clamps
  stale flower/destination selections, keeps next/previous navigation within
  the final partial gallery page, and prevents tall localized card/link text
  from underflowing unsigned centering offsets. The order form rebuilds region
  storage with the current postal catalog, tolerates an empty catalog without
  dereferencing element zero, preserves both text fields across drop-down
  transitions, terminates copied card text, and initializes malformed flower
  prices deterministically. Its Arulco-only delivery scene is selected by
  `CampaignLaptopCommunicationsPolicy`, so the order implementation joins the
  common Laptop partition: 82 shared translation units and 16 variants.
  Data-free tests and architecture ratchets pin navigation, empty/stale data,
  text bounds, runtime campaign behavior, dynamic ownership, and the absence
  of raw resource lifecycle calls. The same `FloristSiteModel` now supplies one
  3-by-3 card grid to both drawing and hitboxes and one gallery-row sequence to
  flower controls, titles, prices, and descriptions.
- Insurance is one transactionally owned four-page service site. Home,
  information, comments, and contract pages stage shared defaults with their
  page-specific graphics, button images, buttons, and regions; the contract
  page gives its callback-replaced form controls an independent owner and
  scopes transient portraits. `InsuranceSiteModel` bounds the mutable
  insurable-roster pages and all five information pages, validates purchases
  before finance/history/employment publication, preserves remaining coverage
  when extending, clamps expired employment rather than converting negative
  days to a huge unsigned value, and rejects inconsistent payout counts.
  Insurance purchases no longer charge and then overwrite the extension with
  the old length, while rejected purchases leave policy state untouched.
  Payout creation bounds multiplication and shutdown resets both storage
  counters. The premium formula, payout/save records, runtime communications
  policy, and 82-common/16-variant Laptop partition are unchanged. A dedicated
  data-free test and architecture ratchets pin page/transaction bounds,
  replaceable ownership, retired stale arrays, all-host CI coverage, and raw
  lifecycle exclusion.
- Bobby Ray's five catalogue pages now form one transactionally owned
  storefront cluster. Guns, Ammunition, Armour, Miscellaneous, and Used stage
  their background/grid graphics with the shared title, menu, navigation, and
  filter controls; callback-replaced item-image regions have an independent
  owner, and temporary item graphics are scoped. `BobbyRayCatalogueModel`
  supplies integer page counts, stale-page normalization, bounded jumps,
  empty-page presentation, visible-item-slot checks, and exact-end data bounds.
  This removes partial-entry leaks, image-before-button teardown, stale skipped
  filter IDs, hidden-region wheel/callback access, zero-page navigation and
  display faults, temporary-image leaks, stale item-ID reads, and malformed LBE
  index/bit-shift paths. The catalogue inventory, filters, purchasing rules,
  saves, artwork, runtime campaign behavior, and 82-common/16-variant Laptop
  partition are unchanged.
  A dedicated data-free test and architecture ratchets pin the five page
  owners, shared and dynamic resource lifecycles, input/data bounds, all-host
  CI coverage, and raw-lifecycle exclusion.
- Bobby Ray's home, mail-order, and shipment pages now form the adjoining
  transactionally owned fulfilment cluster. Fixed page resources and the
  shared wood/title controls are staged together; externalized destination,
  order-scroll, and shipment-row regions have independent replaceable owners
  with stable storage. `BobbyRayFulfilmentModel` supplies visible counts, stale
  window normalization, empty/exact-end selection handling, bounded movement,
  visible-slot mapping, and sparse-record mapping. This removes partial-entry
  leaks, image-before-button teardown, never-freed destination arrays, changed
  destination-count overruns, empty-list division/underflow/dereference paths,
  stale scroll callbacks, invisible initial shipment selection, and the
  shipment page's per-redraw video-object leak. Pricing, inventory, order and
  shipment records, PostalService, saves, artwork, campaign behavior, and the
  82-common/16-variant Laptop partition are unchanged. Focused data-free tests
  and architecture ratchets pin all three page owners, replaceable regions,
  all-host CI coverage, ASan admission, and raw-lifecycle exclusion.
- Bobby Ray presentation geometry now crosses the dependency-free
  `BobbyRayLayout` boundary. The homepage, all five catalogue pages,
  mail-order form, order-grid scrolling, destination drop-down, and shipment
  list use shared typed points, rectangles, and sequences for drawing, input,
  scrolling, and invalidation. This retires the homepage's parallel raw sign
  coordinate array and fixes shipping-speed light invalidation that omitted
  the web-page vertical offset. Artwork, localized text, inventory, pricing,
  fulfilment records, save formats, and campaign behavior are unchanged. A
  data-free geometry test pins default and shifted-screen coordinates,
  containment, capacities, and drawing/input pairings; architecture ratchets
  and AddressSanitizer CI cover every Bobby Ray host.
- Strategic-event dispatch is compiled identically for both campaign hosts and
  selects Arulco-only and Unfinished Business-only callbacks from
  `GameCapabilities`. Delayed JA25 quotes, sector notifications, the shared
  endgame-quote entry point, and the Arulco MERC-site recovery callback are
  emitted in every host so runtime dispatch never depends on a missing symbol.
  Campaign-qualified email and Speck quote constants are compile-time checked
  against the existing Arulco offsets; the campaign data files and their
  numeric records remain unchanged.
- NPC dialogue and strategic-AI action records are decoded against the active
  runtime campaign. This deliberately preserves the existing collision where
  raw action 301 means Waldo's repair request in Arulco and Jerry's first
  conversation in Unfinished Business, as well as the 299/300 versus 311/312
  strategic-assault ranges. The application exposes one campaign-neutral C++
  action surface while accepting both campaigns' unchanged script data.
- Both campaign endgame state machines are emitted in every game host. Tactical
  death callbacks, queued dialogue completion, helicopter-crash recovery, and
  laptop-to-credits transitions select the active flow from `GameCapabilities`.
  Campaign-qualified event bits and email offsets preserve the existing data
  records. The JA25 soldier state used by these flows now has one in-memory and
  serialized layout in every host; this intentionally retires the pre-release
  host-specific save layout rather than carrying a second compiled identity.
- The tactical overhead loop has no compiled campaign identity. NPC and player
  death consequences, power-generator and fan hooks, first-battle and POW
  outcomes, meanwhile combat handling, and capture policy branch on the active
  runtime campaign. A typed profile resolver preserves the established 57-65
  Miguel-through-Slay slot shift, and qualified playable-Speck quote IDs keep
  Arulco speech records unchanged when that callback is emitted by a UB host.
- Tactical dialogue queues, sighting reactions, speech-file selection, Jerry
  and Morris map-screen quotes, and the UB intro exit now select their flow from
  the active runtime campaign. Jerry/Morris and Mike/militia implementations are
  emitted together, while compile-time-checked aliases preserve their shared
  legacy event and soldier-quote bits. Quote IDs, speech paths, profile slots,
  and campaign data formats remain unchanged.
- Map-temp changes are decoded and encoded against the active runtime campaign.
  This preserves the legacy collision where raw type 22 means an Arulco mine
  flag but a UB exit-grid removal, including each campaign's shifted mine and
  decal records. UB mine-collapse, fan, tunnel, fortified-door, and scripted
  explosion hooks are emitted in every host and selected through
  `GameCapabilities`; existing map-temp bytes and content files are unchanged.
- Strategic sector state now has one campaign-capable representation in every
  host, including UB terrain IDs, surface/custom/campaign metadata, and the
  underground-sector serializer. Sector entry, exit, arrival, map
  modification, player-quote, email, guide-description, POW, and daily-event
  paths select Arulco or UB behavior from `GameCapabilities`; no map, XML, Lua,
  dialogue, or other game-data format changed. This deliberately unifies the
  pre-release raw sector save layout instead of adding another compatibility
  version. UB tunnel placement is bounded by its actual destination arrays,
  and complex-map fallback placement makes one finite pass over distinct
  enemies, eliminating two legacy out-of-bounds/hang paths.
- Save/load and strategic bootstrap now follow that same runtime campaign
  identity. Every host writes and reads the JA25 strategic and tactical
  sections plus one common `GENERAL_SAVE_INFO` layout; only the active
  campaign applies UB-specific values after decoding. This intentionally
  replaces the pre-release host-specific stream rather than adding another
  compatibility version. The loader now also restores five UB options that
  were previously written but silently discarded: the laptop quest, Tex/John,
  random Manuel text, initial-sector attack, and tunnel-enemy switches.
  Strategic startup, new-campaign initialization, meanwhile temp-sector
  handling, custom-map validation, built-in UB movement costs, and Lua/Jerry/
  helicopter hooks select from `GameCapabilities`. Their implementations are
  linked into JA2, UB, and editor hosts. Existing maps, XML, Lua, dialogue,
  artwork, archives, and package overlays remain unchanged.
- Strategic ownership and group-movement rules now use the selected campaign
  rather than the executable that compiled them. Hourly Slay/helicopter work,
  Bobby Ray's opening mail, loyalty and meanwhile reactions, queen/POW hooks,
  strategic-AI group bookkeeping, SAM discovery, bloodcat ambushes, and UB
  custom-sector prompts are emitted in every host and gated by
  `GameCapabilities`. The campaign-qualified Bobby Ray offset preserves the
  existing Arulco `Email.edt`; no strategic or content data format changed.
- Queen-command and quest state machines are emitted identically in every
  host. Morris and bloodcat deaths, grid-number reinforcements, capture/POW
  handling, campaign-local facts, quest rewards and startup, and UB laptop
  recovery now branch on `GameCapabilities`. Typed profile roles avoid the
  Morris/Arulco-queen and shifted rebel-slot collisions, while compile-time
  checked email and sender IDs preserve both campaigns' existing `Email.edt`
  records. Quest numbers, maps, XML, Lua, dialogue, archives, and other content
  formats remain unchanged.
- The laptop composition/router is likewise campaign-neutral. Startup and
  shutdown, Bobby Ray and insurance availability, MERC account-page dispatch,
  UB custom-map handoff, bookmarks, broken-web routing, and page loading now
  use runtime campaign capabilities and established UB options. The page
  implementations and all laptop text, email, image, and XML data retain their
  existing formats and paths.
- typed resource owners bridge numeric SGP registries while platform services
  are extracted.

  The component notes below record the sequence of the storage migration.
  References to v101 conversion describe the retired converter's final mapping
  for historical review; baseline 1003 deleted that record and converter.
  Current saves use only explicit component visitors.

- soldier components now own the first real storage cut: pending-action
  scratch, combat feedback, and quick-item retention live in one resettable
  runtime aggregate instead of unrelated flat `TacticalActor` tail fields.
  Soldier clones start with an empty runtime aggregate, so deferred callbacks
  cannot retain and later mutate the source soldier.
  `SoldierVitalsComponent` now privately owns the complete persistent health,
  breath, wound, and recovery lifecycle: current/max values, previous-turn and
  fractional health, breath reduction, treatable trauma and surgery state,
  unrecoverable breath, critical-stat damage, bleed scheduling and sound
  throttling, plus the retired regeneration save slots. Named snapshot,
  surgery, critical-damage cleanup, life-deduction, and reset operations
  establish one lifecycle boundary. Zero-cost reference accessors preserve
  hot-path mutation semantics, while the portable field serializer emits every
  value at its established byte position and width.
  `SoldierStatisticsComponent` now privately owns the eleven persistent base
  attributes and all 30 skill-trait slots formerly exposed through
  `STRUCT_Statistics`. Combat, AI, assignments, character creation, and UI
  consume one zero-cost accessor surface, and reset clears the entire fixed
  trait capacity. The visitor retains the historical signed-byte attribute
  sequence, including current/max health at their existing interleaved
  positions, followed by all 30 unsigned trait bytes. v101 conversion maps
  every historical attribute and its two trait slots, then clears the 28 later
  slots. Profiles, trait rules, XML, Lua, multiplayer, installed game data, and
  save bytes are unchanged.
  `SoldierInventory` now privately owns the live soldier's carried-object
  slots, new-item counters, key access, refresh request, zipper state, and
  drop-pack state behind one typed accessor. Its object and counter vectors
  resize and clear as one coherent unit, and whole-soldier copies receive
  independent storage. Neutral `InventorySlots` records remain available for
  creation, map, and v101 transfers; assigning one to a live inventory replaces
  only slots and counters, preserving the historically separate live flags.
  The existing inventory stream remains an `int` slot count followed by each
  `OBJECTTYPE` and its two `int` counters. Item XML, pocket layouts, profiles,
  maps, multiplayer records, Lua, packages, installed data, and save bytes are
  unchanged.
  The final `STRUCT_Flags` bucket is retired rather than becoming another
  catch-all component. `SoldierStatusComponent` privately owns only the
  established 32-bit general soldier mask, with explicit query/set/clear
  operations. `SoldierInventory` owns key access, new-item refresh, zipper, and
  drop-pack state. The remaining former fields now live
  with replication, AI planning, conditions, targeting, fire control, and
  animation activity. Zero-cost reference accessors preserve the hot mutation
  paths. The current visitor emits all fourteen values at their exact previous
  positions and widths; v101 conversion maps its twelve historical values and
  clears zipper/drop-pack state absent from that record. Save data, profiles,
  packets, maps, XML, Lua, multiplayer protocols, packages, and installed game
  data are unchanged.
  `SoldierKeyRingComponent` owns the complementary optional key-ring payload.
  Its 255 established two-byte slots are inline and copied by value, removing
  per-soldier allocation/free traffic and preventing whole-record copies or
  repository swaps from aliasing one heap buffer. An explicit presence marker
  retains the historical player/non-player distinction. The portable soldier
  visitor keeps the retired pointer landmark byte-neutral, while the existing
  outer soldier save path still writes the same presence byte followed by the
  same fixed key payload. No key table, item, save, map, XML, Lua, package, or
  installed-data format changes.
  `SoldierPendingItemComponent` now owns the process-local object used while a
  give, drop, robot reload, placement, throw, or launcher action is in flight.
  The large `OBJECTTYPE` remains uniquely heap-backed and is deep-copied with a
  whole soldier; the small `THROW_PARAMS` payload is inline and presence-tagged.
  Named preparation and cleanup transitions pair ballistic state with its
  object and release both on completion, interruption, soldier deletion, or
  failed multiplayer physics allocation. This removes the former independent
  raw-pointer allocation paths and their cancellation leaks. Both historical
  pointer positions remain byte-neutral retired landmarks, so save, map, XML,
  Lua, multiplayer packet, package, and installed-data formats are unchanged.
  `SoldierAiPlanComponent` now owns the runtime-only modular tactical-AI plan
  tree. A plan retains a back-reference to the exact soldier record that
  created it, so whole-record copies, replacements, and swaps intentionally
  discard this cache and rebuild it lazily for the destination rather than
  shallow-copying an invalid owner. Initialization, deletion, and current
  loading release any existing plan through the same boundary.
  The legacy factory's raw result is confined to the `adopt` transfer point;
  callers query and execute through the component and tolerate a factory that
  returns no plan. Plans are runtime-only and never enter
  `XferTacticalActor`, so no map, XML, Lua, multiplayer, package, or
  installed-data format changes.
  `SoldierStrategicPathComponent` now owns each soldier's doubly-linked
  strategic route. Whole-soldier copies deep-copy the route, moves transfer it,
  repository swaps exchange the original node storage without allocation, and
  initialization/deletion release it with the record. The established
  strategic path algorithms remain compatibility adapters over `PathSt`;
  vehicle and militia routes keep their existing owners. Soldier loading builds
  nodes under a temporary owner, rejects implausible counts, and commits only a
  complete route, so truncated input cannot leak nodes or replace live state.
  The former `pMercPath` visitor emitted no bytes and is retained as a
  `retiredPtr()` landmark, while the same count and `PathSt` node payload still
  follows the soldier record. Save, map, XML, Lua, multiplayer, package, and
  installed-data formats are unchanged.
  The three later, independent compatibility banks are now privately owned by
  `SoldierFeatureFlagsComponent`: the unsigned 8-bit gunshot/explosion/X-ray
  event markers and the two unsigned 32-bit feature masks introduced by 1.13
  systems. Named event, primary, and secondary query/set/clear operations make
  their bank explicit while preserving every existing flag definition and
  hot-path reference access. These banks are not a replacement for
  `STRUCT_Flags`; they retain the later extension points already consumed by
  gameplay and mods.
  `SoldierServiceComponent` owns the complementary tactical care relationship:
  the persisted service marker, the number of active providers on a patient,
  the provider's patient identity, and the medic reserved by automatic
  bandaging. It also retains the inventory slot from which an autonomous medic
  temporarily borrowed the kit now held in hand. Named begin/end, add/remove,
  reservation, borrow/return, and reset operations keep both sides coherent
  and prevent a mismatched cancellation from underflowing the provider count.
  Face rendering observes the component but retains only its presentation
  cache; every save field keeps its established position and width.
  `SoldierDialogueComponent` owns the spoken-state lifecycle: queued NPC quote
  records and actions, normal and extended said-history masks, battle-voice
  selection and active playback, repeat throttling, bleeding/dying feedback,
  queued out-of-ammo speech, death-sound gates, heard-noise cooldown, civilian
  quote progression, last-spoke time, vocal volume, and corpse-comment
  tolerance. Named history, tactical-feedback, cooldown, quote-plan, playback,
  and reset transitions replace scattered bit manipulation while all nineteen
  save fields retain their established positions and widths.
  `SoldierAudioComponent` owns the complementary non-dialogue audio lifecycle:
  footstep variation, remembered door-opening noise, and the burst,
  world-position, and turret-turning sound handles. Named start, clear, record,
  query, and reset transitions close stale-handle paths, including invalidating
  a burst handle immediately after a jam stops it. Fresh transient handles use
  the sound system's explicit no-sample sentinel, while all five serialized
  values and v101 mappings retain their established positions, widths, and raw
  values.
  `SoldierReplicationComponent` owns the transport-facing bookkeeping that was
  previously mixed into the soldier POD: movement and optimum timing, the last
  network update timestamp, update sequence and kind, a scheduled stop grid,
  and the persisted integrity checksum. Named update, timeout, stop, checksum,
  and reset transitions give multiplayer, overhead, and persistence one
  authority. Unsigned timeout arithmetic remains clock-wrap safe; the current
  serializer retains all seven original positions and widths, while v101
  conversion maps its six established values and clears the later scheduled
  stop.
  `SoldierMovementMetricsComponent` owns the carried-weight snapshot, per-turn
  distance, and realtime breath-update distance/animation telemetry consumed by
  AP, agility, visibility, accuracy, suppression, medical, and breath rules.
  One tile-recording transition counts running as the established double
  distance and updates realtime cadence when applicable. Both narrow distance
  counters now saturate instead of wrapping on exceptionally long movement,
  while independent turn and realtime clear operations preserve their existing
  lifecycles. All four save fields and v101 mappings retain their original
  positions, widths, and raw values.
  `SoldierIdentityComponent` now owns the stable slot ID, fixed display name,
  physical body type, legacy profile link, incarnation token, data-profile
  link, and individual-militia identity. `SoldierRosterComponent` separately
  owns allocation activity, team, tactical-sector presence, side, soldier
  class, and civilian group. This makes permanent identity independent from
  mutable roster membership while preserving zero-cost reference access for
  the existing game. Current and v101 serializers keep every field at its
  established position and width; map placement, multiplayer creation, profile,
  XML, Lua, package, and installed-data formats remain unchanged.
  `SoldierAiPlanningComponent` owns the tactical-AI action plan: current,
  previous, and queued actions and payloads; action progress; target elevation;
  facing intent; the fixed patrol route and cursor; aim time; flank count,
  anchor, and origin direction; sniper posture; and the modular plan index.
  Named action queuing, flank-step, completion, posture, plan-selection, and
  reset transitions give turn-based and realtime AI one authority. Flank
  progress saturates its signed byte rather than wrapping. The current
  serializer retains every original position and width, v101 conversion maps
  all historical fields, and the patrol capacity remains the established ten.
  `SoldierAiBehaviorComponent` separately owns alertness, neutrality, situation
  state, orders, attitude, escort and green-state bypass, hunting, creature
  mobility, realtime-combat mode, and AI flags.
  `SoldierAiCommunicationComponent` owns radio/call origin, location, priority,
  and acknowledgement, while `SoldierMoraleComponent` owns personal morale,
  team/tactical/strategic modifiers, the delayed strategic modifier awaiting
  the next morale refresh, AI morale, and creature frenzy. Together these
  boundaries remove `STRUCT_AIData` as a live catch-all without changing AI
  policy, plan APIs, or content. The morale owner also removes the separate
  delayed-morale field from the public soldier tail.
  `SoldierSkillStateComponent` owns the transient skill-execution lifecycle:
  repeated mechanical-check identity and attempts, the AI's selected skill,
  persistent trait counters, heterogeneous cooldowns, and the focus target.
  Named check, aging, cooldown, focus, and reset operations replace scattered
  field manipulation. The established 20-entry counter and cooldown capacities,
  every serialized position, and every visitor width remain unchanged; v101
  conversion maps its three skill-check fields and clears state that did not
  exist in that record.
  `SoldierConditionComponent` owns the complementary ongoing-effect domain:
  temporary strength, dexterity, agility, wisdom, and experience modifiers;
  food and drink levels; accumulated starvation harm; disease progress and
  flags; and the acquired-disability mask. Disease rule definitions remain
  content, while the fixed 20-slot storage capacity now lives in a small
  dependency-neutral type header so `Disease.h` no longer includes the entire
  soldier definition. Named effect, disease-flag, disability, and reset
  operations replace scattered field and bit manipulation. Disability
  insertion validates the established 1..32 domain and uses an unsigned shift,
  avoiding undefined behavior on invalid input. Every scalar, disease slot,
  field width, and serialized position remains unchanged; v101 conversion
  clears the whole domain because that record predates it.
  `SoldierDrugStateComponent` owns the persistent drug and alcohol domain:
  the fixed 20-slot effect-duration and magnitude arrays, temporary personality
  and disability identities with their lifetimes, and accumulated alcohol.
  Named merge, temporary-trait, turn-aging, metabolism, and reset operations
  replace direct array arithmetic and keep expiry cleanup coordinated. Effect
  admission validates the established capacity before indexing soldier state.
  The portable visitor still writes all 20 unsigned 16-bit durations, all 20
  signed 16-bit magnitudes, the two unsigned 8-bit identities and unsigned
  16-bit lifetimes, and the 32-bit float alcohol level in their exact existing
  order. v101 conversion clears this later domain. Drug XML, item definitions,
  installed content, Lua, multiplayer data, and the save stream are unchanged.
  `SoldierStatProgressComponent` owns all eleven persistent stat-change
  timestamps and the complementary value-gone-up direction mask. Gameplay
  records changes through stat and mask operations, while tactical and
  strategic UI share wrap-safe recent-change and increase queries instead of
  duplicating clock arithmetic and bit manipulation. The former
  `STRUCT_TimeChanges` wrapper and loose `usValueGoneUp` field are retired.
  All eleven unsigned 32-bit timestamps and the scattered unsigned 16-bit mask
  retain their historical positions and widths, and v101 conversion maps
  every raw value exactly. Typed stat identities also correct three legacy
  presentation-bookkeeping mistakes where food, water, and explosion health
  damage recorded a strength or dexterity timestamp.
  `SoldierTimingComponent` owns the ten soldier-local countdowns plus AI and
  reload delay configuration. Timer purposes are explicit, gameplay uses
  named start, elapsed, and clear operations, and the platform clock updater
  receives mutable counters through the same owner; `STRUCT_TimeCounters` and
  its gameplay macro calls are retired. The ten signed 32-bit counters retain
  their historical consecutive order, while the unsigned 32-bit AI delay and
  signed 16-bit reload delay retain their established scattered positions.
  v101 conversion maps all twelve raw values exactly.
  `SoldierLongActionComponent` owns the action kind, retained context grid,
  and remaining AP cost for work spanning tactical turns. The same established
  grid slot deliberately retains a soldier's return location while intel work
  temporarily removes them from the tactical world. Named begin, AP
  consumption, context-retention, completion, and clear operations update the
  lifecycle atomically and clamp malformed negative or excessive costs.
  Startup now validates and inspects the requested action rather than stale
  prior state, preventing unknown or roof-invalid work from being persisted;
  hack validation and completion consistently dispatch against the retained
  target grid and treat skill equal to difficulty as success.
  All three save fields retain their original positions and widths.
  `SoldierInteractionComponent` owns the complementary direct-interaction
  domain: non-profile merchant identity, mutually exclusive person, corpse, or
  structure dragging, and the reciprocal chat partner. Named drag, clone,
  chat, clear, and reset operations replace scattered sentinel manipulation.
  Fresh soldiers now explicitly start with no corpse target instead of
  accidentally naming corpse zero, and structure placement tests an explicit
  drag state so grid zero remains valid while negative grids remain invalid.
  The referenced soldiers, corpses, and structures retain their existing
  repositories and lifetimes. All five scattered save fields retain their
  original positions and widths; v101 conversion clears this later domain.
  `SoldierPendingActionComponent` owns the persistent action plan previously
  split between `STRUCT_AIData` and flat `TacticalActor`: selected action,
  animation-transition count, five action-dependent payloads, door operation,
  queued-AI special data, and interruption marker. Fresh soldiers now start
  with the explicit no-action sentinel, and the transition count saturates
  rather than wrapping during pathological animation churn. Current-action
  payload cleanup deliberately leaves queued-AI and interruption state
  independent. Target incarnation, path-search source, launcher choice, and
  deferred callbacks remain runtime-only in
  `SoldierPendingActionRuntimeState`. Every established save position and
  visitor width remains unchanged, and v101 conversion retains all ten values.
  Current and turn-start action points now have one private
  `SoldierActionPointComponent` owner. Turn creation, turn snapshots, and
  forced zero-AP transitions update the pair through named operations, while
  authoritative multiplayer reconciliation can still update only the current
  budget without changing packet layout.
  Tactical collapse, breath-triggered collapse, recovery duration, the
  sleep-drug timer, and strategic fatigue collapse now have a separate private
  `SoldierCollapseComponent` owner. Named collapse and recovery operations
  preserve the intentionally independent breath, sleep-drug, and strategic
  fatigue lifecycles while the serializer retains every established field
  position and width.
  `SoldierPerceptionComponent` separately owns sensory range, directional
  movement-noise memory, personal noise grid/volume, normal and monster smell,
  heard-noise elevation, blindness and deafness lifetimes, and X-ray source and
  activation time. Named operations expose the recovery edge that must refresh
  sight, bound blindness extensions, and keep per-turn noise cleanup independent
  from longer-lived effects. Opponent-list knowledge and render visibility
  remain outside this boundary.
  `SoldierAwarenessComponent` owns the complementary player-knowledge state:
  current tactical visibility, the last visibility consumed by rendering, new
  opponent discovery count, the fixed per-observer opponent table and live
  opponent count, and movement distance used to expire stale knowledge. Named
  visible, hidden, indeterminate, fade, render-sync, discovery, and
  forget-distance operations replace scattered magic-state mutations; both
  narrow counters saturate rather than wrapping.
  `SoldierCamouflageComponent` owns the applied and equipment-derived
  camouflage values for jungle, urban, desert, and snow terrain. Shared
  operations now provide the signed, bounded terrain total used by line of
  sight, the strongest non-negative total displayed by tactical and strategic
  UI, and the applied-only total used by camouflage kits. Item definitions and
  their XML representation remain unchanged.
  `SoldierEmploymentComponent` owns the strategic engagement lifecycle:
  contract start, end, and accumulated length; mercenary classification;
  medical deposit and life-insurance terms; renewal bookkeeping; dismissal;
  re-signing eligibility; contract price-change acknowledgement; competing
  contract decisions; and the per-soldier hospital modifier. Hiring, personnel,
  insurance, contract, dialogue, tactical, and AI code now share that owner.
  Profile economics and the transient `MERC_HIRE_STRUCT` request remain
  separate adapters.
  `SoldierAssignmentComponent` owns the complementary strategic duty
  lifecycle: current and previous assignments, training choice and elapsed
  time, squad-merge intent, assignment-specific facility and repair targets,
  completion/idle status, sleep and forced-wake state, fatigue feedback,
  item-moving, and mini-event context. Strategic position, travel path, and
  vehicle occupancy remain separate domains. Named repair, sleep/wake, fatigue,
  and subsidiary-context transitions prevent a duty change from retaining
  stale state.
  `SoldierDeploymentComponent` now owns that separate strategic-placement
  domain: sector coordinates, movement-group and vehicle membership, tactical
  insertion, traversal origin, off-world staging, between-sector transit,
  mission-exit participation, landing-zone arrival policy, arrival
  bookkeeping, and the Unfinished Business helicopter arrival get-up timer
  and phase flags. Named sector, transit, mission-exit, insertion, traversal,
  vehicle, arrival, and arrival get-up transitions keep related values
  coherent. The existing strategic route pointer remains a boundary adapter
  rather than becoming component-owned content. The redundant per-soldier live
  group pointer has been retired: `groupId()` is the sole soldier-side
  authority, and application code resolves a live `GROUP` through the strategic
  group repository only when needed.
  `SoldierVehicleStateComponent` owns the two complementary tactical record
  links: the signed index used when a vehicle soldier resolves its live
  `VEHICLETYPE`, and the typed soldier identity used when a remote robot
  resolves its controller. This tactical vehicle index is deliberately
  separate from `SoldierDeploymentComponent::vehicleId()`, which represents
  strategic passenger membership. Vehicle records and the soldier repository
  remain application adapters; no content-facing vehicle definition changes.
  `TacticalActorRobotics` is the sole live-behavior boundary around that
  controller identity. It validates repository slots, equipped remotes,
  profiles, player-team bounds, sectors, and shared travel context before
  exposing a controller, and repairs stale associations when equipment or
  strategic placement changes. Tactical, strategic, UI, dialogue, and
  autoresolve callers no longer read the persisted slot directly. Robot
  status flags, item flags, assignments, profiles, and save fields retain
  their established data formats.
  `TacticalActorMobility` now owns the complementary live movement and posture
  decisions: water depth, movement-mode validation, movement animation
  selection from the current stance, stance transitions, backpack climbing,
  world-aware stance validation, cover adjacency, and the disease-limited
  fast-movement edge. It rejects malformed animation, movement-mode, item,
  profile, direction, and grid state before reaching legacy lookup tables or
  world structures; current-animation posture queries also stay inside this
  guarded boundary. `TacticalActorWeaponHandling` owns dual-wield eligibility,
  burst pairing, alternative holding modes, and weapon mounting. Inventory,
  animation, vehicle, seat, profile, direction, and neighbouring-actor indexes
  are bounded at that boundary. These are separate compiled domains rather
  than methods on the aggregate; item, weapon, vehicle, map, XML, and Lua
  formats remain unchanged.
  The established equipment, modifier, and assignment-productivity boundaries
  are now physically compiled as `TacticalActorEquipment`,
  `TacticalActorModifiers`, and `TacticalActorAssignments` translation units
  rather than remaining implementation islands inside `Soldier Control.cpp`.
  Equipment owns weapon/attachment selection, external feeding, inventory
  cooldown and hand swaps, flashlights, sector drops, and riot-shield lifetime.
  Modifiers owns bounded background lookup plus derived combat, perception,
  morale, interruption, body, and interaction values. Assignment productivity
  owns sleep recovery and burial, construction, administration, and exploration
  output. Sleep recovery now rejects an absent profile or non-positive maximum
  health before entering the older profile calculation. Headless tests exercise
  empty, valid, and malformed inputs, while the architecture check requires all
  45 operations in their dedicated sources, requires those sources in the
  tactical build, and rejects definitions returning to the monolith. Soldier,
  item, profile, background, facility, map, XML, Lua, save, and network formats
  remain unchanged.
  The covert identity, dragging, and spotter boundaries are likewise compiled
  independently as `TacticalActorCovertOps`, `TacticalActorDragging`, and
  `TacticalActorSpotting`. CovertOps owns disguise appearance, recognition,
  exposure, and spy-assignment output. Dragging owns person, corpse, and
  structure eligibility plus order and cancellation state. Spotting owns
  preparation, target eligibility, and the bounded team best-spotter bonus.
  Dragging rejects malformed animation, grid, level, direction, corpse, and
  target state before reading legacy animation or world tables; spy output
  rejects invalid strategic sectors before indexing sector coolness. Headless
  tests cover empty and malformed actors and targets, and the architecture
  check requires all 28 operations in their dedicated compiled sources and
  prevents their definitions from returning to `Soldier Control.cpp`. Uniform,
  item, corpse, profile, map, save, network, XML, Lua, and mod formats are not
  changed by this ownership move.
  The final domain-implementation islands in `Soldier Control.cpp` are now
  compiled independently as `TacticalActorSkills`, `TacticalActorRadio`,
  `TacticalActorDisease`, and `TacticalActorTurncoats`. Skills owns trait-skill
  eligibility, execution, and requirement presentation. Radio owns equipment
  resolution, artillery, jamming, scanning, listening, reinforcement calls,
  and team signal queries. Disease owns infection state and derived protection,
  resistance, and diagnosis rules, while Turncoats owns conviction and tactical
  activation. Headless tests exercise malformed skill, item, sector, disease,
  profile, target, animation, and configuration inputs. Architecture CI requires
  all 37 operations in their dedicated compiled sources and prevents their
  definitions from returning to the monolith. This completes physical isolation
  of the established TacticalActor domain namespaces; it does not alter campaign,
  item, trait, disease, profile, localization, save, network, XML, Lua, or mod
  formats. The aggregate constructor, destructor, complete component reset, and
  compatibility name resolution are physically isolated in `TacticalActor.cpp`;
  no `TacticalActor::` definition remains in `Soldier Control.cpp`. The
  aggregate declaration and inline component accessors now live in the focused
  `TacticalActor.h`; `Soldier Control.h` is now a strictly include-only
  compatibility facade. Architecture CI validates every non-comment facade
  line as a pragma or include, so it cannot regain declarations or behavior.
  A standalone compile guard includes the aggregate header without the legacy
  soldier-control surface, and architecture CI rejects the declaration moving
  back. Every production implementation under Editor, Ja2, Laptop, modular AI,
  Multiplayer, Strategic, Tactical, TacticalAI, TileEngine, Utils, and SGP now
  enters the aggregate through `TacticalActor.h` and focused collaborators
  rather than including `Soldier Control.h`. `Soldier Control.cpp` is retired
  from both the source tree and tactical build; no production translation unit
  retains the umbrella import. The headless source-compatibility harness
  deliberately retains the include-only facade, and the boundary checker scans
  the complete application implementation set to keep the dependency and
  implementation file from returning.
  The application-header boundary is now complete: the final 30 tactical,
  TacticalAI, and strategic service headers compile independently while
  keeping `TacticalActor` incomplete. The route-node layout moved to
  `Strategic Path Types.h`, the fixed map-placement patrol capacity to
  `Soldier Patrol Types.h`, and the reserved profile sentinel to
  `Soldier Profile Constants.h`. Palette-replacement declarations used by
  lower-level display utilities now live in `Soldier Palette.h`;
  stable voice-table indices live with `TacticalActorBattleSounds.h`;
  stable profile-background flag bits live in `Soldier Background Types.h`;
  serialized status and feature masks live in `TacticalActorStateFlags.h`;
  employment classification codes live in `TacticalActorEmploymentTypes.h`;
  animation intent sentinels and post-hit/turning state live in
  `TacticalActorAnimationState.h`; pending interactions and physical-throw
  actions live in `TacticalActorPendingActionTypes.h`; movement-stop reasons
  live in `TacticalActorMovementState.h`; quote-history and blood-trail schema
  values live in `TacticalActorQuoteFlags.h` and
  `TacticalActorBloodState.h`; and skill IDs, damage reasons, long-action IDs,
  interrupt dispatch, and replicated event wrappers live with their focused
  actor domains. `Animation Data.h` owns animation-profile layouts,
  `Grid Direction.h` owns direction helpers, `Soldier Drug Types.h` owns the
  persistent drug-effect indices/capacity, `Soldier Stat Types.h` owns stat
  display masks and timing, `Taunt Types.h` owns the external taunt bit schema,
  and `TacticalDestinationTypes.h` owns occupancy-query modes. Transient event
  and gas-hit bits stay with `TacticalActorStateFlags.h`; debug validation,
  crow behavior, replicated-event translation, and the facing-movement adapter
  are compiled by their focused actor sources rather than `Soldier Control.cpp`.
  Direction math is compiled from `Grid Direction.cpp`, palette loading and
  replacement from `Soldier Palette.cpp`, and profile gear/record construction,
  copying, checksum, and legacy conversion from `Soldier Profile Records.cpp`.
  Named `TacticalActorPredicates` replace facade-owned posture,
  civilian, and neutral-target expressions and reject malformed animation
  state before indexing animation tables. `Soldier Palette.h` owns uniform IDs,
  clothing-palette records, and palette contracts. Front-arc, spread-target,
  and unblit capacities now alias their owning components; civilian-name
  capacity belongs to `Civ Quotes.h`. Bandaged-health calculation is a tested
  `TacticalActorConditions` query. Player-team revival and battle-sound preload
  orchestration are exposed by `TacticalActorLifecycle` and
  `TacticalActorBattleSounds`, with legacy adapters retained there. These values
  and declarations no longer have duplicate definitions in the soldier-control
  facade; the shared trait-stage predicates are declared by `Soldier Profile.h`;
  `Soldier Control.h` re-exports these focused contracts for compatibility.
  The player light-option refresh also moved beside the personal-light domain
  in `TacticalActorLighting.cpp`; load, environment, and input callers enter
  through `TacticalActorLighting.h` instead of the monolith.
  The headless build compiles every migrated header in a separate translation
  unit so include order cannot conceal an ownership regression: the 30
  actor-facing service/API headers must also keep `TacticalActor` incomplete,
  while 35 focused compatibility/schema contracts each compile standalone.
  Compile-time assertions pin their established layouts, capacities, enum
  order, sentinels, and overlapping flag values. Runtime headless coverage pins
  civilian/militia and posture classification, malformed animation rejection,
  and the established neutral-target exceptions. Architecture CI rejects a
  direct `Soldier Control.h` import from every application header and production
  implementation under Editor, Ja2, Laptop, modular AI, Multiplayer, Strategic,
  Tactical, TacticalAI, TileEngine, Utils, and SGP. Headers with inline actor
  behavior include the focused
  `TacticalActor.h` explicitly. `Utils All.h` is the sole intentional
  compatibility umbrella. Headless coverage also retains the light refresh's
  option-preserving render invalidation. Route-node, patrol-array, profile-ID,
  animation-profile, drug-effect, quote/blood, action, skill, status/feature,
  employment, old inventory, food-table, map, save, network, XML, Lua, and mod
  representations are unchanged.
  `TacticalActorRangedActions` owns the complementary live ranged-weapon
  lifecycle: fire initiation, readying toward a target or facing, lowering a
  ready weapon, and refreshing fire mode, scope, barrel, service, and
  animation state after a hand-item change. Event, AI, animation, tactical UI,
  item, and weapon callers enter that one boundary; the four former
  `TacticalActor` fire/ready/refresh façades are retired. Tactical-world,
  actor, grid, level, direction, animation, inventory, item, and weapon indexes
  are validated before legacy tables or world state are used, and rejected
  requests do not partially update targeting or weapon-mode state. Existing
  weapons, attachments, animations, sounds, network commands, maps, XML, Lua,
  save data, and installed mod formats are unchanged.
  `TacticalActorWorldPlacement` owns the actor-to-world placement lifecycle:
  removing an actor's merc-layer nodes, applying precise coordinates and their
  route destinations, changing the authoritative grid, and updating projected
  height and elevation. Tactical, strategic, editor, multiplayer, Lua,
  animation, vehicle, save, and event-pump callers now enter four bounded
  operations instead of nine aggregate/global position façades. The domain
  keeps `SoldierPositionComponent`, world nodes, animation footprints,
  personal lighting, vehicle passengers, terrain transitions, reservations,
  and adjacency counts synchronized as one application-side transition. It
  rejects unavailable worlds, malformed actor/animation/level/grid state, and
  non-finite coordinates or heights before mutation. Existing map geometry,
  animation data, network events, schedules, saves, Lua calls, and installed
  content formats are unchanged.
  `TacticalActorRouteExecution` owns the complementary live route lifecycle:
  requesting and continuing paths, pausing movement when APs are exhausted,
  stopping at a synchronized grid and facing, returning to a stationary
  stance, and halting for a sighting. Tactical, AI, strategic, multiplayer,
  Lua, event-pump, and retained simulation-command callers now enter seven
  bounded operations instead of seven aggregate movement façades and the
  former global continuation helper. The domain
  keeps path buffers, destinations, pending actions and animations, medical
  service cancellation, movement reservations, UI ownership, vehicle sound,
  and stop/path replication coordinated as complete transitions. It rejects
  unavailable tactical worlds and malformed actor, animation, body, level,
  grid, direction, path-buffer, movement-animation, origin, and vehicle state
  before mutation. Existing pathfinding, animations, network commands, maps,
  schedules, saves, Lua APIs, and installed content formats are unchanged.
  `TacticalActorOrientation` owns the complementary live stance and facing
  lifecycle: stance transitions, movement destinations, desired and current
  facing, multi-tile turn selection, and per-frame vehicle or infantry turn
  advancement. Tactical, strategic, editor, multiplayer, Lua, event-pump,
  simulation-command, and actor-domain callers now enter five bounded
  operations instead of six aggregate methods and two global turn helpers.
  The domain keeps AP and breath costs, prone transitions, animation
  footprints, structures, flashlights, sight/UI ownership, vehicle sounds,
  and passenger rotation coordinated as complete transitions. It rejects an
  unavailable tactical world and malformed actor, animation, stance, grid,
  direction, movement, queued transition, high-resolution facing, hit-turn,
  passenger, or vehicle state before mutation. Existing animation data,
  pathfinding, network messages, replay commands, maps, schedules, saves, Lua
  APIs, and installed content formats are unchanged.
  `TacticalActorConditionPresentation` owns the localized food, disease, and
  sleep description boundary for tactical and strategic actor tooltips. The
  two complete status tooltips use one ordered `appendSummary` operation,
  while tactical panels can request disease text alone. The aggregate
  `PrintFoodDesc` and `PrintSleepDesc` façades and the presentation operation
  on `TacticalActorDisease` are retired; the disease domain remains the owner
  of disease rules and magnitude. Null destinations, vehicles, and missing or
  malformed profiles are rejected before profile-dependent sleep evaluation.
  Existing localization strings, food and disease definitions, assignment
  rules, XML, Lua, save, and network formats are unchanged.
  `TacticalActorAiBehavior` now owns the remaining small AI state transitions
  that previously leaked through aggregate methods: exclusive AI-control
  selection, initial-AP and flanking queries, animation-specific merc cowering
  teardown, bounded retreat counters, radio animation selection, and
  boxer-flag cleanup. Team
  repository scans, animation state, body type, visibility, grid, and tactical
  world availability are validated at this boundary.
  `TacticalActorLongActions` owns the complete begin/update/cancel lifecycle
  for fortification, fortification removal, and hacking. It validates actor,
  world, action, animation, inventory, item, direction, target-grid, structure,
  and AP-cost state before consulting legacy tables, while preserving the
  established animation, skill-growth, Lua callback, and AP/BP behavior.
  `TacticalActorPrisonerOperations` separately owns strategic interrogation
  availability and tactical adjacent-prisoner release. Sector, facility,
  direction, world-grid, repository, and prisoner-flag bounds are checked
  before state changes. The fourteen former `TacticalActor` façade methods are
  retired and guarded against returning. Installed maps, facility definitions,
  items, XML, Lua, audio, art, and other mod-data formats are unchanged.
  `TacticalActorMedicalServices` now owns the live AI-medic decisions and both
  sides of the medic/patient service relationship. It bounds world, grid,
  level, direction, animation, inventory, item, repository, and target state;
  stale partner IDs and corrupt provider counts are reconciled during
  teardown. `TacticalActorDamageQueue` separately owns deferred tactical
  damage replacement, exactly-once delivery, and explicit cancellation.
  Nine additional aggregate methods were retired for these two compiled
  domains. Treatment rules, items, traits, maps, XML, Lua, art, audio, and all
  other installed mod-data formats remain unchanged.
  `TacticalActorMedicalTreatment` now owns both live-sector and abstract
  strategic wound treatment plus critical/starvation-damage accounting and
  restoration. The four former aggregate/global entry points are retired, and
  the treatment boundary validates kit IDs/stacks, animation state, action
  points, profile ownership, and surgery consumption before touching legacy
  tables. Tactical, auto-bandage, auto-resolve, assignment, quest, dialogue,
  and AI callers all use the compiled domain. Existing medical items, trait
  values, XML, maps, Lua, and other installed mod-data formats are unchanged.
  `TacticalActorMedicalSession` now owns the bounded first-aid AP cost,
  initiation, and the providing-aid animation transition. It validates
  tactical-world, grid, level, direction, animation, inventory, item, profile,
  repository, and patient state before establishing the two-sided service
  relationship. The final `EVENT_SoldierBeginFirstAid` aggregate façade and
  `GetAPsToBeginFirstAid` global are retired, and the stationary-stance
  monolith delegates its medical transition to this domain.
  Existing medical items, traits, dialogue/Lua events, maps, animation data,
  and other installed mod-data formats are unchanged.
  `TacticalActorFieldOperations` now owns ten bounded actor-to-world tool
  operations: fence cutting, repair, refuelling, corpse blood collection,
  door-alarm attachment, fortification, interactive structures, robot
  reloading, and window inspection/breaking. The corresponding aggregate
  methods and the unbounded `DoInteractiveAction` global are retired. Each
  entry validates tactical-world lifetime, actor/grid/level/direction and
  animation state, plus the relevant inventory item, repository target,
  corpse, door, structure, or interactive-structure index before touching
  legacy tables. Existing items, maps, XML, Lua actions, sounds, animations,
  art, and all other installed mod-data formats are unchanged.
  `TacticalActorCombatActions` owns bounded blade, punch, and throwing-knife
  initiation, while `TacticalActorExplosives` owns bomb placement, tripwire
  disarming, detonator use, self-detonation, and inventory-explosion effects.
  Six additional aggregate `EVENT_Soldier*` methods are retired. Both domains
  reject unavailable tactical worlds and malformed actor, target, animation,
  inventory, item, or world-item state before accessing legacy tables.
  Existing weapons, explosives, maps, XML, Lua, animations, sounds, art, and
  other installed mod-data formats are unchanged.
  `TacticalActorCombatActions` now also owns martial-arts animation
  continuation and its bounded target/awareness/audio selection.
  `TacticalActorCombatReactions` owns the aggregate cower-flag transition,
  fall intent, and the one-tile fallback and two-tile flyback path setup shared
  by tactical AI, hit resolution, collapse handling, and animation playback.
  The animation-specific merc teardown remains in `TacticalActorAiBehavior`;
  five more aggregate methods are retired. The boundaries reject unavailable
  worlds, robots asked to cower, and malformed actors, targets, animations,
  body types, directions, levels, grids, movement-cost storage, path capacity,
  or face indexes before accessing legacy tables. Repeated requests for the
  current cower posture remain idempotent. Existing combat rules, maps,
  movement costs, animations, audio, art, XML, Lua, and network formats are
  unchanged.
  `TacticalActorAnimationSelection` now owns fire, fall, and weapon-ready
  animation choice for tactical orientation, ranged actions, route settlement,
  UI, points, overhead, and tactical AI. `TacticalActorDamageFeedback` owns
  the complete immediate hit-presentation layer: scream-volume calculation,
  generic and gunfire/explosion/blade/punch/vehicle reactions, uniform-damage
  flags, floating damage-cursor activation, the one-second battle-grunt
  throttle, and the portrait flash shown for an in-sector actor on the tactical
  screen or for any actor on a non-tactical screen. The legacy
  `Select*Animation`, `PickSoldierReadyAnimation`, `CalcScreamVolume`,
  `DoGenericHit`, `SoldierGotHit*`, and `SetDamageDisplayCounter`
  definitions no longer live in `Soldier Control.cpp`; production callers use
  the two compiled domains directly. Actor body, animation, item, direction,
  profile, NPC sound-set, and face-registry indexes are validated before legacy
  tables can be reached. Existing animation and damage rules, battle sounds,
  portraits, UI timing, uniform flags, XML, Lua, saves, and network formats are
  unchanged.
  `TacticalActorProfileClassification` owns the optional generated-soldier
  profile-table classification shared by actor creation and display-name
  resolution. It maps only the three enemy and three militia soldier classes
  to their established six table indexes when the corresponding profile
  feature is enabled; unrelated teams, cross-team classes, disabled tables,
  and malformed class values resolve to no table. The aggregate
  `GetSoldierProfileType` façade is retired, so palette, body, trait, and name
  consumers enter the same compiled policy. Existing soldier-profile XML,
  table ordering, generated identities, palettes, traits, names, saves, Lua,
  and network formats are unchanged.
  Reset ownership now terminates at the canonical components instead of
  crossing generic aggregate façades. Turn start clears temporary stat
  modifiers through `SoldierConditionComponent`, the platform clock-overflow
  recovery resets `SoldierStatProgressComponent`, and actor creation, reuse,
  and post-load cleanup reset `SoldierRuntimeComponents` directly. The
  redundant `ResetExtraStats`, `ResetSoldierChangeStatTimer`, and
  `InitializeExtraData` methods are retired and ratcheted against returning.
  Component layout, initialization semantics, save bytes, campaign behavior,
  and installed content formats are unchanged.
  `TacticalActorRecovery` owns sleep-dart application, breath-collapse
  detection, collapse execution, and get-up progression. The two former
  aggregate methods plus the global collapse entry point and sleep-dart helper
  are retired; hit resolution, turn handling, animation, boxing, explosions,
  and combat reactions enter the same bounded domain. It validates tactical
  world lifetime and actor, profile, body, animation, direction, level, grid,
  and get-up structure state before consulting legacy tables. Existing combat
  and fatigue rules, items, maps, animations, dialogue, audio, XML, Lua,
  network behavior, and other installed mod-data formats are unchanged.
  `TacticalActorInteractions` now also owns the bounded person-to-person
  action and conversation boundaries: resolved conversation initiation and
  civilian, militia, trader, surrender, volunteer, and NPC dialogue routing;
  chat teardown; standing or low-posture item-transfer animation routing; item
  giving; handcuffing; equipment or consumable application; blood collection;
  and splint application. Seven aggregate methods and the global
  volunteer-recruitment helper are retired. Stable
  simulation commands retain delayed target identities and pass resolved
  actor references into the domain. Target identity and location, actor
  world/animation state, profile, dealer, strategic sector and town bounds,
  inventory stacks and item IDs, handcuff/splint/blood-bag flags, captive
  inventory, and replacement blood-bag creation are validated before
  mutation. `PickDropItemAnimation` is retired: pickup and drop callers enter
  `beginItemTransfer`, which preserves the deferred standing animation and the
  immediate crouched/prone completion. Failed give-item continuations no longer
  expose an uninitialised target, zero-weight items cannot divide resistance
  checks, and a missing replacement blood bag no longer consumes the empty
  bag. Existing items, traits, maps, XML, Lua, dialogue, animations, and other
  installed mod-data formats are unchanged.
  `TacticalActorLighting` owns the player-merc personal-light lifecycle:
  bounded creation, recreation, destruction, positioning, and the merc render
  node's personal-light shade levels. Five aggregate light methods plus the
  selected-soldier recreation and personal-light-level global helpers are
  retired; equipment changes, squad activation, tactical input, AI inventory
  changes, base-light updates, and the existing light-option loop enter the
  same domain. The boundary validates tactical-world lifetime, actor identity,
  team, profile, body, animation, grid, level, inventory and attachment shape,
  item indexes, light handles, and projected tile coordinates before accessing
  legacy lighting and item tables. Destruction remains idempotent and clears a
  malformed handle without indexing the light-sprite table. Existing lighting
  templates, vision bonuses, maps, render behavior, settings, XML, Lua, art,
  and other installed mod-data formats are unchanged.
  `TacticalActorTurnBudget` owns the bounded per-turn action-point grant and
  refresh lifecycle: carry-over limits, calculated grants, absolute minimum
  and maximum caps, turn-start snapshots, and the one-shot no-AP transition.
  The aggregate `CalcActionPoints` and `CalcNewActionPoints` methods are
  retired; editor creation, combat entry, turn handling, path and attack-cost
  calculations, and tactical AI all enter the compiled domain. The boundary
  validates body, team, profile, difficulty, health, inventory, item, stack,
  attachment, and tactical-vehicle state before consulting legacy tables.
  The existing `SoldierActionPointComponent` remains the storage owner, and AP
  constants, traits, difficulty bonuses, drugs, items, XML, Lua, maps, saves,
  and network formats are unchanged.
  `TacticalActorTurnMaintenance` owns the per-actor turn-start upkeep that
  expires one-turn flags, ages skill counters and cooldowns, closes muzzle
  flashes and invalid radio work, resolves uncovering, bounds robot X-ray
  activation, records battle participation, and reapplies eligible disguises.
  `TacticalActorTurnLifecycle::beginTurn` owns the complete turn-start
  orchestration and delegates that focused upkeep to `maintainAtTurnStart`.
  Both `EVENT_BeginMercTurn` and the aggregate `SoldierPropertyUpkeep` façade
  are retired. Robot utility slots and item IDs are validated before
  consulting item tables; established flag timing, covert, radio, robot,
  incident-report, item, XML, Lua, save, and network behavior is otherwise
  unchanged.
  The final behavioral façade extraction leaves `TacticalActor` as the
  canonical component aggregate rather than an application service. Actor
  allocation, teardown, and revival enter `TacticalActorLifecycle`;
  transactional palette rebuilding enters `TacticalActorAppearance`;
  state changes and animation initialization enter
  `TacticalActorAnimationTransitions`; immediate hit interpretation and life,
  breath, bleeding, attribution, and death resolution enter
  `TacticalActorDamageResolution`; battle-sound policy and playback enter
  `TacticalActorBattleSounds`; and roof-fall checks plus interpolated movement
  enter `TacticalActorLocomotion`. Crow shadow synchronization, tactical event
  dispatch, beta validation, direction math, palette replacement, and profile
  record lifecycle now also compile from their focused owners. Architecture CI
  requires every owner in the tactical build and rejects any of those
  definitions returning to `Soldier Control.cpp`. Initialized directional sight ranges,
  limited and tunnel vision, light and weather adjustment, monster smell,
  cowering, gas, and vehicle visibility constraints enter
  `TacticalActorVisibility`. Their fourteen former member entry points are
  absent from the aggregate, the former global visibility helpers and range
  state are retired, and all production callers use the compiled domains.
  Only storage initialization and compatibility name resolution remain as
  `TacticalActor::initialize` and `TacticalActor::GetName`; those operations and
  the constructor/destructor are compiled from `TacticalActor.cpp` rather than
  from the legacy soldier-control monolith. The aggregate declaration is
  likewise isolated in `TacticalActor.h`, while `Soldier Control.h` preserves
  source compatibility by including that focused header rather than owning the
  class. Extracted actor implementation units include the focused aggregate
  header directly and have no direct dependency on the legacy soldier-control
  facade. Twenty-two pointer-only laptop, strategic, tactical, and tile-engine
  API headers likewise forward-declare the aggregate and include only the value
  types they own; a standalone compile target and architecture ratchet prevent
  the broad compatibility facade from returning through those public seams.
  Stable soldier-class codes and enemy/militia classification policy now live
  in `Soldier Class.h`, with `Soldier Control.h` retaining a compatibility
  include. `opplist.h` explicitly owns its team and soldier-capacity dependency
  instead of receiving it transitively from an unrelated actor API.
  Architecture CI requires each extracted source in the tactical build,
  rejects restored declarations, definitions, or calls to retired entries,
  and requires headless coverage for every new operation. Visibility rejects
  unloaded worlds and malformed actor, grid, level, direction, profile, body,
  team, vehicle, or light references before legacy table access. Existing
  actor save layout, animation/network events, combat and visibility rules,
  sounds, palettes, maps, XML, Lua, and installed mod formats are unchanged.
  `TacticalActorAnimationFrames` owns bounded render-frame resolution from an
  actor's current animation surface, animation code, world or extended facing,
  and per-direction frame layout, including the fixed frame used while frozen.
  The aggregate `CryoAniFrame`, `ConvertAniCodeToAniFrame`, and
  `SpriteDirForSurface` methods are retired; editor previews, animation-script
  progression, animation-state setup, and world rendering enter the compiled
  domain. The boundary validates animation-state, surface, eight-direction and
  extended-direction indexes plus video-object frame counts before indexing
  legacy animation tables. Existing animation scripts and assets, rendering,
  maps, XML, Lua, saves, and network formats are unchanged.
  `TacticalActorAnimationTiming` owns animation-delay calculation, tactical
  speed adjustment, per-team turn-speed factors, timer refresh, and fast-turn
  timing. `TacticalActorAnimationGeometry` owns current-frame dimensions and
  offsets plus the render bounding-box refresh. Animation transitions,
  orientation, placement, team-turn, visibility, and overhead callers now use
  those two bounded services instead of the former soldier-control globals.
  Both services reject malformed animation, body, terrain, direction,
  inventory, surface, video-object, and frame state before legacy table access;
  failed geometry refreshes leave the last complete render box unchanged.
  `TacticalActorMobility` additionally owns legacy movement-mode validation and
  selecting the movement animation implied by the current stance, while
  `TacticalActorRouteExecution::continueMovement` owns the complete AP-checked
  continuation transaction. `RenderPaletteEffects` is the shared,
  actor-independent owner of shade, enemy-glow, grey-glow, and effect-palette
  generation used by both actor appearance and logical body palettes. The
  unused full-tile occlusion implementation and its uncalled entry point were
  retired rather than moved. Architecture CI requires each new owner in the
  tactical build, standalone-compiles its public contract, requires live and
  malformed-state headless coverage, and prevents the superseded timing,
  geometry, mobility, route, palette, and occlusion implementations from
  returning to `Soldier Control.cpp`. Animation scripts and assets, palette
  source data, rendering output, maps, items, saves, network events, XML, Lua,
  and installed mod formats are unchanged.
  The final soldier-control implementation is now retired. Turn bleeding and
  damage cadence compile from `TacticalActorBleeding`; vehicle and footstep
  audio from `TacticalActorMovementAudio`; improved-interrupt resolution from
  `TacticalActorInterrupts`; new-situation cancellation and hip-fire stance
  policy from `TacticalActorAiBehavior`; and big-merc and suspicious-action
  selection from `TacticalActorAnimationSelection`. Consumable application,
  gas-mask checks, pickup and stealing actions, trait classification and squad
  leadership queries, and roof-marker placement compile from
  `TacticalActorConsumables`, `TacticalActorEquipment`,
  `TacticalActorInteractions`, `TacticalActorSkills`, and
  `TacticalActorWorldPlacement`. The force-animation and path-through-people
  compatibility globals moved to their animation-transition and route-execution
  owners, the health/strength threshold table is an inline value contract, and
  the unused translucency switch was removed. Focused headers retain the legacy
  free-function spellings where source compatibility requires them, while
  `Soldier Control.h` only re-exports those contracts. Architecture CI forbids
  the retired file and build entry, requires each owner and standalone contract,
  and pins malformed actor, item, vehicle, world, AI, animation, trait,
  consumable, interaction, and interrupt inputs in the headless suite. This
  ownership closure changes no save, network, campaign, content, map, item,
  animation, audio, XML, Lua, or installed-mod format.
  `TacticalActorAnimationFootprint` owns the animation-profile tiles projected
  into the tactical merc layer for hit-location selection. Animation changes,
  world placement, and facing updates use `add`, `addForSurface`, and `remove`;
  cursor targeting traverses the same placeholder nodes through
  `nextWorldNode`, while `flagsAtGrid` provides the bounded profile query. The
  aggregate `HandleAnimationProfile` and `GetProfileFlagsFromGridno` methods,
  their declaration-only global wrappers, and the free `GetAnimProfileFlags`
  world helper are retired. The domain validates world storage and dimensions,
  animation state, body/inventory resolver inputs, surface and signed profile
  indexes, profile storage, direction, tile storage, and every projected grid.
  Tiles outside the current map remain skipped, and a failed multi-tile add is
  rolled back rather than leaving a partial footprint. Existing binary
  animation-profile data, hit-location flags, cursor behavior, maps, rendering,
  XML, Lua, saves, and network formats are unchanged.
  `TacticalActorTraversal` owns roof ascent/descent, fence and window jumps,
  and wall-climb initiation. Player, tactical-AI roof/window, and moving-path
  fence producers now all enter through `TraverseObstacleCommand`; only its
  compatibility executor calls the bounded domain. Retained AI and path forms
  carry exact issued actor and route preconditions, while player intent retains
  its sentinel-only shape. Six aggregate traversal methods and a duplicate
  unused wall-descent helper are retired. The boundary validates tactical-world
  lifetime, actor identity and health, body/animation state, route bounds,
  directions, levels, destination grids, occupancy, and action points before
  starting an animation or teleport fallback. Structure discovery, cost
  calculation, blocked-tile waiting, and animation completion deliberately
  remain executor-side traversal mechanics. Existing maps, structures,
  animation data, AP settings, XML, Lua, art, sounds, saves, and legacy multiplayer packet
  formats are unchanged.
  `SoldierScheduleComponent` owns the NPC schedule execution boundary shared
  by the editor, strategic events, tactical AI, animation, and movement:
  schedule identity, current action progress, and the door grid/phase used to
  resume a route after an open-door animation. Named begin, complete, consume,
  cancel, and progress transitions keep paired door state coherent and bound
  malformed progress instead of overflowing it. Placement records, schedule
  nodes, editor map data, and multiplayer creation packets remain unchanged
  adapters.
  Tactical world placement likewise has one private
  `SoldierPositionComponent` owner rather than fields split between
  `TacticalActor` and its pathing record. It owns precise and integer-projected
  coordinates, turn-start coordinates, initial/current grid, elevation and
  facing, integer and interpolated animation-height adjustment, desired height,
  the advanced-animation staging grid, room, and current/previous terrain.
  Named coordinate and terrain transitions keep their paired representations
  coherent.
  `SoldierFrontArcComponent` owns the adjacent three-direction occlusion
  overlay as paired tile-index/grid entries. The tactical world adapter binds
  or clears each pair atomically when it adds or removes topmost nodes, so
  parallel public arrays cannot drift. The fixed three-entry capacity and
  historical save positions remain unchanged.
  `SoldierMovementHistoryComponent` separately owns the most recently departed
  grid and the bounded two-location memory used to detect AI movement
  oscillation. Named departure, AI reset, observation, and full-reset
  transitions keep history from becoming a second current-position owner and
  preserve the original world-bound loop checks. Tactical route destinations,
  movement cursor,
  fixed-capacity direction list, lookup flags, and blacklist now have one
  private `SoldierPathingComponent` owner as well. Tactical route
  execution has a separate private `SoldierMovementComponent`: the selected
  movement-animation mode, stealth and reverse intent, high-resolution current
  and desired facing, movement-animation direction, animation grid-update
  policy, delayed-tile state, reservations, merc contention, scripted and
  continued destinations, stop reason, coordinated speed override, tactical
  turn ownership, water and UI-speed state, AP exhaustion and pauses, movement
  timing/network delay, presentation motion, and destination-center crossing
  plus the staged strategic-exit wait action no longer live in the generic flag
  bucket or distant public fields. UI, AI, animation, rendering, pathing, and
  simulation-command code consume that one route-execution owner. Named
  operations select stealth/reverse behavior, synchronize extended facing,
  request grid-update suppression, begin and end turns, coordinate pause/AP,
  UI-speed and strategic-exit waits, detect presentation-motion edges, and
  update paired state such as a blocker/direction or crossed X/Y destination
  together.
  `SoldierTurnStateComponent` owns the AI scheduler's moved flag, interrupt duel
  points, previous-interrupt result, starting AP snapshot, saved pre-interrupt
  moved value, and fixed per-opponent interrupt counters. Interrupt begin and
  end capture and restore scheduler state through one explicit seam.
  Current attack target grid, elevation, cube level, previous target grid,
  selected target soldier, engaged opponent, and cached line-of-fire target
  identities now have one private `SoldierTargetingComponent` owner. Tactical
  UI, AI, weapons, simulation commands, animation events, and multiplayer
  adapters all read and mutate that same component instead of independent
  public `TacticalActor` fields. `SoldierAttackSelectionComponent` separately
  owns the selected attacking hand and weapon, weapon and scope modes, and
  ranged and melee body locations. This keeps target geometry independent from
  the means of attack while giving UI, AI, weapons, simulation, and network
  ingress one canonical selection. The melee path-cost optimization has its own
  `SoldierMeleeApproachComponent`, keeping the cached target grid and movement
  mode coupled to their cost and terminal direction without making cache state
  part of target identity. `SoldierFireControlComponent` then owns the mutable
  firing sequence and configuration: editor gun archetype, grenade-launcher
  delay mode, selected multi-barrel mode, burst and autofire progress, bullets
  in flight, the one-based spread cursor and its six fixed targets, recoil and
  counterforce history, initial muzzle offsets, the autofire UI edge state, and
  the active multi-barrel cursor. It also owns the start/end grids for the
  burst-spread drag gesture, with named capture, update, and moved queries
  shared by real-time and turn-based input. Named operations coordinate
  single-shot, burst, autofire, launcher-delay, and barrel selection without
  mixing target choice or presentation-only sound and muzzle-flash handles
  into this simulation boundary. AI dual-wield spread generation is clamped
  after its shot count is doubled, preventing twelve writes into the
  established six-target buffer.
  `SoldierCombatResultComponent` separately owns incoming hit attribution:
  current, previous, and earlier attackers, hit location and reason, per-turn
  hit and pellet counts, accumulated damage, and whether the soldier's most
  recent outgoing attack hit. Its history operations keep killer and assister
  transitions atomic. Floating-number cursor, offset, and direction state live
  in `SoldierDamageDisplayComponent`, so presentation coordinates cannot become
  combat state. Accumulated damage deliberately remains simulation-owned
  because torso-hit and death rules inspect it before the number is rendered.
  `SoldierRenderStateComponent` owns the pointer-free values shared by soldier
  rendering: the five palette-replacement identities, fade mode/level/origin,
  forced-colour and shade policy, muzzle-flash visibility and light handles,
  the unblit rectangle, and the projected bounding box. Named fade,
  muzzle-flash, shade, redraw, and light-lifetime operations keep paired state
  coherent. `RenderPaletteBank` separately owns the base 8-bit and 16-bit
  palettes, 48 lighting shades, 20 glow shades, two effect shades, and the
  borrowed active/forced aliases as one RAII render resource. Copies clone
  owned tables and remap aliases, repository relocation transfers the bank
  without cloning, and palette rebuilds publish only a complete replacement.
  Logical-body palette tables compose the same owner instead of inheriting a
  fake `TacticalActor`, so lighting and rendering now consume one palette
  boundary for actors and layers. Surface, level-node, and background pointers
  remain legacy render-adapter resources.
  `SoldierUiPresentationComponent` owns the wider soldier-local tactical view
  state: portrait flash frame and phase, locator animation/cycles/visibility
  and offsets, interface elevation, panel animation/lifecycle and face
  placement, merc-panel requests, first-time AP/unconscious notifications,
  planned-action overlay, and the enemy-cycle cursor. Named locator, panel,
  notification, and planned-target transitions keep related UI state coherent.
  Render-resource pointers remain outside this component and its render-state
  neighbour rather than becoming view-model state.
  `SoldierCombatContributionComponent` separately owns outgoing militia kills
  and assists plus the fixed 156-slot player-team damage attribution record.
  Named kill, assist, promotion-credit, transfer, and reset operations give
  tactical combat, autoresolve, and militia promotion one authority. Kill and
  assist accrual saturates instead of wrapping during exceptionally long
  battles. All three scattered save sites retain their established positions
  and widths, and v101 conversion now preserves every attribution slot rather
  than silently dropping that historical array.
  `SoldierSuppressionComponent` owns the complementary hostile-fire reaction:
  under-fire aging, shock, per-attack suppression points, accumulated AP loss,
  suppressor identity, and close-call feedback. Combat, AI, turn handling, and
  explosion paths now share this single owner, with named operations coupling
  bullet attribution and bounded AP loss while preserving the established
  point-accumulation behavior.
  Animation transition requests
  now follow the same rule through `SoldierAnimationIntentComponent`: requested
  height, primary and secondary queued animations, queued stance and facing,
  UI turn origin, next-tile stopping, and post-stance continuation have one
  private reset boundary. Accepted transitions advance through a separate
  `SoldierAnimationPlaybackComponent`, which privately owns current and
  previous animation state/code, frame timing, selected render surface/depth,
  and animation subflags. A third private
  `SoldierAnimationActivityComponent` owns the surrounding lifecycle:
  prone-turn mode, pausing, turn-to-completion state, hit and fall phases,
  interruptibility, suppression stance changes, and animation AP-cost
  waivers. Traversal landing forecast and its temporary render-depth override,
  plus random-animation cadence and the last selected random animation, live
  here as well rather than as distant public scratch state. Named operations
  update coordinated lifecycle state together.
  Runtime surface residency has a fourth private boundary:
  `SoldierAnimationCacheComponent` replaces the public two-pointer
  `AnimCache` with fixed-capacity inline storage. Soldier creation cannot fail
  on cache allocation, copied soldiers cannot alias cache buffers, and
  repository record replacement retains the working set with the canonical
  slot used by global surface-usage history.
  `SoldierRenderBindingsComponent` closes the remaining process-local storage
  seam. The face-registry handle, tactical `LEVELNODE*`, and auxiliary
  `TAG_anitile*` now live behind one private accessor; ordinary whole-soldier
  copies start detached, while repository commit and slot-swap paths transfer
  bindings explicitly. This prevents temporary creation, save-load, and test
  records from aliasing a live actor's presentation/world registrations.
  Cleanup remains explicit at the existing face, world, and animation-tile
  lifecycle points because the referenced registries own those objects.
  `SoldierRuntimeComponents` is likewise private to `TacticalActor` and exposed
  only through `runtime()`, so the record has no meaningful mutable public
  storage left.
  The former actor POD prefix is gone. Face, level-node, shadow, roof,
  background, and animation-tile placeholders no longer occupy fake storage in
  `TacticalActor`; the ten-byte compatibility tail and v101 mirror record are
  gone as well. `SaveTacticalActor` and `LoadTacticalActor` visit component
  values explicitly through `XferTacticalActor`, while process-local pointer
  visits remain zero-byte serializer operations and are detached on load.
  Baseline 1003 intentionally rejects earlier saves rather than preserving the
  discarded object layout. Map placements, XML, Lua, multiplayer packets,
  packages, and installed content retain their existing schemas; the ignored
  actor-size map-header slot remains present and is written as zero.

## Legacy runtime-control adapters

The remaining UI/runtime bridge no longer uses the compiled host to decide how
packed key settings are parsed. `Utils/KeyBindingModel` is a dependency-free
codec for the persisted four-byte VK-compatible value, while `Utils/KeyMap.cpp`
is the single SDL key-state adapter and exposes an explicit binding seam for
headless hosts. Windows and non-Windows builds therefore accept identical
configuration text and store identical numeric values.
The legacy pointer adapter performs a bounded scan before creating its string
view. Injected key-state contexts remain caller-owned and are bound/restored on
the polling game thread without concurrent use; their callbacks cannot throw.
Persisted IME/OEM and application-launch values for which SDL3 exposes no
state-bearing scancode remain injection-only and are safely unavailable from
the default adapter.

Legacy frame timing follows the same split. `Utils/LegacyClockScheduler` owns
deadline arithmetic, bounded catch-up debt, configuration transitions, and
clock-discontinuity rebasing as a deterministic fixed-storage model. `Timer
Control.cpp` binds time/input sources and applies scheduled steps to legacy
game state only on its initializing thread. Campaign-specific arrival timing
is activated by the actor deployment component at runtime; Utils contains no
compiled `JA2UB` decision. These are compatibility adapters, not simulation
time APIs: deterministic package/gameplay decisions continue to use simulation
ticks and the campaign clock.

## Compatibility policy

Architecture migration must preserve existing campaign content and mod behavior
deliberately, not accidentally. Pre-release save bytes are not a compatibility
contract; incompatible state changes still fail explicitly rather than being
misread.

1. Save formats carry explicit versions. A supported migration must be tested;
   an intentionally unsupported older version is rejected before
   format-dependent state is read.
2. Legacy globals and numeric handles remain adapters only until all supported
   callers have a replacement; retired mirrors are guarded against returning.
3. Runtime capability defaults match the old build target until a unified
   executable can select packages at startup.
4. Serialized entities use semantic field schemas rather than making in-memory
   `TacticalActor` layout part of the persistence contract.
5. Content API major versions signal breaking contracts. A package may require
   an engine minor version no newer than the running engine supports. Exact
   package requirements compare their opaque version strings byte-for-byte.
6. Deterministic simulation code cannot read wall-clock or render timing as an
   input to rules decisions.
7. Portable identifiers, version labels, and logical asset paths have shared
   byte ceilings so accepted runtime metadata remains archive-compatible and
   cannot bypass payload memory budgets.

## Extraction sequence

1. Keep expanding dependency-free core contracts and enforce their boundary.
2. Introduce interfaces for filesystem, resources, input, audio, rendering,
   clocks, randomness, and logging; bind SDL/SGP implementations in the app.
3. Move world/entity state behind `GameContext` and versioned persistence.
4. Route player, AI, network, and replay actions through simulation commands.
5. Convert JA2/UB/editor preprocessing branches into registered runtime
   capabilities and package hooks.
6. Move campaign bootstrap, quests, maps, dialogue, and item/rules data into
   versioned content packages.
7. Publish the stable engine API/SDK, package schema, examples, and compatibility
   test kit for mod authors.

## Review gates

An engine extraction PR is complete only when:

- dependency direction is no worse and automated boundaries still pass;
- ASan and headless tests pass;
- JA2, UB, and Map Editor release variants build;
- old saves/content remain supported or a tested version migration is included;
- new public contracts state ownership, lifetime, determinism, and versioning;
- campaign-specific behavior does not enter `Engine/Core`.

The installable public surface and external-consumer contract are documented in
[`ENGINE_SDK.md`](ENGINE_SDK.md). The exact completed runtime-campaign boundary
and its ratcheted legacy tail are recorded in
[`CAMPAIGN_RUNTIME_STATUS.md`](CAMPAIGN_RUNTIME_STATUS.md).

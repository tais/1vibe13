# Invoke the actual assertion handler before renderer/VFS initialization. Only
# outgoing UI/save/stacktrace effects are instrumented; process options and the
# fatal exception path are production code.
add_executable(dedicated_coop_assertion_tests
  dedicated_coop_assertion_tests.cpp
  ${CMAKE_SOURCE_DIR}/sgp/DEBUG.cpp
  ${CMAKE_SOURCE_DIR}/sgp/sgp_logger.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedServerOptions.cpp)
target_include_directories(dedicated_coop_assertion_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_definitions(dedicated_coop_assertion_tests PRIVATE
  JA2TESTVERSION)
target_link_libraries(dedicated_coop_assertion_tests PRIVATE
  bfVFS SDL3::SDL3)
target_compile_features(dedicated_coop_assertion_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_coop_assertion COMMAND dedicated_coop_assertion_tests)
add_test(NAME assertion_disabled_coop_options
  COMMAND dedicated_coop_assertion_tests disabled)
add_test(NAME assertion_legacy_dedicated_pvp
  COMMAND dedicated_coop_assertion_tests pvp)

add_executable(coop_campaign_hire_tests
  coop_campaign_hire_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_hire_tests PRIVATE
  ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_hire_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_hire COMMAND coop_campaign_hire_tests)

# Native checked scheduling uses the actual bound queue and dispatcher guard.
# Only legacy notification sinks are observed by the fixture; no callback or
# scheduling implementation is replaced.
add_executable(native_campaign_event_scheduling_tests
  native_campaign_event_scheduling_tests.cpp
  ${CMAKE_SOURCE_DIR}/Strategic/CampaignEventScheduling.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CampaignEventAdapter.cpp)
target_include_directories(native_campaign_event_scheduling_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_definitions(native_campaign_event_scheduling_tests PRIVATE
  JA2TESTVERSION FORCE_ASSERTS_ON)
target_link_libraries(native_campaign_event_scheduling_tests PRIVATE
  JA2::RuntimeAdapter SDL3::SDL3)
target_compile_features(native_campaign_event_scheduling_tests PRIVATE cxx_std_17)
add_test(NAME native_campaign_event_scheduling
  COMMAND native_campaign_event_scheduling_tests)

# Loopback and raw-wire tests link the production SDL3_net transport target.
add_executable(mp_sdl_net_transport_tests
  mp_sdl_net_transport_tests.cpp
)
target_link_libraries(mp_sdl_net_transport_tests PRIVATE SdlNetTransport)
add_test(NAME mp_sdl_net_transport COMMAND mp_sdl_net_transport_tests)

# The embedded legacy host remains engine-coupled, but its untrusted admission
# and fixed-payload primitives are isolated and data-free. This regression pins
# duplicate/full-slot safety, exact lengths, transfer-set parsing, and indices.
add_executable(legacy_server_ingress_tests
  legacy_server_ingress_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/LegacyServerIngress.cpp)
target_include_directories(legacy_server_ingress_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(legacy_server_ingress_tests PRIVATE cxx_std_17)
add_test(NAME legacy_server_ingress COMMAND legacy_server_ingress_tests)

# The hello/challenge is shared by the isolated client and listener without
# importing SDL or listener lifecycle state into either protocol test.
add_executable(coop_handshake_protocol_tests
  coop_handshake_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_handshake_protocol_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_handshake_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_handshake_protocol COMMAND coop_handshake_protocol_tests)

# Campaign checkpoint synchronization is a data-free canonical wire contract.
# It binds every frame to one seed/campaign/checkpoint identity and keeps each
# chunk below the isolated co-op transport ceiling.
add_executable(coop_campaign_sync_protocol_tests
  coop_campaign_sync_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_sync_protocol_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_sync_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_sync_protocol
  COMMAND coop_campaign_sync_protocol_tests)

# The one-shot pre-RNG client handshake repeats the server's immutable
# campaign identity in a fixed-width, data-free descriptor.
add_executable(coop_campaign_bootstrap_protocol_tests
  coop_campaign_bootstrap_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_bootstrap_protocol_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_bootstrap_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_bootstrap_protocol
  COMMAND coop_campaign_bootstrap_protocol_tests)

# Campaign observations and serialized command authorities are standalone
# contracts. Native gameplay callbacks and client input stay outside these tests.
add_executable(coop_campaign_meanwhile_tests
  coop_campaign_meanwhile_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_meanwhile_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer ${CMAKE_SOURCE_DIR})
target_compile_features(coop_campaign_meanwhile_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_meanwhile COMMAND coop_campaign_meanwhile_tests)

add_executable(coop_campaign_status_tests
  coop_campaign_status_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_status_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_status_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_status COMMAND coop_campaign_status_tests)

add_executable(coop_conversation_tests
  coop_conversation_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_conversation_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_conversation_tests PRIVATE cxx_std_17)
add_test(NAME coop_conversation COMMAND coop_conversation_tests)

add_executable(coop_message_log_tests coop_message_log_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_message_log_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_message_log_tests PRIVATE cxx_std_17)
add_test(NAME coop_message_log COMMAND coop_message_log_tests)

# The client's radar and overhead map: night, blink, what the mouse and the keys
# do, and which items on the ground the team knows of.
add_executable(coop_client_radar_tests
  coop_client_radar_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_client_radar_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_client_radar_tests PRIVATE cxx_std_17)
add_test(NAME coop_client_radar COMMAND coop_client_radar_tests)

add_executable(coop_exit_grids_tests coop_exit_grids_tests.cpp)
target_include_directories(coop_exit_grids_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_exit_grids_tests PRIVATE cxx_std_17)
add_test(NAME coop_exit_grids COMMAND coop_exit_grids_tests)

add_executable(coop_revealed_rooms_tests coop_revealed_rooms_tests.cpp)
target_include_directories(coop_revealed_rooms_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_revealed_rooms_tests PRIVATE cxx_std_17)
add_test(NAME coop_revealed_rooms COMMAND coop_revealed_rooms_tests)

add_executable(coop_lamps_tests coop_lamps_tests.cpp)
target_include_directories(coop_lamps_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_lamps_tests PRIVATE cxx_std_17)
add_test(NAME coop_lamps COMMAND coop_lamps_tests)

add_executable(coop_sector_picture_tests coop_sector_picture_tests.cpp)
target_include_directories(coop_sector_picture_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_sector_picture_tests PRIVATE cxx_std_17)
add_test(NAME coop_sector_picture COMMAND coop_sector_picture_tests)

add_executable(coop_book_tests coop_book_tests.cpp)
target_include_directories(coop_book_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_book_tests PRIVATE cxx_std_17)
add_test(NAME coop_book COMMAND coop_book_tests)

add_executable(coop_map_character_tests coop_map_character_tests.cpp)
target_include_directories(coop_map_character_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/sgp)
target_compile_features(coop_map_character_tests PRIVATE cxx_std_17)
add_test(NAME coop_map_character COMMAND coop_map_character_tests)

add_executable(coop_campaign_sections_tests coop_campaign_sections_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSections.cpp)
target_include_directories(coop_campaign_sections_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_sections_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_sections COMMAND coop_campaign_sections_tests)

add_executable(coop_laptop_orders_tests coop_laptop_orders_tests.cpp)
target_include_directories(coop_laptop_orders_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_laptop_orders_tests PRIVATE cxx_std_17)
add_test(NAME coop_laptop_orders COMMAND coop_laptop_orders_tests)

add_executable(coop_merc_records_tests coop_merc_records_tests.cpp)
target_include_directories(coop_merc_records_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_merc_records_tests PRIVATE cxx_std_17)
add_test(NAME coop_merc_records COMMAND coop_merc_records_tests)

add_executable(coop_item_gestures_tests coop_item_gestures_tests.cpp)
target_include_directories(coop_item_gestures_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_item_gestures_tests PRIVATE cxx_std_17)
add_test(NAME coop_item_gestures COMMAND coop_item_gestures_tests)

# The kept games of a co-op campaign, the vote about loading one, the players'
# names and the chat, with real files in a temporary folder.
add_executable(coop_saves_tests
  coop_saves_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CoopSaveArchive.cpp)
target_include_directories(coop_saves_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/Ja2)
target_compile_features(coop_saves_tests PRIVATE cxx_std_17)
add_test(NAME coop_saves COMMAND coop_saves_tests)

# What the co-op lobby remembers, and that the programs take the commands it
# starts them with.
add_executable(coop_lobby_tests
  coop_lobby_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CoopClientSettings.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CoopLobby.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignStore.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedServerOptions.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientOptions.cpp)
target_include_directories(coop_lobby_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Ja2)
target_compile_features(coop_lobby_tests PRIVATE cxx_std_17)
add_test(NAME coop_lobby COMMAND coop_lobby_tests)

add_executable(coop_auto_resolve_tests coop_auto_resolve_tests.cpp)
target_include_directories(coop_auto_resolve_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_auto_resolve_tests PRIVATE cxx_std_17)
add_test(NAME coop_auto_resolve COMMAND coop_auto_resolve_tests)

add_executable(coop_placement_tests coop_placement_tests.cpp)
target_include_directories(coop_placement_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_placement_tests PRIVATE cxx_std_17)
add_test(NAME coop_placement COMMAND coop_placement_tests)

add_executable(coop_sector_exit_tests coop_sector_exit_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_sector_exit_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_sector_exit_tests PRIVATE cxx_std_17)
add_test(NAME coop_sector_exit COMMAND coop_sector_exit_tests)

add_executable(coop_scenes_tests coop_scenes_tests.cpp)
target_include_directories(coop_scenes_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_scenes_tests PRIVATE cxx_std_17)
add_test(NAME coop_scenes COMMAND coop_scenes_tests)

add_executable(coop_vehicles_tests coop_vehicles_tests.cpp)
target_include_directories(coop_vehicles_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_vehicles_tests PRIVATE cxx_std_17)
add_test(NAME coop_vehicles COMMAND coop_vehicles_tests)

add_executable(coop_battle_events_tests coop_battle_events_tests.cpp)
target_include_directories(coop_battle_events_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_battle_events_tests PRIVATE cxx_std_17)
add_test(NAME coop_battle_events COMMAND coop_battle_events_tests)

add_executable(coop_squad_orders_tests coop_squad_orders_tests.cpp)
target_include_directories(coop_squad_orders_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_squad_orders_tests PRIVATE cxx_std_17)
add_test(NAME coop_squad_orders COMMAND coop_squad_orders_tests)

add_executable(coop_campaign_start_tests coop_campaign_start_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_start_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_start_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_start COMMAND coop_campaign_start_tests)

add_executable(coop_atmosphere_tests coop_atmosphere_tests.cpp)
target_include_directories(coop_atmosphere_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_atmosphere_tests PRIVATE cxx_std_17)
add_test(NAME coop_atmosphere COMMAND coop_atmosphere_tests)

add_executable(coop_skills_tests coop_skills_tests.cpp)
target_include_directories(coop_skills_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_skills_tests PRIVATE cxx_std_17)
add_test(NAME coop_skills COMMAND coop_skills_tests)

# The battle view's rules are pure; stock's list of cursors only wants the engine's types.
add_executable(coop_battle_view_tests coop_battle_view_tests.cpp)
target_include_directories(coop_battle_view_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Ja2
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/Tactical
  ${CMAKE_SOURCE_DIR}/sgp)
target_link_libraries(coop_battle_view_tests PRIVATE bfVFS JA2::RuntimeAdapter)
target_compile_features(coop_battle_view_tests PRIVATE cxx_std_17)
add_test(NAME coop_battle_view COMMAND coop_battle_view_tests)

add_executable(coop_world_use_tests coop_world_use_tests.cpp)
target_include_directories(coop_world_use_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Ja2
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/Tactical
  ${CMAKE_SOURCE_DIR}/sgp)
target_link_libraries(coop_world_use_tests PRIVATE bfVFS JA2::RuntimeAdapter)
target_compile_features(coop_world_use_tests PRIVATE cxx_std_17)
add_test(NAME coop_world_use COMMAND coop_world_use_tests)

add_executable(coop_routes_tests coop_routes_tests.cpp)
target_include_directories(coop_routes_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_routes_tests PRIVATE cxx_std_17)
add_test(NAME coop_routes COMMAND coop_routes_tests)
add_executable(full_engine_coop_client_map_routes_tests full_engine_coop_client_map_routes_tests.cpp)
target_include_directories(full_engine_coop_client_map_routes_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_client_map_routes_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_map_routes COMMAND full_engine_coop_client_map_routes_tests)

add_executable(coop_speech_tests coop_speech_tests.cpp)
target_include_directories(coop_speech_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_speech_tests PRIVATE cxx_std_17)
add_test(NAME coop_speech COMMAND coop_speech_tests)

add_executable(coop_battle_menus_tests coop_battle_menus_tests.cpp)
target_include_directories(coop_battle_menus_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_battle_menus_tests PRIVATE cxx_std_17)
add_test(NAME coop_battle_menus COMMAND coop_battle_menus_tests)

add_executable(coop_shop_tests coop_shop_tests.cpp)
target_include_directories(coop_shop_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_shop_tests PRIVATE cxx_std_17)
add_test(NAME coop_shop COMMAND coop_shop_tests)

add_executable(coop_map_boxes_tests coop_map_boxes_tests.cpp)
target_include_directories(coop_map_boxes_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_map_boxes_tests PRIVATE cxx_std_17)
add_test(NAME coop_map_boxes COMMAND coop_map_boxes_tests)

add_executable(coop_map_inventory_tests coop_map_inventory_tests.cpp)
target_include_directories(coop_map_inventory_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_map_inventory_tests PRIVATE cxx_std_17)
add_test(NAME coop_map_inventory COMMAND coop_map_inventory_tests)

add_executable(coop_tactical_preview_tests coop_tactical_preview_tests.cpp)
target_include_directories(coop_tactical_preview_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_tactical_preview_tests PRIVATE cxx_std_17)
add_test(NAME coop_tactical_preview COMMAND coop_tactical_preview_tests)

add_executable(coop_campaign_travel_preview_tests coop_campaign_travel_preview_tests.cpp)
target_include_directories(coop_campaign_travel_preview_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_travel_preview_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_travel_preview COMMAND coop_campaign_travel_preview_tests)

add_executable(coop_campaign_groups_tests coop_campaign_groups_tests.cpp)
target_include_directories(coop_campaign_groups_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_groups_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_groups COMMAND coop_campaign_groups_tests)

add_executable(coop_campaign_team_tests coop_campaign_team_tests.cpp)
target_include_directories(coop_campaign_team_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_team_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_team COMMAND coop_campaign_team_tests)

add_executable(coop_campaign_map_tests coop_campaign_map_tests.cpp)
target_include_directories(coop_campaign_map_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_map_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_map COMMAND coop_campaign_map_tests)

add_executable(coop_campaign_knowledge_tests coop_campaign_knowledge_tests.cpp)
target_include_directories(coop_campaign_knowledge_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_knowledge_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_knowledge COMMAND coop_campaign_knowledge_tests)

add_executable(coop_client_map_knowledge_tests coop_client_map_knowledge_tests.cpp)
target_include_directories(coop_client_map_knowledge_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_client_map_knowledge_tests PRIVATE cxx_std_17)
add_test(NAME coop_client_map_knowledge COMMAND coop_client_map_knowledge_tests)

add_executable(coop_offline_interrupt_guard_tests
  coop_offline_interrupt_guard_tests.cpp)
target_include_directories(coop_offline_interrupt_guard_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_offline_interrupt_guard_tests PRIVATE cxx_std_17)
add_test(NAME coop_offline_interrupt_guard COMMAND coop_offline_interrupt_guard_tests)

add_executable(coop_idle_watch_tests
  coop_idle_watch_tests.cpp)
target_include_directories(coop_idle_watch_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_idle_watch_tests PRIVATE cxx_std_17)
add_test(NAME coop_idle_watch COMMAND coop_idle_watch_tests)

add_executable(coop_secured_sector_stop_tests
  coop_secured_sector_stop_tests.cpp)
target_include_directories(coop_secured_sector_stop_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_secured_sector_stop_tests PRIVATE cxx_std_17)
add_test(NAME coop_secured_sector_stop COMMAND coop_secured_sector_stop_tests)

add_executable(tactical_battle_checkpoint_policy_tests
  tactical_battle_checkpoint_policy_tests.cpp)
target_include_directories(tactical_battle_checkpoint_policy_tests PRIVATE
  ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Ja2)
target_compile_features(tactical_battle_checkpoint_policy_tests PRIVATE cxx_std_17)
add_test(NAME tactical_battle_checkpoint_policy COMMAND tactical_battle_checkpoint_policy_tests)

add_executable(coop_campaign_time_tests
  coop_campaign_time_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_time_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_time_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_time COMMAND coop_campaign_time_tests)

add_executable(coop_campaign_action_tests
  coop_campaign_action_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_campaign_action_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_campaign_action_tests PRIVATE cxx_std_17)
add_test(NAME coop_campaign_action COMMAND coop_campaign_action_tests)


# The passive client publishes a checkpoint only after exact ordered staging,
# full-hash verification, atomic scratch publication, and successful cold load.
add_executable(full_engine_coop_campaign_sync_client_tests
  full_engine_coop_campaign_sync_client_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_campaign_sync_client_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_campaign_sync_client_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_campaign_sync_client
  COMMAND full_engine_coop_campaign_sync_client_tests)

# The authoritative host streams one immutable cold checkpoint through a
# bounded three-chunk window and only marks a transport ready after the client
# reports that the verified checkpoint was atomically published and loaded.
add_executable(full_engine_coop_campaign_sync_server_tests
  full_engine_coop_campaign_sync_server_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncServer.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_campaign_sync_server_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_campaign_sync_server_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_campaign_sync_server
  COMMAND full_engine_coop_campaign_sync_server_tests)

# Exercise the two independent campaign-sync coordinators against each other:
# metadata, the three-chunk window, cumulative controls, exact staging, commit,
# and final readiness must agree without a socket or installed game data.
add_executable(full_engine_coop_campaign_sync_loopback_tests
  full_engine_coop_campaign_sync_loopback_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncServer.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_campaign_sync_loopback_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_campaign_sync_loopback_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_campaign_sync_loopback
  COMMAND full_engine_coop_campaign_sync_loopback_tests)

# Run the complete bootstrap/admission/checkpoint-transfer handshake over the
# production SDL3_net adapters. A reconnect must receive a fresh transfer and
# re-commit before the authoritative server promotes that transport to Ready.
add_executable(full_engine_coop_socket_e2e_tests
  full_engine_coop_socket_e2e_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopAdmissionListener.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopCampaignSyncServer.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClientBootstrapTransport.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClientTransport.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopIngress.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopServerSession.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopSnapshotReplica.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopTacticalServer.cpp)
target_include_directories(full_engine_coop_socket_e2e_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_link_libraries(full_engine_coop_socket_e2e_tests PRIVATE
  JA2::RuntimeAdapter SdlNetTransport)
target_compile_features(full_engine_coop_socket_e2e_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_socket_e2e
  COMMAND full_engine_coop_socket_e2e_tests)

# Installed JA2 data cannot be distributed with the source tree or public CI.
# Operators may explicitly supply both paths to certify independently launched
# full game processes against their local, unmodified installation. The harness
# reaches a two-client tactical baseline, restarts one live tactical client,
# and checks reconnection feedback after server shutdown, but submits no actions.
# Empty defaults keep it completely absent from ordinary configure/build/test
# runs.
set(JA2_COOP_INSTALLED_SMOKE_EXECUTABLE "" CACHE FILEPATH
  "Absolute full-engine JA2 executable for the opt-in co-op process smoke")
set(JA2_COOP_INSTALLED_SMOKE_DATA_ROOT "" CACHE PATH
  "Absolute installed JA2 data root for the opt-in co-op process smoke")
if(JA2_COOP_INSTALLED_SMOKE_EXECUTABLE OR
   JA2_COOP_INSTALLED_SMOKE_DATA_ROOT)
  if(NOT JA2_COOP_INSTALLED_SMOKE_EXECUTABLE OR
     NOT JA2_COOP_INSTALLED_SMOKE_DATA_ROOT)
    message(FATAL_ERROR
      "JA2 co-op installed smoke requires both "
      "JA2_COOP_INSTALLED_SMOKE_EXECUTABLE and "
      "JA2_COOP_INSTALLED_SMOKE_DATA_ROOT")
  endif()
  if(NOT UNIX)
    message(FATAL_ERROR
      "JA2 co-op installed smoke currently requires POSIX SIGTERM semantics")
  endif()
  if(NOT IS_ABSOLUTE "${JA2_COOP_INSTALLED_SMOKE_EXECUTABLE}" OR
     NOT EXISTS "${JA2_COOP_INSTALLED_SMOKE_EXECUTABLE}" OR
     IS_DIRECTORY "${JA2_COOP_INSTALLED_SMOKE_EXECUTABLE}")
    message(FATAL_ERROR
      "JA2_COOP_INSTALLED_SMOKE_EXECUTABLE must be an absolute existing file")
  endif()
  if(NOT IS_ABSOLUTE "${JA2_COOP_INSTALLED_SMOKE_DATA_ROOT}" OR
     NOT IS_DIRECTORY "${JA2_COOP_INSTALLED_SMOKE_DATA_ROOT}" OR
     NOT EXISTS "${JA2_COOP_INSTALLED_SMOKE_DATA_ROOT}/Ja2.ini" OR
     NOT IS_DIRECTORY "${JA2_COOP_INSTALLED_SMOKE_DATA_ROOT}/Data")
    message(FATAL_ERROR
      "JA2_COOP_INSTALLED_SMOKE_DATA_ROOT must be an absolute installed root "
      "containing Ja2.ini and Data")
  endif()
  find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
  add_test(NAME full_engine_coop_installed_process_smoke
    COMMAND "${Python3_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/full_engine_coop_installed_process_smoke.py"
      --executable "${JA2_COOP_INSTALLED_SMOKE_EXECUTABLE}"
      --installed-data-root "${JA2_COOP_INSTALLED_SMOKE_DATA_ROOT}")
  set_tests_properties(full_engine_coop_installed_process_smoke PROPERTIES
    LABELS "installed-data;multiplayer"
    RUN_SERIAL TRUE
    # Four sequential bootstrap deadlines, two server stops, four client
    # stops, and the shared tactical deadline can legitimately approach 1442s.
    TIMEOUT 1800)
endif()

# A tactical world freezes a canonical peer roster and distributes its sorted
# controllable actors deterministically. Reconnect cannot transfer authority,
# while every selected peer receives one actor before any peer receives two.
add_executable(coop_actor_assignment_policy_tests
  coop_actor_assignment_policy_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopActorAssignmentPolicy.cpp)
target_include_directories(coop_actor_assignment_policy_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(coop_actor_assignment_policy_tests PRIVATE cxx_std_17)
add_test(NAME coop_actor_assignment_policy
  COMMAND coop_actor_assignment_policy_tests)

# A stall watch names native work (a queued dialogue item) that should clear
# on its own but holds past a limit, once per stall.
add_executable(full_engine_coop_client_cursor_policy_tests full_engine_coop_client_cursor_policy_tests.cpp)
target_include_directories(full_engine_coop_client_cursor_policy_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_client_cursor_policy_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_cursor_policy
  COMMAND full_engine_coop_client_cursor_policy_tests)

add_executable(coop_stall_watch_tests coop_stall_watch_tests.cpp)
target_include_directories(coop_stall_watch_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(coop_stall_watch_tests PRIVATE cxx_std_17)
add_test(NAME coop_stall_watch
  COMMAND coop_stall_watch_tests)

# A fresh persistent co-op campaign preflights one complete, affordable A.I.M.
# roster before any legacy hire mutation. Selection is allocation-free,
# content-order independent, and either covers all four authority seats or
# publishes no partial roster.
add_executable(dedicated_coop_mission_bootstrap_tests
  dedicated_coop_mission_bootstrap_tests.cpp)
target_include_directories(dedicated_coop_mission_bootstrap_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_coop_mission_bootstrap_tests PRIVATE
  cxx_std_17)
add_test(NAME dedicated_coop_mission_bootstrap
  COMMAND dedicated_coop_mission_bootstrap_tests)

# The passive client's worldless control model selects only server-assigned
# actors from the committed replica and emits typed intents without mutating
# game state or depending on tactical UI globals.
add_executable(full_engine_coop_client_controller_tests
  full_engine_coop_client_controller_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientCommandTranslator.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientController.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationControlFeedback.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp)
target_include_directories(full_engine_coop_client_controller_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_link_libraries(full_engine_coop_client_controller_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_client_controller_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_controller
  COMMAND full_engine_coop_client_controller_tests)

# Stock's panels on the co-op client: who stands in them, what the bar at the top says and
# what their buttons ask for, without stock's code or a session.
add_executable(coop_panel_plan_tests
  coop_panel_plan_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CoopClientPanelOrders.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientController.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp)
target_include_directories(coop_panel_plan_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Ja2
  ${CMAKE_SOURCE_DIR}/Tactical
  ${CMAKE_SOURCE_DIR}/sgp)
target_link_libraries(coop_panel_plan_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(coop_panel_plan_tests PRIVATE cxx_std_17)
add_test(NAME coop_panel_plan COMMAND coop_panel_plan_tests)

# The normal GAME_SCREEN is reusable by the passive client only through an
# explicit phase policy: ordinary/legacy multiplayer keeps local simulation,
# while full-engine co-op may render the tactical UI without becoming a second
# campaign authority or executing legacy local commands.
add_executable(full_engine_coop_client_game_screen_policy_tests
  full_engine_coop_client_game_screen_policy_tests.cpp)
target_include_directories(
  full_engine_coop_client_game_screen_policy_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_game_screen_policy_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_game_screen_policy
  COMMAND full_engine_coop_client_game_screen_policy_tests)

# Normal tactical presentation focus remains restricted to exact server
# assignments. Its pure camera policy also pins follow/detach behavior across
# same-world revisions without granting an enemy or implicit spectator focus.
add_executable(full_engine_coop_client_presentation_focus_policy_tests
  full_engine_coop_client_presentation_focus_policy_tests.cpp)
target_include_directories(
  full_engine_coop_client_presentation_focus_policy_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_focus_policy_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_focus_policy
  COMMAND full_engine_coop_client_presentation_focus_policy_tests)

# Passive native input inverts only renderer-owned viewport/radar state into
# the authority's logical grid. It never consults legacy mouse regions, cold
# world dimensions, pathing, or tactical simulation state.
add_executable(full_engine_coop_client_presentation_input_tests
  full_engine_coop_client_presentation_input_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp)
target_include_directories(
  full_engine_coop_client_presentation_input_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_input_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_input
  COMMAND full_engine_coop_client_presentation_input_tests)

# The radar and the world compose through one pure resolver; a click on the
# radar cannot become a move.
add_executable(full_engine_coop_client_presentation_click_resolver_tests
  full_engine_coop_client_presentation_click_resolver_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationClickResolver.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(
  full_engine_coop_client_presentation_click_resolver_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/sgp)
target_compile_features(
  full_engine_coop_client_presentation_click_resolver_tests PRIVATE cxx_std_17)
target_link_libraries(full_engine_coop_client_presentation_click_resolver_tests PRIVATE JA2::RuntimeAdapter)
add_test(NAME full_engine_coop_client_presentation_click_resolver
  COMMAND full_engine_coop_client_presentation_click_resolver_tests)

# One resolved native click changes only local presentation selection or
# returns one unsent typed intent. Modal routing, exact actor/door identity,
# and stance-derived movement stay independently testable without renderer or
# network globals.
add_executable(full_engine_coop_client_presentation_interaction_tests
  full_engine_coop_client_presentation_interaction_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientController.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInteraction.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp)
target_include_directories(
  full_engine_coop_client_presentation_interaction_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_link_libraries(
  full_engine_coop_client_presentation_interaction_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(
  full_engine_coop_client_presentation_interaction_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_interaction
  COMMAND full_engine_coop_client_presentation_interaction_tests)

add_executable(full_engine_coop_client_presentation_loot_tests
  full_engine_coop_client_presentation_loot_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_presentation_loot_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(full_engine_coop_client_presentation_loot_tests PRIVATE JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_client_presentation_loot_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_loot COMMAND full_engine_coop_client_presentation_loot_tests)

# Command progress in the passive native interface is derived exclusively from
# the client's causal lock and authenticated authoritative receipt. The model
# suppresses stale-world history and formats a bounded allocation-free line.
add_executable(full_engine_coop_client_presentation_command_feedback_tests
  full_engine_coop_client_presentation_command_feedback_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationCommandFeedback.cpp)
target_include_directories(
  full_engine_coop_client_presentation_command_feedback_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_command_feedback_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_command_feedback
  COMMAND full_engine_coop_client_presentation_command_feedback_tests)

# Active move, attack, and door modes are projected into one fixed-capacity
# native status plan. Exact target/door values are revalidated against the
# committed snapshot and inactive-mode fields must remain canonical.
add_executable(full_engine_coop_client_presentation_control_feedback_tests
  full_engine_coop_client_presentation_control_feedback_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationControlFeedback.cpp)
target_include_directories(
  full_engine_coop_client_presentation_control_feedback_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_control_feedback_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_control_feedback
  COMMAND full_engine_coop_client_presentation_control_feedback_tests)

add_executable(full_engine_coop_client_presentation_inventory_tests
  full_engine_coop_client_presentation_inventory_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInventory.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_presentation_inventory_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(full_engine_coop_client_presentation_inventory_tests PRIVATE JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_client_presentation_inventory_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_inventory
  COMMAND full_engine_coop_client_presentation_inventory_tests)

# The authority's exact map basename is resolved and its fixed map-header
# dimensions are checked without loading a local world or advancing simulation.
add_executable(full_engine_coop_client_presentation_map_tests
  full_engine_coop_client_presentation_map_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationMapPlan.cpp)
# Parse an already-read authority-selected asset into immutable section spans.
# This target links no native world loader, VFS, renderer, or SDL dependency.
target_include_directories(
  full_engine_coop_client_presentation_map_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_map_tests PRIVATE cxx_std_17)
set(JA2_PRESENTATION_MAP_TEST_ASSET "" CACHE FILEPATH
  "Optional installed legacy map for complete-body presentation parser validation")
if(JA2_PRESENTATION_MAP_TEST_ASSET)
  if(NOT IS_ABSOLUTE "${JA2_PRESENTATION_MAP_TEST_ASSET}" OR
     NOT EXISTS "${JA2_PRESENTATION_MAP_TEST_ASSET}" OR
     IS_DIRECTORY "${JA2_PRESENTATION_MAP_TEST_ASSET}")
    message(FATAL_ERROR
      "JA2_PRESENTATION_MAP_TEST_ASSET must be an absolute existing map file")
  endif()
  add_test(NAME full_engine_coop_client_presentation_map
    COMMAND full_engine_coop_client_presentation_map_tests
      --installed-map "${JA2_PRESENTATION_MAP_TEST_ASSET}")
  set_tests_properties(full_engine_coop_client_presentation_map PROPERTIES
    LABELS "installed-data;multiplayer")
else()
  add_test(NAME full_engine_coop_client_presentation_map
    COMMAND full_engine_coop_client_presentation_map_tests)
endif()

# Presentation-world publication is generation/revision-bound and strictly
# orders static geometry, renderer proxies, and inert interface state.
add_executable(full_engine_coop_client_presentation_world_host_tests
  full_engine_coop_client_presentation_world_host_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationWorldHost.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationMapPlan.cpp)
target_include_directories(
  full_engine_coop_client_presentation_world_host_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_world_host_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_world_host
  COMMAND full_engine_coop_client_presentation_world_host_tests)

# Renderer-facing actor slots are an incarnation-aware projection of one
# committed generation. Reconciliation is bounded and detaches every stale
# proxy before publishing replacements into a presentation-owned repository.
add_executable(full_engine_coop_client_presentation_actor_directory_tests
  full_engine_coop_client_presentation_actor_directory_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationActorDirectory.cpp)
target_include_directories(
  full_engine_coop_client_presentation_actor_directory_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(
  full_engine_coop_client_presentation_actor_directory_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_actor_directory
  COMMAND full_engine_coop_client_presentation_actor_directory_tests)

# What floats over the battle consumes a bounded copy of one committed
# snapshot. A narrow fake render seam pins failure and stale-pin removal
# without loading installed JA2 artwork or touching tactical globals.
add_executable(full_engine_coop_client_presentation_passive_ui_tests
  full_engine_coop_client_presentation_passive_ui_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationCommandFeedback.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationControlFeedback.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationPassiveUi.cpp)
target_include_directories(
  full_engine_coop_client_presentation_passive_ui_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/sgp)
target_compile_definitions(
  full_engine_coop_client_presentation_passive_ui_tests PRIVATE
  JA2_PASSIVE_UI_DATA_FREE_TEST=1)
target_compile_features(
  full_engine_coop_client_presentation_passive_ui_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_passive_ui
  COMMAND full_engine_coop_client_presentation_passive_ui_tests)

add_executable(full_engine_coop_client_presentation_portraits_tests
  full_engine_coop_client_presentation_portraits_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationPortraits.cpp)
target_include_directories(full_engine_coop_client_presentation_portraits_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_client_presentation_portraits_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_presentation_portraits
  COMMAND full_engine_coop_client_presentation_portraits_tests)

# The passive client applies the closed tactical delta vocabulary into a
# transactional shadow snapshot. Previous-value mismatches and generation
# resets fail without mutating the last committed view.
add_executable(full_engine_coop_snapshot_replica_tests
  full_engine_coop_snapshot_replica_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopSnapshotReplica.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_snapshot_replica_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_link_libraries(full_engine_coop_snapshot_replica_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_snapshot_replica_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_snapshot_replica
  COMMAND full_engine_coop_snapshot_replica_tests)

# Fixed-width co-op admission codecs and sender/epoch binding are independent
# from SDL, the game engine, and installed Data.
add_executable(coop_session_protocol_tests
  coop_session_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
)
target_include_directories(coop_session_protocol_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_session_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_session_protocol COMMAND coop_session_protocol_tests)





target_include_directories(coop_campaign_meanwhile_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)

add_executable(full_engine_coop_client_campaign_action_input_tests full_engine_coop_client_campaign_action_input_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_campaign_action_input_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_client_campaign_action_input_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_campaign_action_input COMMAND full_engine_coop_client_campaign_action_input_tests)
add_executable(full_engine_coop_client_hand_over_input_tests full_engine_coop_client_hand_over_input_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_hand_over_input_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_client_hand_over_input_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_hand_over_input COMMAND full_engine_coop_client_hand_over_input_tests)
add_executable(full_engine_coop_client_movement_mode_tests full_engine_coop_client_movement_mode_tests.cpp)
target_include_directories(full_engine_coop_client_movement_mode_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_client_movement_mode_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_movement_mode COMMAND full_engine_coop_client_movement_mode_tests)
add_executable(full_engine_coop_client_campaign_hire_input_tests full_engine_coop_client_campaign_hire_input_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_campaign_hire_input_tests PRIVATE ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_client_campaign_hire_input_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_campaign_hire_input COMMAND full_engine_coop_client_campaign_hire_input_tests)

add_executable(campaign_event_batch_tests campaign_event_batch_tests.cpp
  ${CMAKE_SOURCE_DIR}/Engine/Adapters/JA2/CampaignEventQueue.cpp)
target_include_directories(campaign_event_batch_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_features(campaign_event_batch_tests PRIVATE cxx_std_17)
add_test(NAME campaign_event_batch COMMAND campaign_event_batch_tests)

# The first authoritative co-op command boundary is deliberately independent
# from the game and transport implementations. It pins the exact intent bytes,
# sender-bound admission, command order, tactical context, and actor ACL used by
# the separately tested live JA2 execution adapter.
add_executable(coop_tactical_presentation_change_tests
  coop_tactical_presentation_change_tests.cpp)
target_include_directories(coop_tactical_presentation_change_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(coop_tactical_presentation_change_tests PRIVATE cxx_std_17)
add_test(NAME coop_tactical_presentation_change
  COMMAND coop_tactical_presentation_change_tests)

add_executable(coop_tactical_authority_tests
  coop_tactical_authority_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
)
target_include_directories(coop_tactical_authority_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_tactical_authority_tests PRIVATE cxx_std_17)
add_test(NAME coop_tactical_authority COMMAND coop_tactical_authority_tests)

# Canonical tactical replication envelopes and the bounded server-side
# baseline/delta/receipt state machine remain data-free. They are wired into
# production Multiplayer now; live JA2 execution and the passive client remain
# separate outer integration boundaries.
add_executable(coop_tactical_protocol_tests
  coop_tactical_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
)
target_include_directories(coop_tactical_protocol_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(coop_tactical_protocol_tests PRIVATE JA2::RuntimeAdapter)
target_compile_features(coop_tactical_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_tactical_protocol COMMAND coop_tactical_protocol_tests)

add_executable(coop_inventory_protocol_tests
  coop_inventory_protocol_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(coop_inventory_protocol_tests PRIVATE
  ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(coop_inventory_protocol_tests PRIVATE cxx_std_17)
add_test(NAME coop_inventory_protocol COMMAND coop_inventory_protocol_tests)

add_executable(full_engine_coop_server_session_tests
  full_engine_coop_server_session_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopServerSession.cpp
)
target_include_directories(full_engine_coop_server_session_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_server_session_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_server_session_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_server_session
  COMMAND full_engine_coop_server_session_tests)

# Compose admission, sender-derived intent authority, and an injected execution
# sink at the boundary intended for JA2 --dedicated. This remains data-free and
# does not register or reinterpret any legacy multiplayer RPC.
add_executable(full_engine_coop_ingress_tests
  full_engine_coop_ingress_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopIngress.cpp
)
target_include_directories(full_engine_coop_ingress_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(full_engine_coop_ingress_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_ingress COMMAND full_engine_coop_ingress_tests)

# Exercise the isolated full-engine admission/tactical listener over production
# SDL3_net. The target deliberately links no legacy arena server/client code.
add_executable(full_engine_coop_admission_listener_tests
  full_engine_coop_admission_listener_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopIngress.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopAdmissionListener.cpp
)
target_include_directories(full_engine_coop_admission_listener_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_admission_listener_tests PRIVATE
  SdlNetTransport)
target_compile_features(full_engine_coop_admission_listener_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_admission_listener
  COMMAND full_engine_coop_admission_listener_tests)

# Exercise the complete isolated tactical transport coordinator over the real
# SDL3_net loopback: ACK-gated baselines, at-most-once intents, host-owned
# receipts, ordered deltas, bounded backpressure, reconnect, and world drain.
add_executable(full_engine_coop_tactical_server_tests
  full_engine_coop_tactical_server_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopAdmissionListener.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopIngress.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopServerSession.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopTacticalServer.cpp)
target_include_directories(full_engine_coop_tactical_server_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_tactical_server_tests PRIVATE
  JA2::RuntimeAdapter SdlNetTransport)
target_compile_features(full_engine_coop_tactical_server_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_tactical_server
  COMMAND full_engine_coop_tactical_server_tests)

# The passive client state machine is transport-injected and data-free. It can
# mutate a replica only through a committed-boundary callback and never starts
# the legacy multiplayer client or a local authoritative simulation.
add_executable(full_engine_coop_client_tests
  full_engine_coop_client_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientController.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationInput.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationLoot.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClient.cpp)
target_include_directories(full_engine_coop_client_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_client_tests PRIVATE JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_client_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client COMMAND full_engine_coop_client_tests)

# The concrete client wire owns one outbound-only SDL3_net peer and feeds the
# passive core only after the transport pump has unwound. Real loopback tests
# pin namespace isolation, FIFO delivery, bounded writes, and fail-closed
# teardown without registering any legacy arena/file-transfer handler.
add_executable(full_engine_coop_client_transport_tests
  full_engine_coop_client_transport_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClientTransport.cpp)
target_include_directories(full_engine_coop_client_transport_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_client_transport_tests PRIVATE
  JA2::RuntimeAdapter SdlNetTransport)
target_compile_features(full_engine_coop_client_transport_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_transport
  COMMAND full_engine_coop_client_transport_tests)

# Deterministic ACK-write loss exercises the real adapter and passive core
# while substituting only the opaque socket peer at link time. Do not link
# SdlNetTransport here: no production hooks or OS disconnect timing are used.
add_executable(full_engine_coop_client_transport_ack_failure_tests
  full_engine_coop_client_transport_ack_failure_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopInventoryProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClient.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClientTransport.cpp)
target_include_directories(full_engine_coop_client_transport_ack_failure_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_client_transport_ack_failure_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(full_engine_coop_client_transport_ack_failure_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_transport_ack_failure
  COMMAND full_engine_coop_client_transport_ack_failure_tests)
# Existing explicit CI builds of the real transport suite also exercise
# deterministic ACK-write failures without a second workflow target list.
add_dependencies(full_engine_coop_client_transport_tests
  full_engine_coop_client_transport_ack_failure_tests)

# The one-shot outbound preflight obtains the immutable campaign seed and
# identity after SDL initialization but before any RNG/GameContext observation.
add_executable(full_engine_coop_client_bootstrap_transport_tests
  full_engine_coop_client_bootstrap_transport_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopHandshakeProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopClientBootstrapTransport.cpp)
target_include_directories(
  full_engine_coop_client_bootstrap_transport_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_link_libraries(full_engine_coop_client_bootstrap_transport_tests PRIVATE
  SdlNetTransport)
target_compile_features(
  full_engine_coop_client_bootstrap_transport_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_bootstrap_transport
  COMMAND full_engine_coop_client_bootstrap_transport_tests)

# The passive-client role is selected before RNG/GameContext construction and
# has a disjoint, fail-closed command-line namespace from dedicated authority.
add_executable(full_engine_coop_client_options_tests
  full_engine_coop_client_options_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientOptions.cpp)
target_include_directories(full_engine_coop_client_options_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_client_options_tests PRIVATE cxx_std_17)
add_test(NAME full_engine_coop_client_options
  COMMAND full_engine_coop_client_options_tests)

# The application composition keeps socket/core teardown ahead of VFS lease
# release, exposes a replica only after both campaign Ready and tactical Active,
# and bounds reconnects to the retained credential and immutable epoch.
add_executable(full_engine_coop_client_runtime_tests
  full_engine_coop_client_runtime_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientPresentationMapPlan.cpp)
target_include_directories(full_engine_coop_client_runtime_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_client_runtime_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_runtime
  COMMAND full_engine_coop_client_runtime_tests)

# The JA2 execution bridge is tested against injected live state and command
# services. The legacy actor projection lives in a separate production TU, so
# this focused contract needs neither installed Data nor game globals.
add_executable(dedicated_coop_tactical_host_tests
  dedicated_coop_tactical_host_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCoopTacticalHost.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopAdmission.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalAuthority.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalIntent.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopTacticalProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/FullEngineCoopIngress.cpp)
target_include_directories(dedicated_coop_tactical_host_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_link_libraries(dedicated_coop_tactical_host_tests PRIVATE
  JA2::RuntimeAdapter)
target_compile_features(dedicated_coop_tactical_host_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_coop_tactical_host
  COMMAND dedicated_coop_tactical_host_tests)

# Production admission credentials and session epochs must come directly from
# the host operating system's cryptographic random source.
add_executable(os_admission_token_source_tests
  os_admission_token_source_tests.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/OsAdmissionTokenSource.cpp
)
target_include_directories(os_admission_token_source_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer)
target_compile_features(os_admission_token_source_tests PRIVATE cxx_std_17)
if(WIN32)
  target_link_libraries(os_admission_token_source_tests PRIVATE bcrypt)
endif()
add_test(NAME os_admission_token_source
  COMMAND os_admission_token_source_tests)

# Drive the real standalone coordinator pump over loopback with two lightweight
# clients. The server translation unit is unchanged except for its test-only
# entry-point name; no game data or engine target is linked.
find_package(Threads REQUIRED)
add_library(mp_coordinator_server_for_tests OBJECT
  ${CMAKE_SOURCE_DIR}/Multiplayer/ja2server/ja2server.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/LegacyServerIngress.cpp)
target_compile_definitions(mp_coordinator_server_for_tests PRIVATE
  main=ja2server_test_main
  JA2SERVER_LOOPBACK_TEST=1)
target_include_directories(mp_coordinator_server_for_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/Multiplayer/ja2server)
target_link_libraries(mp_coordinator_server_for_tests PRIVATE
  SdlNetTransport)

add_executable(mp_coordinator_session_tests
  mp_coordinator_session_tests.cpp
  $<TARGET_OBJECTS:mp_coordinator_server_for_tests>)
target_include_directories(mp_coordinator_session_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/Multiplayer
  ${CMAKE_SOURCE_DIR}/Multiplayer/ja2server)
target_link_libraries(mp_coordinator_session_tests PRIVATE
  SdlNetTransport Threads::Threads)
add_test(NAME mp_coordinator_session COMMAND mp_coordinator_session_tests)
set_tests_properties(mp_coordinator_session PROPERTIES SKIP_RETURN_CODE 77)
add_test(NAME mp_coordinator_coop_rejection
  COMMAND mp_coordinator_session_tests --coop-only)

# The full-engine dedicated process has one explicit launch contract. PvP
# retains the transitional arena route; co-op options drive persistent
# strategic create/resume and the separately tested authoritative server path.
# The socket/passive JA2 client remains a worldless technical preview rather
# than a generally playable co-op client.
add_executable(dedicated_server_options_tests
  dedicated_server_options_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedServerOptions.cpp)
target_include_directories(dedicated_server_options_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_server_options_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_server_options COMMAND dedicated_server_options_tests)

# Pin the fixed campaign-manifest bytes and the fail-closed A/B transaction
# state machine without linking VFS, SDL, SaveGame, or installed game data.
add_executable(dedicated_campaign_store_tests
  dedicated_campaign_store_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignStore.cpp)
target_include_directories(dedicated_campaign_store_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_campaign_store_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_campaign_store COMMAND dedicated_campaign_store_tests)

# Exercise the production native state-root adapter with real files, a retained
# process lock, streaming SHA-256, bounded reads, and same-directory manifest
# publication. It still injects checkpoint bytes and never calls SaveGame.
add_executable(dedicated_campaign_filesystem_tests
  dedicated_campaign_filesystem_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignFilesystem.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignStore.cpp)
target_include_directories(dedicated_campaign_filesystem_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_campaign_filesystem_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_campaign_filesystem
  COMMAND dedicated_campaign_filesystem_tests)

# The legacy save implementation is injected here. This proves that only the
# fixed A/B scratch names can enter the exact backend-reserved staging file,
# without linking the full game or requiring installed Data.
add_executable(dedicated_campaign_save_adapter_tests
  dedicated_campaign_save_adapter_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignSaveAdapter.cpp)
target_include_directories(dedicated_campaign_save_adapter_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_campaign_save_adapter_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_campaign_save_adapter
  COMMAND dedicated_campaign_save_adapter_tests)

# Compose the early campaign lease/profile preparation with late identity open,
# resume materialization, and live A/B SaveGame checkpoint publication.
add_executable(dedicated_campaign_boot_tests
  dedicated_campaign_boot_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/CoopSaveArchive.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignBoot.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignFilesystem.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignSaveAdapter.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignStore.cpp)
target_include_directories(dedicated_campaign_boot_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(dedicated_campaign_boot_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_campaign_boot
  COMMAND dedicated_campaign_boot_tests)

# The passive client owns a private leased profile and publishes each fully
# received checkpoint into alternating fixed slots only after exact hashing,
# strict validation, and a successful cold load.
add_executable(full_engine_coop_client_campaign_scratch_tests
  full_engine_coop_client_campaign_scratch_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/FullEngineCoopClientCampaignScratch.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignFilesystem.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignSaveAdapter.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedCampaignStore.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignBootstrapProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopCampaignSyncProtocol.cpp
  ${CMAKE_SOURCE_DIR}/Multiplayer/CoopSessionProtocol.cpp)
target_include_directories(full_engine_coop_client_campaign_scratch_tests PRIVATE
  ${CMAKE_SOURCE_DIR})
target_compile_features(full_engine_coop_client_campaign_scratch_tests PRIVATE
  cxx_std_17)
add_test(NAME full_engine_coop_client_campaign_scratch
  COMMAND full_engine_coop_client_campaign_scratch_tests)

# Pin the canonical effective read-only VFS namespace digest independently of
# installed game data and of the writable per-campaign profile.
add_executable(dedicated_content_manifest_tests
  dedicated_content_manifest_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedContentManifest.cpp)
target_link_libraries(dedicated_content_manifest_tests PRIVATE
  JA2::EngineCore bfVFS)
target_compile_features(dedicated_content_manifest_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_content_manifest
  COMMAND dedicated_content_manifest_tests)

# A dedicated campaign replaces every configured global writable profile
# before bfVFS scans it. Shared read-only Data/package layers remain visible,
# while root, Temp, and SavedGames writes are confined to one campaign.
add_executable(dedicated_campaign_vfs_profile_tests
  dedicated_campaign_vfs_profile_tests.cpp)
target_link_libraries(dedicated_campaign_vfs_profile_tests PRIVATE bfVFS)
target_compile_features(dedicated_campaign_vfs_profile_tests PRIVATE cxx_std_17)
add_test(NAME dedicated_campaign_vfs_profile
  COMMAND dedicated_campaign_vfs_profile_tests)

# Portable authoritative randomness and the cold strategic checkpoint barrier
# are data-free engine contracts. They stay independently executable so a
# dedicated campaign cannot silently regain platform RNG or tactical-state
# persistence before the live lifecycle is wired.
add_executable(simulation_random_tests simulation_random_tests.cpp)
target_link_libraries(simulation_random_tests PRIVATE JA2::EngineCore)
target_compile_features(simulation_random_tests PRIVATE cxx_std_17)
add_test(NAME simulation_random COMMAND simulation_random_tests)

# The game RNG is process-global and deliberately has no reset API. Each CTest
# case therefore starts this focused production-Random.cpp harness in a fresh
# process, proving both install-before-observe and permanently closed branches.
add_executable(game_random_installation_tests
  game_random_installation_tests.cpp
  ${CMAKE_SOURCE_DIR}/sgp/Random.cpp)
target_link_libraries(game_random_installation_tests
  PRIVATE JA2::EngineCore SDL3::SDL3 Threads::Threads)
target_compile_features(game_random_installation_tests PRIVATE cxx_std_17)
add_test(NAME game_random_legacy_observation
  COMMAND game_random_installation_tests --legacy-observation)
add_test(NAME game_random_typed_observation
  COMMAND game_random_installation_tests --typed-observation)
add_test(NAME game_random_install_zero
  COMMAND game_random_installation_tests --install-zero)
add_test(NAME game_random_install_max
  COMMAND game_random_installation_tests --install-max)
add_test(NAME game_random_private_scope
  COMMAND game_random_installation_tests --private-scope)

add_executable(dedicated_checkpoint_eligibility_tests
  dedicated_checkpoint_eligibility_tests.cpp)
target_link_libraries(dedicated_checkpoint_eligibility_tests
  PRIVATE JA2::EngineCore)
target_compile_features(dedicated_checkpoint_eligibility_tests
  PRIVATE cxx_std_17)
add_test(NAME dedicated_checkpoint_eligibility
  COMMAND dedicated_checkpoint_eligibility_tests)

add_executable(runtime_boundary_state_tests runtime_boundary_state_tests.cpp)
target_link_libraries(runtime_boundary_state_tests PRIVATE JA2::EngineCore)
target_compile_features(runtime_boundary_state_tests PRIVATE cxx_std_17)
add_test(NAME runtime_boundary_state COMMAND runtime_boundary_state_tests)

add_executable(package_random_root_state_tests
  package_random_root_state_tests.cpp)
target_link_libraries(package_random_root_state_tests PRIVATE JA2::EngineCore)
target_compile_features(package_random_root_state_tests PRIVATE cxx_std_17)
add_test(NAME package_random_root_state COMMAND package_random_root_state_tests)

add_executable(runtime_checkpoint_v2_tests runtime_checkpoint_v2_tests.cpp)
target_link_libraries(runtime_checkpoint_v2_tests PRIVATE JA2::EngineCore)
target_compile_features(runtime_checkpoint_v2_tests PRIVATE cxx_std_17)
add_test(NAME runtime_checkpoint_v2 COMMAND runtime_checkpoint_v2_tests)

add_executable(runtime_random_checkpoint_tests
  runtime_random_checkpoint_tests.cpp)
target_link_libraries(runtime_random_checkpoint_tests PRIVATE JA2::EngineCore)
target_compile_features(runtime_random_checkpoint_tests PRIVATE cxx_std_17)
add_test(NAME runtime_random_checkpoint COMMAND runtime_random_checkpoint_tests)

add_executable(package_save_rng_policy_tests
  package_save_rng_policy_tests.cpp)
target_link_libraries(package_save_rng_policy_tests PRIVATE JA2::EngineCore)
target_compile_features(package_save_rng_policy_tests PRIVATE cxx_std_17)
add_test(NAME package_save_rng_policy COMMAND package_save_rng_policy_tests)

add_executable(package_random_transaction_tests
  package_random_transaction_tests.cpp)
target_link_libraries(package_random_transaction_tests PRIVATE JA2::EngineCore)
target_compile_features(package_random_transaction_tests PRIVATE cxx_std_17)
add_test(NAME package_random_transaction
  COMMAND package_random_transaction_tests)

# Gameplay Lua states delegate to Lua's stock RNG ordinarily, but switch to the
# process-owned campaign stream and make legacy reseeding a deterministic
# compatibility no-op in dedicated co-op.
add_executable(gameplay_lua_policy_tests
  gameplay_lua_policy_tests.cpp
  ${CMAKE_SOURCE_DIR}/Ja2/DedicatedServerOptions.cpp
  ${CMAKE_SOURCE_DIR}/lua/gameplay_lua_policy.cpp
  ${CMAKE_SOURCE_DIR}/sgp/Random.cpp)
target_link_libraries(gameplay_lua_policy_tests PRIVATE
  JA2::EngineCore SDL3::SDL3 Threads::Threads lua)
target_compile_features(gameplay_lua_policy_tests PRIVATE cxx_std_17)
add_test(NAME gameplay_lua_policy_ordinary
  COMMAND gameplay_lua_policy_tests --ordinary)
add_test(NAME gameplay_lua_policy_dedicated_coop
  COMMAND gameplay_lua_policy_tests --dedicated-coop)

# This executable deliberately links only the campaign/platform-independent
# target. It prevents accidental reliance on SDL, SGP, or JA2 globals from
# hiding behind the larger headless game harness.
add_executable(engine_core_tests engine_core_tests.cpp)
target_link_libraries(engine_core_tests PRIVATE JA2::EngineCore)
add_test(NAME engine_core COMMAND engine_core_tests)

# The legacy domain serializer still talks through HWFILE, but its byte schema
# is data-free. Compile the production serializer against a tiny in-memory
# FileMan surface and pin primitives plus representative production visitors to
# one canonical fixture on Windows, macOS, Linux, and the sanitizer job.
add_executable(save_serializer_golden_tests
  save_serializer_golden_tests.cpp
  ${CMAKE_SOURCE_DIR}/sgp/SaveSerializer.cpp)
target_include_directories(save_serializer_golden_tests PRIVATE
  ${CMAKE_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/Ja2
  ${CMAKE_SOURCE_DIR}/Strategic
  ${CMAKE_SOURCE_DIR}/sgp)
add_test(NAME save_serializer_golden COMMAND save_serializer_golden_tests)

# Packed VK configuration and frame-owned legacy scheduling are dependency-free
# models. This target prevents either from regaining SDL, Win32, or game-global
# dependencies while exercising aliases, injected input, debt, and discontinuities.
add_executable(utils_runtime_control_model_tests
  utils_runtime_control_model_tests.cpp
  ${CMAKE_SOURCE_DIR}/Utils/KeyBindingModel.cpp
  ${CMAKE_SOURCE_DIR}/Utils/LegacyClockScheduler.cpp)
target_include_directories(utils_runtime_control_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_features(utils_runtime_control_model_tests PRIVATE cxx_std_17)
add_test(NAME utils_runtime_control_model
  COMMAND utils_runtime_control_model_tests)

# UTF decoding, bounded glyph geometry, deterministic alpha coverage, and
# legacy metric normalization stay independent from stb, SDL, VFS, and game
# globals. The production WinFont adapter consumes this same model.
add_executable(portable_font_model_tests
  portable_font_model_tests.cpp)
target_include_directories(portable_font_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR})
target_compile_features(portable_font_model_tests PRIVATE cxx_std_17)
add_test(NAME portable_font_model COMMAND portable_font_model_tests)

# JA2's command vocabulary and replay schema are an adapter above Core. Keeping
# this as a separate executable makes both sides of that dependency testable.
add_executable(ja2_runtime_adapter_tests ja2_runtime_adapter_tests.cpp)
target_link_libraries(ja2_runtime_adapter_tests PRIVATE JA2::RuntimeAdapter)
add_test(NAME ja2_runtime_adapter COMMAND ja2_runtime_adapter_tests)

# Co-op join/reconnect requires a complete generation baseline before ordered
# tactical deltas can be applied. Keep the versioned baseline codec adapter-only
# and data-free so every host platform pins identical bytes and fail-closed
# decode behavior without installed game data.
add_executable(tactical_world_snapshot_codec_tests
  tactical_world_snapshot_codec_tests.cpp)
target_link_libraries(tactical_world_snapshot_codec_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME tactical_world_snapshot_codec
  COMMAND tactical_world_snapshot_codec_tests)

add_executable(tactical_interrupt_session_model_tests
  tactical_interrupt_session_model_tests.cpp
  ../Engine/Adapters/JA2/TacticalWorldSession.cpp)
target_include_directories(tactical_interrupt_session_model_tests PRIVATE ..)
add_test(NAME tactical_interrupt_session_model
  COMMAND tactical_interrupt_session_model_tests)

# The door action popup retains one exact actor/world/structure selection while
# UI callbacks are pending. Keep that lifecycle model adapter-only so raw JA2
# pointers, world storage, SDL, and presentation resources cannot leak into it.
add_executable(tactical_door_ui_session_tests
  tactical_door_ui_session_tests.cpp)
target_link_libraries(tactical_door_ui_session_tests PRIVATE JA2::RuntimeAdapter)
add_test(NAME tactical_door_ui_session COMMAND tactical_door_ui_session_tests)

add_executable(tactical_team_population_session_model_tests
  tactical_team_population_session_model_tests.cpp
  ../Engine/Adapters/JA2/TacticalWorldSession.cpp)
target_include_directories(tactical_team_population_session_model_tests
  PRIVATE ..)
add_test(NAME tactical_team_population_session_model
  COMMAND tactical_team_population_session_model_tests)

# Reload-all captures one bounded exact roster and its environment policy before
# touching legacy inventory state. This adapter-only target pins that value and
# replay codec without linking the game, SDL, or installed data.
add_executable(simulation_command_bulk_reload_model_tests
  simulation_command_bulk_reload_model_tests.cpp)
target_link_libraries(simulation_command_bulk_reload_model_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME simulation_command_bulk_reload_model
  COMMAND simulation_command_bulk_reload_model_tests)

# Equipment-driven mode/scope correction captures a complete value result and
# keeps presentation, continuation, and replication policy independent. This
# adapter-only target pins the structural contract, codec, and reference-model
# discard without linking the game, SDL, or installed data.
add_executable(simulation_command_weapon_configuration_model_tests
  simulation_command_weapon_configuration_model_tests.cpp)
target_link_libraries(simulation_command_weapon_configuration_model_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME simulation_command_weapon_configuration_model
  COMMAND simulation_command_weapon_configuration_model_tests)

# Retained AI and route traversal captures an exact actor/path precondition,
# while player intent remains a sentinel-only request. This adapter-only target
# pins the truth table, extended tag-11 codec, replay provenance, and explicit
# reference-model discard without linking the game or installed data.
add_executable(simulation_command_traversal_model_tests
  simulation_command_traversal_model_tests.cpp)
target_link_libraries(simulation_command_traversal_model_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME simulation_command_traversal_model
  COMMAND simulation_command_traversal_model_tests)

# Automatic AI, path, pending-action, and dialogue structure interactions use
# one retained value contract. This adapter-only target pins its truth table,
# tag-30 bytes, playback provenance, and explicit reference-model discard.
add_executable(simulation_command_world_object_model_tests
  simulation_command_world_object_model_tests.cpp)
target_link_libraries(simulation_command_world_object_model_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME simulation_command_world_object_model
  COMMAND simulation_command_world_object_model_tests)

# Multiplayer healing is a local-only authoritative vitals snapshot. This
# adapter-only target pins exact actor identity, the legacy signed-byte domain,
# appended tag-31 bytes, playback provenance, and reference-model behavior.
add_executable(simulation_command_actor_vitals_model_tests
  simulation_command_actor_vitals_model_tests.cpp)
target_link_libraries(simulation_command_actor_vitals_model_tests
  PRIVATE JA2::RuntimeAdapter)
add_test(NAME simulation_command_actor_vitals_model
  COMMAND simulation_command_actor_vitals_model_tests)

# The first typed dialogue effect coexists with the arbitrary legacy bitmask
# lane. This dependency-free model pins the tagged payload, full numeric
# domains, composite compatibility, and retained FIFO identity.
add_executable(dialogue_effect_payload_model_tests
  dialogue_effect_payload_model_tests.cpp)
target_include_directories(dialogue_effect_payload_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Tactical)
target_compile_features(dialogue_effect_payload_model_tests PRIVATE cxx_std_17)
add_test(NAME dialogue_effect_payload_model
  COMMAND dialogue_effect_payload_model_tests)

# Legacy map-temp action bytes overlap between campaign data sets. This tiny
# data-free test keeps their runtime codec independent from the full game host.
add_executable(campaign_map_change_code_tests
  campaign_map_change_code_tests.cpp)
target_include_directories(campaign_map_change_code_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_map_change_codes COMMAND campaign_map_change_code_tests)

# Application campaign choices are runtime policy above Engine/Core. This
# data-free target proves both built-in campaign paths without relying on the
# executable's JA2UB compile definition or legacy application globals.
add_executable(campaign_application_policy_tests
  campaign_application_policy_tests.cpp)
target_include_directories(campaign_application_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_application_policy COMMAND campaign_application_policy_tests)

# Tactical dialogue, animation, melee, and radar behavior consume the same live
# meanwhile capability. This data-free truth table also proves the UB path does
# not evaluate Arulco's legacy meanwhile-state probe.
add_executable(campaign_meanwhile_policy_tests
  campaign_meanwhile_policy_tests.cpp)
target_include_directories(campaign_meanwhile_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_meanwhile_policy COMMAND campaign_meanwhile_policy_tests)

# Door forcing and tunnel feedback are selected from the live campaign rather
# than from the executable's JA2UB compile definition.
add_executable(campaign_door_policy_tests
  campaign_door_policy_tests.cpp)
target_include_directories(campaign_door_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_door_policy COMMAND campaign_door_policy_tests)

# Power-generator, tunnel, fortified-door, and mine content is projected into
# typed sectors and grid sets. This data-free target pins both campaigns,
# distinct authored sentinels, and the live tunnel-enemy option decision.
add_executable(campaign_tactical_scenario_policy_tests
  campaign_tactical_scenario_policy_tests.cpp)
target_include_directories(campaign_tactical_scenario_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_tactical_scenario_policy
  COMMAND campaign_tactical_scenario_policy_tests)

# The contiguous UB strategic-sector script consumes one immutable typed
# snapshot. This data-free target pins the ordered quote/email/map/roof policy,
# including legacy coordinate aliases and short-circuit behavior.
add_executable(campaign_strategic_sector_script_policy_tests
  campaign_strategic_sector_script_policy_tests.cpp)
target_include_directories(campaign_strategic_sector_script_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_strategic_sector_script_policy
  COMMAND campaign_strategic_sector_script_policy_tests)

# The live JA25 scenario-origin byte is distinct from runtime campaign
# identity. This data-free target pins built-in, custom, and noncanonical save
# values plus the source-selection and short-circuit contract.
add_executable(campaign_strategic_ai_scenario_policy_tests
  campaign_strategic_ai_scenario_policy_tests.cpp)
target_include_directories(campaign_strategic_ai_scenario_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_strategic_ai_scenario_policy
  COMMAND campaign_strategic_ai_scenario_policy_tests)

# Strategic-event callback ownership is selected from the live campaign. This
# dependency-free target pins all fourteen routes plus the two live probes that
# must remain behind their campaign gates.
add_executable(campaign_strategic_event_policy_tests
  campaign_strategic_event_policy_tests.cpp)
target_include_directories(campaign_strategic_event_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_strategic_event_policy
  COMMAND campaign_strategic_event_policy_tests)

# First-battle loyalty, creature meanwhile state, Enrico mail, militia prompts,
# and Speck reactions remain in Strategic while campaign ownership crosses this
# dependency-free six-effect value boundary.
add_executable(campaign_strategic_content_policy_tests
  campaign_strategic_content_policy_tests.cpp)
target_include_directories(campaign_strategic_content_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_strategic_content_policy
  COMMAND campaign_strategic_content_policy_tests)

# Strategic-map guidance, custom-map processing, meanwhile scenes, and the UB
# strategic hooks are selected from the live campaign rather than JA2UB.
add_executable(campaign_map_screen_policy_tests
  campaign_map_screen_policy_tests.cpp)
target_include_directories(campaign_map_screen_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_map_screen_policy COMMAND campaign_map_screen_policy_tests)

# IMP activation passes and campaign text-resource fallback are selected from
# the live campaign rather than from the executable's JA2UB definition.
add_executable(campaign_imp_policy_tests
  campaign_imp_policy_tests.cpp)
target_include_directories(campaign_imp_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_imp_policy COMMAND campaign_imp_policy_tests)

# Campaign progress calculation and progress-triggered story events are
# selected from immutable runtime capabilities. This dependency-free target
# pins UB's signed legacy progress-key behavior and Arulco's threshold event.
add_executable(campaign_progress_policy_tests
  campaign_progress_policy_tests.cpp)
target_include_directories(campaign_progress_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_progress_policy COMMAND campaign_progress_policy_tests)

# Quest/fact availability, initial selection, completion rewards, laptop
# recovery, and POW support follow the live campaign. This dependency-free
# target also pins UB's leave-the-existing-fact-value-untouched behavior.
add_executable(campaign_quest_policy_tests
  campaign_quest_policy_tests.cpp)
target_include_directories(campaign_quest_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_quest_policy COMMAND campaign_quest_policy_tests)

# JA25 new-gun dialogue is selected from immutable runtime capabilities. This
# dependency-free target pins both call boundaries and their short-circuiting.
add_executable(campaign_gun_comment_policy_tests
  campaign_gun_comment_policy_tests.cpp)
target_include_directories(campaign_gun_comment_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_gun_comment_policy
  COMMAND campaign_gun_comment_policy_tests)

# NPC quote-file routing, old-save repair, Morris turn dialogue, and enemy
# surrender offers follow the live campaign rather than JA2UB.
add_executable(campaign_npc_policy_tests
  campaign_npc_policy_tests.cpp)
target_include_directories(campaign_npc_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_npc_policy COMMAND campaign_npc_policy_tests)

# Lua global names stay campaign-compatible while their initializer selects
# the live campaign rather than the JA2UB host definition.
add_executable(campaign_lua_global_policy_tests
  campaign_lua_global_policy_tests.cpp)
target_include_directories(campaign_lua_global_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_lua_global_policy
  COMMAND campaign_lua_global_policy_tests)

# LuaInitNPCs reads one live campaign policy per invocation and replays the
# exact legacy 40/2/28 callback groups only for Unfinished Business.
add_executable(campaign_lua_registration_policy_tests
  campaign_lua_registration_policy_tests.cpp)
target_include_directories(campaign_lua_registration_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_lua_registration_policy
  COMMAND campaign_lua_registration_policy_tests)

# Civilian quote catalogues, dedicated group records, surrender completion,
# and UB's unavailable-record sentinel follow the live campaign capability.
add_executable(campaign_civilian_quote_policy_tests
  campaign_civilian_quote_policy_tests.cpp)
target_include_directories(campaign_civilian_quote_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_civilian_quote_policy
  COMMAND campaign_civilian_quote_policy_tests)

# Dealer identities overlap in the legacy persisted slots. This data-free
# policy test verifies both complete rosters and their inverse mapping without
# selecting behavior through a host compile definition.
add_executable(campaign_dealer_policy_tests
  campaign_dealer_policy_tests.cpp)
target_include_directories(campaign_dealer_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_dealer_policy COMMAND campaign_dealer_policy_tests)

# Profile IDs and mercenary lifecycle behavior differ between campaigns while
# both implementations must remain available to every host.
add_executable(campaign_mercenary_policy_tests
  campaign_mercenary_policy_tests.cpp)
target_include_directories(campaign_mercenary_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_mercenary_policy COMMAND campaign_mercenary_policy_tests)

# Mercenary hiring and initial-sector setup consume one typed UB arrival
# snapshot per routed invocation. This dependency-free trace suite pins the two
# formerly eager argument probes, the complete content shape, and effect order.
add_executable(campaign_mercenary_arrival_content_tests
  campaign_mercenary_arrival_content_tests.cpp)
target_include_directories(campaign_mercenary_arrival_content_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_mercenary_arrival_content
  COMMAND campaign_mercenary_arrival_content_tests)

# Lua-authored arrival settings cross a typed, write-only application seam.
# This dependency-free target pins all seven slots plus Jerry's signed
# positive/negative/zero mutation contract without exposing GAME_UB_OPTIONS.
add_executable(campaign_mercenary_arrival_mutation_tests
  campaign_mercenary_arrival_mutation_tests.cpp)
target_include_directories(campaign_mercenary_arrival_mutation_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
target_compile_features(campaign_mercenary_arrival_mutation_tests
  PRIVATE cxx_std_17)
add_test(NAME campaign_mercenary_arrival_mutation
  COMMAND campaign_mercenary_arrival_mutation_tests)

# M.E.R.C. account, pricing, gear, availability, and Speck quote records are
# selected at runtime. This data-free target pins both complete policy paths
# without relying on the host executable's campaign compile definition.
add_executable(campaign_merc_site_policy_tests
  campaign_merc_site_policy_tests.cpp)
target_include_directories(campaign_merc_site_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_merc_site_policy COMMAND campaign_merc_site_policy_tests)

# A.I.M. links, salary presentation, contract pricing, and hiring controls are
# selected at runtime. This data-free target pins both complete policy paths.
add_executable(campaign_aim_site_policy_tests
  campaign_aim_site_policy_tests.cpp)
target_include_directories(campaign_aim_site_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_aim_site_policy COMMAND campaign_aim_site_policy_tests)

# Shared A.I.M. willingness decisions preserve relationship/refusal precedence
# without laptop UI, and reject absent profile IDs before native reads.
add_executable(campaign_aim_willingness_policy_tests
  campaign_aim_willingness_policy_tests.cpp)
target_include_directories(campaign_aim_willingness_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME campaign_aim_willingness_policy COMMAND campaign_aim_willingness_policy_tests)

# Email catalogs, insurance/shipment notices, tactical death notices, and
# M.E.R.C. level-up IDs are selected at runtime. The same data-free target pins
# the boundary checks used by Laptop's legacy containers, dropdowns, and
# mail-order scrolling.
add_executable(laptop_communications_policy_tests
  laptop_communications_policy_tests.cpp)
target_include_directories(laptop_communications_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2 ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_communications_policy
  COMMAND laptop_communications_policy_tests)

# Insurance page navigation, purchase validation, coverage arithmetic, and
# payout counts must remain safe without the legacy UI or campaign globals.
add_executable(insurance_site_model_tests
  insurance_site_model_tests.cpp)
target_include_directories(insurance_site_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME insurance_site_model
  COMMAND insurance_site_model_tests)

# File-viewer briefings/artwork and history quest text are selected at runtime.
# This data-free target pins both campaigns and every optional-asset fallback,
# including paired quest start/completion record indices.
add_executable(laptop_campaign_content_policy_tests
  laptop_campaign_content_policy_tests.cpp)
target_include_directories(laptop_campaign_content_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Ja2)
add_test(NAME laptop_campaign_content_policy
  COMMAND laptop_campaign_content_policy_tests)

# Bobby Ray's configured cart size, fixed legacy save records, stock counters,
# and shipment-region arrays meet at old raw-storage boundaries. Keep the
# capacity/ownership model independently executable and data-free.
add_executable(bobby_ray_commerce_model_tests
  bobby_ray_commerce_model_tests.cpp)
target_include_directories(bobby_ray_commerce_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME bobby_ray_commerce_model
  COMMAND bobby_ray_commerce_model_tests)

# Catalogue page counts, navigation, visible item slots, and backing-data
# indexes must stay safe without loading the storefront UI or campaign data.
add_executable(bobby_ray_catalogue_model_tests
  bobby_ray_catalogue_model_tests.cpp)
target_include_directories(bobby_ray_catalogue_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME bobby_ray_catalogue_model
  COMMAND bobby_ray_catalogue_model_tests)

# Bobby Ray destination windows and shipment rows are sparse, mutable UI
# views. Keep empty, stale, exact-end, and visible-slot rules data-free.
add_executable(bobby_ray_fulfilment_model_tests
  bobby_ray_fulfilment_model_tests.cpp)
target_include_directories(bobby_ray_fulfilment_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME bobby_ray_fulfilment_model
  COMMAND bobby_ray_fulfilment_model_tests)

# Homepage signs, catalogue rows, order controls/drop-downs, and shipment rows
# must use identical geometry for drawing, input, scrolling, and invalidation.
add_executable(bobby_ray_layout_tests
  bobby_ray_layout_tests.cpp)
target_include_directories(bobby_ray_layout_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME bobby_ray_layout
  COMMAND bobby_ray_layout_tests)

# Finance, history, and email use persisted paginated record lists. Keep
# malformed layouts, stale saved pages, offsets, and exact-end views data-free.
add_executable(laptop_record_page_model_tests
  laptop_record_page_model_tests.cpp)
target_include_directories(laptop_record_page_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_record_page_model
  COMMAND laptop_record_page_model_tests)

# Email's mutable message/page lists, persisted indices, and localized buffers
# meet at a legacy raw-storage boundary. Keep empty, stale, exact-end,
# overflow, and truncation behavior independently executable and data-free.
add_executable(laptop_email_list_model_tests
  laptop_email_list_model_tests.cpp)
target_include_directories(laptop_email_list_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_email_list_model
  COMMAND laptop_email_list_model_tests)

# Personnel's live and departed rosters are sparse, mutable views backed by
# fixed legacy save arrays. Keep profile validation, duplicate repair,
# transactional category changes, page selection, and inventory windows
# independently executable and data-free.
add_executable(laptop_personnel_roster_model_tests
  laptop_personnel_roster_model_tests.cpp)
target_include_directories(laptop_personnel_roster_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_personnel_roster_model
  COMMAND laptop_personnel_roster_model_tests)

# Campaign History combines persisted incident tails with mutable summary,
# detail, and news navigation. Keep stale/empty page rules, report retention,
# saturating totals, exact transfers, picture bounds, direction composition,
# and bounded fixed-buffer copying independently executable and data-free.
add_executable(laptop_campaign_history_model_tests
  laptop_campaign_history_model_tests.cpp)
target_include_directories(laptop_campaign_history_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_campaign_history_model
  COMMAND laptop_campaign_history_model_tests)

# The final Laptop audit shares one dependency-free contract for the remaining
# mutable pages: signed/exact-end selections, stale pagination, bounded text,
# and exact binary transfers.
add_executable(laptop_ui_state_model_tests
  laptop_ui_state_model_tests.cpp)
target_include_directories(laptop_ui_state_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_ui_state_model
  COMMAND laptop_ui_state_model_tests)

# A.I.M.'s profile page has two fixed-pixel artwork variants. Keep drawing,
# mouse hitboxes, stat rows, equipment cells, and navigation coordinates on one
# independently executable geometry contract.
add_executable(aim_member_profile_layout_tests
  aim_member_profile_layout_tests.cpp)
target_include_directories(aim_member_profile_layout_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME aim_member_profile_layout
  COMMAND aim_member_profile_layout_tests)

# The remaining A.I.M. site geometry is shared by video rendering/control
# creation, facial-index drawing/hitboxes/navigation, and policy title
# variants. Keep those contracts executable without the legacy UI runtime.
add_executable(aim_website_layout_tests
  aim_website_layout_tests.cpp)
target_include_directories(aim_website_layout_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME aim_website_layout
  COMMAND aim_website_layout_tests)

# M.E.R.C.'s inventory artwork, tooltip regions, item placement, and loadout
# controls must consume the same dependency-free grid geometry.
add_executable(merc_files_layout_tests
  merc_files_layout_tests.cpp)
target_include_directories(merc_files_layout_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME merc_files_layout
  COMMAND merc_files_layout_tests)

# Shared legacy UI helpers expose signed handles, bounded callback mappings,
# and slider geometry to every application host. Keep exact-end, zero-extent,
# duplicate-ID, stale-ID, and full-capacity behavior independently executable.
add_executable(utils_ui_state_model_tests
  utils_ui_state_model_tests.cpp)
target_include_directories(utils_ui_state_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_ui_state_model
  COMMAND utils_ui_state_model_tests)

# Cursor catalogue selection, animation, flashing, mouse levels, and chance-bar
# geometry must remain safe without loading SDL, SGP, tactical state, or assets.
add_executable(utils_cursor_state_model_tests
  utils_cursor_state_model_tests.cpp)
target_include_directories(utils_cursor_state_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_cursor_state_model
  COMMAND utils_cursor_state_model_tests)

# Shared message, localization, and fixed-buffer text paths need the same
# negative/exact-end, capacity, serialization, and lazy-load rules in every
# host. Keep those rules independently executable and data-free.
add_executable(utils_text_state_model_tests
  utils_text_state_model_tests.cpp)
target_include_directories(utils_text_state_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_text_state_model
  COMMAND utils_text_state_model_tests)

# INI/property/XML persistence shares strict numeric parsing, transactional
# publication, bounded destinations, escaping, and exact transfer rules.
# Keep malformed-input and zero-capacity behavior data-free.
add_executable(utils_data_boundary_model_tests
  utils_data_boundary_model_tests.cpp)
target_include_directories(utils_data_boundary_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_data_boundary_model
  COMMAND utils_data_boundary_model_tests)

# Legacy filename joins and wide-text wrapping sit below rendering and FileMan.
# Keep their exact-capacity and no-space behavior independently testable.
add_executable(utils_legacy_utilities_model_tests
  utils_legacy_utilities_model_tests.cpp)
target_include_directories(utils_legacy_utilities_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_legacy_utilities_model
  COMMAND utils_legacy_utilities_model_tests)

# Indexed localization XML overlays are sparse and may repeat records, but no
# record may reach the fixed legacy tables until every index and text payload
# has parsed successfully. Keep those rules executable without Expat or JA2.
add_executable(utils_indexed_xml_model_tests
  utils_indexed_xml_model_tests.cpp)
target_include_directories(utils_indexed_xml_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_indexed_xml_model
  COMMAND utils_indexed_xml_model_tests)

# Shared cinematic, music, and sound adapters own fixed slots, opaque callback
# epochs, clipped frame geometry, PCM queue limits, and positional attenuation.
# Keep their reusable boundary rules independently executable and data-free.
add_executable(utils_media_lifecycle_model_tests
  utils_media_lifecycle_model_tests.cpp)
target_include_directories(utils_media_lifecycle_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_media_lifecycle_model
  COMMAND utils_media_lifecycle_model_tests)

# The tactical Event Pump still exposes raw legacy packets, but its replacement
# queue semantics are independently testable: exact schemas, owned payloads,
# FIFO/delayed ordering, bounded failure, and complete teardown.
add_executable(tactical_event_queue_model_tests
  tactical_event_queue_model_tests.cpp)
target_include_directories(tactical_event_queue_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME tactical_event_queue_model
  COMMAND tactical_event_queue_model_tests)

# Offline image conversion has legacy signed dimensions and 32-bit on-disk
# lengths. Keep its checked geometry, staging, and palette rules executable
# without the editor, renderer, VFS, or filesystem.
add_executable(utils_image_utility_model_tests
  utils_image_utility_model_tests.cpp)
target_include_directories(utils_image_utility_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME utils_image_utility_model
  COMMAND utils_image_utility_model_tests)

# Language identity, resource paths, and layout policy are runtime data even
# while the legacy global text catalogs remain one-per-archive. Keep the full
# supported catalog and its persisted identifiers independently executable.
add_executable(i18n_language_catalog_tests
  i18n_language_catalog_tests.cpp)
add_test(NAME i18n_language_catalog
  COMMAND i18n_language_catalog_tests)

# The first seven immutable TextCatalog domains own all eight scalar labels,
# the indexed game-time and AIM Sort tables, and the 85-entry exporter-only
# cohort while a tiny compiled seam preserves today's g_lang-selected default.
# This target links no game, SDL, VFS, archive, or installed localization data.
add_executable(i18n_text_catalog_tests
  i18n_text_catalog_tests.cpp
  ${CMAKE_SOURCE_DIR}/i18n/TextCatalog.cpp
  ${CMAKE_SOURCE_DIR}/i18n/language.cpp)
target_compile_definitions(i18n_text_catalog_tests PRIVATE ENGLISH)
target_include_directories(i18n_text_catalog_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/i18n
  ${CMAKE_SOURCE_DIR}/i18n/include)
target_compile_features(i18n_text_catalog_tests PRIVATE cxx_std_17)
add_test(NAME i18n_text_catalog COMMAND i18n_text_catalog_tests)

# The selected-catalog adapter borrows all legacy storage shapes but the
# injected sink must copy immediately. Link the English catalog directly so
# empty suppression, absolute indices, TextPack agreement, and later snapshots
# of mutable globals stay executable without VFS or the game application.
add_executable(selected_catalog_export_tests
  selected_catalog_export_tests.cpp
  ${CMAKE_SOURCE_DIR}/i18n/SelectedCatalogExport.cpp
  ${CMAKE_SOURCE_DIR}/i18n/TextCatalog.cpp
  ${CMAKE_SOURCE_DIR}/i18n/language.cpp
  ${CMAKE_SOURCE_DIR}/i18n/_EnglishText.cpp)
target_compile_definitions(selected_catalog_export_tests PRIVATE ENGLISH)
target_include_directories(selected_catalog_export_tests PRIVATE
  ${CMAKE_SOURCE_DIR}/i18n
  ${CMAKE_SOURCE_DIR}/i18n/include)
target_compile_features(selected_catalog_export_tests PRIVATE cxx_std_17)
add_test(NAME selected_catalog_export COMMAND selected_catalog_export_tests)

# Campaign and build-conditioned translations are language data selected by an
# explicit policy. This data-free model pins the key schema and all four policy
# quadrants without linking a legacy text catalog or game application.
add_executable(i18n_conditional_text_policy_tests
  i18n_conditional_text_policy_tests.cpp)
target_include_directories(i18n_conditional_text_policy_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/i18n/include)
add_test(NAME i18n_conditional_text_policy
  COMMAND i18n_conditional_text_policy_tests)

# Compile the narrow legacy publication seam in all four combinations. This
# also proves that its selected literals still initialize fixed CHAR16 rows.
function(add_i18n_compiled_conditional_text_test target expect_ub expect_beta)
  add_executable(${target} i18n_compiled_conditional_text_tests.cpp)
  target_include_directories(${target} PRIVATE
    ${CMAKE_SOURCE_DIR}/i18n
    ${CMAKE_SOURCE_DIR}/i18n/include)
  target_compile_definitions(${target} PRIVATE
    I18N_EXPECT_CAMPAIGN_UB=${expect_ub}
    I18N_EXPECT_BUILD_BETA=${expect_beta}
    ${ARGN})
  add_test(NAME ${target} COMMAND ${target})
endfunction()

add_i18n_compiled_conditional_text_test(
  i18n_compiled_conditional_text_ja2_release_tests 0 0)
add_i18n_compiled_conditional_text_test(
  i18n_compiled_conditional_text_ja2_beta_tests 0 1 JA2BETAVERSION)
add_i18n_compiled_conditional_text_test(
  i18n_compiled_conditional_text_ja2ub_release_tests 1 0 JA2UB)
add_i18n_compiled_conditional_text_test(
  i18n_compiled_conditional_text_ja2ub_beta_tests
  1 1 JA2UB JA2BETAVERSION)

# Items.xml combines a cleared base item table with persistent auxiliary
# arrays and optional, field-presence-aware localization overlays. Keep its
# index, narrowing, inheritance, rollback, and publish rules data-free before
# the legacy Expat callback is moved onto the transaction in later slices.
add_executable(item_data_staging_model_tests
  item_data_staging_model_tests.cpp)
target_include_directories(item_data_staging_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Utils)
add_test(NAME item_data_staging_model
  COMMAND item_data_staging_model_tests)

# Encyclopedia is disabled in the current product configuration, but it is
# still maintained source rather than dead text. Compile its complete path in
# every host so dormant bounds and ownership code cannot silently decay.
add_library(laptop_encyclopedia_compile_check OBJECT
  "${CMAKE_SOURCE_DIR}/Laptop/Encyclopedia_new.cpp"
  "${CMAKE_SOURCE_DIR}/Laptop/Encyclopedia_Data_new.cpp"
  "${CMAKE_SOURCE_DIR}/Laptop/BriefingRoom_Data.cpp")
target_compile_definitions(laptop_encyclopedia_compile_check
  PRIVATE ENCYCLOPEDIA_WORKS)

# XML callbacks receive text in arbitrary chunks. Keep accumulation, strict
# integer narrowing, explicit legacy-byte sentinels, index validation, and
# fixed-buffer copying data-free.
add_executable(laptop_localization_input_model_tests
  laptop_localization_input_model_tests.cpp)
target_include_directories(laptop_localization_input_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_localization_input_model
  COMMAND laptop_localization_input_model_tests)

# IMP page transitions, generated-profile indices, and XML-backed portrait and
# voice cycling share one dependency-free lifecycle contract.
add_executable(laptop_imp_creation_state_model_tests
  laptop_imp_creation_state_model_tests.cpp)
target_include_directories(laptop_imp_creation_state_model_tests
  PRIVATE ${CMAKE_SOURCE_DIR}/Laptop)
add_test(NAME laptop_imp_creation_state_model
  COMMAND laptop_imp_creation_state_model_tests)

# A dedicated process replaces global allocation hooks while measuring the
# observer hot path. Keeping it separate avoids coupling allocation accounting
# to unrelated adapter tests or their setup work.
add_executable(tactical_observer_allocation_tests
  tactical_observer_allocation_tests.cpp)
target_link_libraries(tactical_observer_allocation_tests PRIVATE JA2::RuntimeAdapter)
add_test(NAME tactical_observer_allocations COMMAND tactical_observer_allocation_tests)

# Exercise the production legacy tile-cache implementation with data-free
# surface/structure stubs. Keeping the real translation unit in this target
# makes cache-capacity and lifecycle regressions available to ASan without a
# complete JA2 data installation.
add_executable(tile_cache_tests
  tile_cache_tests.cpp
  "${CMAKE_SOURCE_DIR}/TileEngine/Tile Cache.cpp"
)
add_test(NAME tile_cache COMMAND tile_cache_tests)

# Compile the TacticalActor aggregate through its focused header only. This
# prevents the declaration from depending on the legacy Soldier Control facade.
add_executable(tactical_actor_header_tests tactical_actor_header_tests.cpp)
add_test(NAME tactical_actor_header COMMAND tactical_actor_header_tests)

# Compile legacy application API headers that expose actor references without
# importing the broad Soldier Control compatibility facade.
add_executable(tactical_actor_api_headers_tests
  tactical_actor_api_headers_tests.cpp)
add_test(NAME tactical_actor_api_headers
  COMMAND tactical_actor_api_headers_tests)

# Compile each remaining actor-facing application header in its own translation
# unit and prove that none imports the complete TacticalActor aggregate. Separate
# translation units prevent one legacy header's include order from masking a
# missing dependency in another.
set(tactical_actor_service_api_headers
  "Strategic/Assignments.h"
  "Strategic/Map Screen Interface.h"
  "Strategic/Merc Contract.h"
  "Strategic/Quest Debug System.h"
  "Strategic/Rebel Command.h"
  "Strategic/Strategic Town Loyalty.h"
  "Strategic/mapscreen.h"
  "Strategic/strategic.h"
  "Strategic/strategicmap.h"
  "Tactical/Animation Control.h"
  "Tactical/Animation Data.h"
  "Tactical/Bullets.h"
  "Tactical/Civ Quotes.h"
  "Tactical/Drugs And Alcohol.h"
  "Tactical/Food.h"
  "Tactical/Handle Items.h"
  "Tactical/Handle UI.h"
  "Tactical/Items.h"
  "Tactical/LOS.h"
  "Tactical/LogicalBodyTypes/Filter.h"
  "Tactical/Overhead.h"
  "Tactical/Soldier Add.h"
  "Tactical/Soldier Create.h"
  "Tactical/Soldier Profile.h"
  "Tactical/Vehicles.h"
  "Tactical/Weapons.h"
  "Tactical/faces.h"
  "Tactical/soldier profile type.h"
  "TacticalAI/ai.h"
  "Tactical/DynamicDialogue.h")
set(tactical_actor_service_api_header_sources)
foreach(tactical_actor_service_api_header IN LISTS
    tactical_actor_service_api_headers)
  string(MAKE_C_IDENTIFIER "${tactical_actor_service_api_header}"
    tactical_actor_service_api_header_id)
  set(tactical_actor_service_api_header_source
    "${CMAKE_CURRENT_BINARY_DIR}/tactical_actor_service_api_${tactical_actor_service_api_header_id}.cpp")
  file(GENERATE OUTPUT "${tactical_actor_service_api_header_source}" CONTENT
"#include \"${tactical_actor_service_api_header}\"
#include <type_traits>
template<class T, class = void> struct IsComplete : std::false_type {};
template<class T> struct IsComplete<T, std::void_t<decltype(sizeof(T))>> : std::true_type {};
static_assert(!IsComplete<TacticalActor>::value);
")
  list(APPEND tactical_actor_service_api_header_sources
    "${tactical_actor_service_api_header_source}")
endforeach()

# Compile each focused compatibility/schema contract by itself as well. These
# headers intentionally range from actor-facing declarations to value-only
# persistence constants, so this check is independent of the incomplete-actor
# assertion above.
set(tactical_actor_contract_headers
  "Strategic/Strategic Path Types.h"
  "Tactical/Grid Direction.h"
  "Tactical/Soldier Background Types.h"
  "Tactical/Soldier Drug Types.h"
  "Tactical/Soldier Palette.h"
  "Tactical/Soldier Patrol Types.h"
  "Tactical/Soldier Profile Constants.h"
  "Tactical/Soldier Stat Types.h"
  "Tactical/Taunt Types.h"
  "Tactical/Render Palette Effects.h"
  "Tactical/TacticalActorAnimationGeometry.h"
  "Tactical/TacticalActorAnimationSelection.h"
  "Tactical/TacticalActorAnimationState.h"
  "Tactical/TacticalActorAnimationTiming.h"
  "Tactical/TacticalActorBattleSounds.h"
  "Tactical/TacticalActorBleeding.h"
  "Tactical/TacticalActorBloodState.h"
  "Tactical/TacticalActorConsumables.h"
  "Tactical/TacticalActorCrowBehavior.h"
  "Tactical/TacticalActorDamageFeedback.h"
  "Tactical/TacticalActorDamageResolution.h"
  "Tactical/TacticalActorDebug.h"
  "Tactical/TacticalActorEmploymentTypes.h"
  "Tactical/TacticalActorEvents.h"
  "Tactical/TacticalActorInterrupts.h"
  "Tactical/TacticalActorLocomotion.h"
  "Tactical/TacticalActorLongActions.h"
  "Tactical/TacticalActorMovementState.h"
  "Tactical/TacticalActorMovementAudio.h"
  "Tactical/TacticalActorPendingActionTypes.h"
  "Tactical/TacticalActorPredicates.h"
  "Tactical/TacticalActorQuoteFlags.h"
  "Tactical/TacticalActorSkills.h"
  "Tactical/TacticalActorStateFlags.h"
  "Tactical/TacticalDestinationTypes.h")
set(tactical_actor_contract_header_sources)
foreach(tactical_actor_contract_header IN LISTS tactical_actor_contract_headers)
  string(MAKE_C_IDENTIFIER "${tactical_actor_contract_header}"
    tactical_actor_contract_header_id)
  set(tactical_actor_contract_header_source
    "${CMAKE_CURRENT_BINARY_DIR}/tactical_actor_contract_${tactical_actor_contract_header_id}.cpp")
  file(GENERATE OUTPUT "${tactical_actor_contract_header_source}" CONTENT
"#include \"${tactical_actor_contract_header}\"
")
  list(APPEND tactical_actor_contract_header_sources
    "${tactical_actor_contract_header_source}")
endforeach()
add_executable(tactical_actor_service_api_headers_tests
  tactical_actor_service_api_headers_tests.cpp
  ${tactical_actor_service_api_header_sources}
  ${tactical_actor_contract_header_sources})
add_test(NAME tactical_actor_service_api_headers
  COMMAND tactical_actor_service_api_headers_tests)

# Install the SDK, then configure, compile, and run a genuinely separate CMake
# project against find_package(JA2Engine). This catches missing public headers,
# non-exported symbols, and accidental source-tree include dependencies.
string(REPLACE ";" "|" engine_sdk_osx_architectures
  "${CMAKE_OSX_ARCHITECTURES}")
string(REPLACE ";" "|" engine_sdk_cxx_compiler
  "${CMAKE_CXX_COMPILER}")
add_test(
  NAME engine_sdk_consumer
  COMMAND ${CMAKE_COMMAND}
    "-DMAIN_BUILD_DIR=${CMAKE_BINARY_DIR}"
    "-DMAIN_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
    "-DSDK_CONSUMER_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/sdk_consumer"
    "-DSDK_TEST_ROOT=${CMAKE_CURRENT_BINARY_DIR}/sdk-consumer-test/$<CONFIG>"
    "-DSDK_INSTALL_LIBDIR=${CMAKE_INSTALL_LIBDIR}"
    "-DSDK_INSTALL_DATADIR=${CMAKE_INSTALL_DATADIR}"
    "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
    "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DGENERATOR_INSTANCE=${CMAKE_GENERATOR_INSTANCE}"
    "-DCXX_COMPILER_ENCODED=${engine_sdk_cxx_compiler}"
    "-DCXX_COMPILER_TARGET=${CMAKE_CXX_COMPILER_TARGET}"
    "-DTOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
    "-DOSX_ARCHITECTURES_ENCODED=${engine_sdk_osx_architectures}"
    "-DOSX_SYSROOT=${CMAKE_OSX_SYSROOT}"
    "-DOSX_DEPLOYMENT_TARGET=${CMAKE_OSX_DEPLOYMENT_TARGET}"
    "-DCONFIGURATION=$<CONFIG>"
    "-DSYSTEM_NAME=${CMAKE_SYSTEM_NAME}"
    "-DSANITIZER_ENABLED=${ADDRESS_SANITIZER}"
    -P ${CMAKE_SOURCE_DIR}/cmake/TestEngineSdk.cmake)

# Fast source-level ratchet for the productized SDK surface. The deeper
# engine_sdk_consumer test below the install boundary remains authoritative for
# compile/link/runtime behavior; this catches missing release assets, examples,
# compatibility metadata, and an accidentally broad pre-1.0 version rule.
add_test(
  NAME engine_sdk_product_contract
  COMMAND ${CMAKE_COMMAND}
    -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
    -DBINARY_ROOT=${CMAKE_CURRENT_BINARY_DIR}/sdk-product-contract/$<CONFIG>
    -P ${CMAKE_SOURCE_DIR}/cmake/CheckEngineSdkProduct.cmake)

add_test(
  NAME architecture_boundaries
  COMMAND ${CMAKE_COMMAND}
    -DSOURCE_ROOT=${CMAKE_SOURCE_DIR}
    -P ${CMAKE_SOURCE_DIR}/cmake/CheckArchitectureBoundaries.cmake)

# Keep the explicitly inventoried legacy campaign-preprocessor tail from
# growing between larger runtime-selection migrations. The dedicated lint
# workflow always runs this; expose it through CTest as well when the local
# build environment has Python.
find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
  add_test(
    NAME full_engine_coop_installed_campaign_status_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_campaign_status.py)
  add_test(
    NAME full_engine_coop_installed_battle_windows_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_battle_windows.py)
  add_test(
    NAME full_engine_coop_installed_movement_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_movement.py)
  add_test(
    NAME full_engine_coop_installed_fire_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_fire.py)
  add_test(
    NAME full_engine_coop_installed_inventory_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_inventory.py)
  add_test(
    NAME full_engine_coop_installed_drop_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_drop.py)
  add_test(
    NAME full_engine_coop_installed_drop_input_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_drop_input.py)
  add_test(
    NAME full_engine_coop_installed_equipment_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_equipment.py)
  add_test(
    NAME full_engine_coop_installed_first_aid_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_first_aid.py)
  add_test(
    NAME full_engine_coop_installed_loot_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_loot.py)
  add_test(
    NAME full_engine_coop_installed_portraits_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_portraits.py)
  add_test(
    NAME full_engine_coop_installed_reload_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_reload.py)
  add_test(
    NAME full_engine_coop_installed_smoke_options
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_smoke_options.py)
  add_test(
    NAME full_engine_coop_installed_turns_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_turns.py)
  add_test(
    NAME full_engine_coop_installed_campaign_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_campaign.py)
  add_test(
    NAME full_engine_coop_installed_campaign_restore_probe
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_CURRENT_SOURCE_DIR}/test_full_engine_coop_installed_campaign_restore.py)
  add_test(
    NAME full_engine_coop_installed_hiring_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_hiring.py)
  add_test(
    NAME full_engine_coop_installed_hiring_restore_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_hiring_restore.py)
  add_test(
    NAME full_engine_coop_installed_cohort_restore_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_cohort_restore.py)
  add_test(
    NAME full_engine_coop_installed_controlled_battle_return_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_controlled_battle_return.py)
  add_test(
    NAME full_engine_coop_installed_exit_grid_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_exit_grid.py)
  add_test(
    NAME full_engine_coop_installed_assignments_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_assignments.py)
  add_test(
    NAME full_engine_coop_installed_contracts_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_contracts.py)
  add_test(
    NAME full_engine_coop_installed_assign_menu_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_assign_menu.py)
  add_test(
    NAME full_engine_coop_installed_battle_resume_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_battle_resume.py)
  add_test(
    NAME full_engine_coop_installed_battle_save_diagnostic
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_battle_save_diagnostic.py)
  add_test(
    NAME full_engine_coop_installed_stealth_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_stealth.py)
  add_test(
    NAME full_engine_coop_installed_attach_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_attach.py)
  add_test(
    NAME full_engine_coop_installed_complex_items_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_complex_items.py)
  add_test(
    NAME full_engine_coop_installed_sector_save_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_sector_save.py)
  add_test(
    NAME full_engine_coop_installed_drassen_leg_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_drassen_leg.py)
  add_test(
    NAME full_engine_coop_installed_campaign_driver_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_campaign_driver.py)
  add_test(
    NAME full_engine_coop_installed_decision_resume_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_decision_resume.py)
  add_test(
    NAME full_engine_coop_installed_after_defeat_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_after_defeat.py)
  add_test(
    NAME full_engine_coop_installed_maps_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_maps.py)
  add_test(
    NAME full_engine_coop_installed_sectors_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_sectors.py)
  add_test(
    NAME full_engine_coop_installed_own_sector_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_own_sector.py)
  add_test(
    NAME full_engine_coop_installed_road_contract_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_road_contract.py)
  add_test(
    NAME full_engine_coop_installed_quitting_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_quitting.py)
  add_test(
    NAME full_engine_coop_installed_stairs_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_stairs.py)
  add_test(
    NAME full_engine_coop_installed_tour_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_tour.py)
  add_test(
    NAME full_engine_coop_installed_gallery_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_gallery.py)
  add_test(
    NAME full_engine_coop_installed_map_travel_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_travel.py)
  add_test(
    NAME full_engine_coop_installed_map_routes_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_routes.py)
  add_test(
    NAME full_engine_coop_installed_map_time_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_time.py)
  add_test(
    NAME full_engine_coop_installed_laptop_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_laptop.py)
  add_test(
    NAME full_engine_coop_installed_map_messages_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_messages.py)
  add_test(
    NAME full_engine_coop_installed_map_team_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_team.py)
  add_test(
    NAME full_engine_coop_installed_map_filters_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_filters.py)
  add_test(
    NAME full_engine_coop_installed_running_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_running.py)
  add_test(
    NAME full_engine_coop_installed_grenade_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_grenade.py)
  add_test(
    NAME full_engine_coop_installed_fought_battle_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_fought_battle.py)
  add_test(
    NAME full_engine_coop_installed_burst_fire_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_burst_fire.py)
  add_test(
    NAME full_engine_coop_installed_bayonet_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_bayonet.py)
  add_test(
    NAME full_engine_coop_installed_hand_over_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_hand_over.py)
  add_test(
    NAME full_engine_coop_installed_stable_ownership_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_stable_ownership.py)
  add_test(
    NAME full_engine_coop_installed_unload_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_unload.py)
  add_test(
    NAME full_engine_coop_installed_drassen_militia_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_drassen_militia.py)
  add_test(
    NAME full_engine_coop_installed_militia_box_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_militia_box.py)
  add_test(
    NAME full_engine_coop_installed_assignment_done_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_assignment_done.py)
  add_test(
    NAME full_engine_coop_installed_turn_banner_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_turn_banner.py)
  add_test(
    NAME full_engine_coop_installed_stock_panels_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_stock_panels.py)
  add_test(
    NAME full_engine_coop_installed_camera_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_camera.py)
  add_test(
    NAME full_engine_coop_installed_cursor_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_cursor.py)
  add_test(
    NAME full_engine_coop_installed_hover_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_hover.py)
  add_test(
    NAME full_engine_coop_installed_fire_preview_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_fire_preview.py)
  add_test(
    NAME full_engine_coop_installed_move_preview_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_move_preview.py)
  add_test(
    NAME full_engine_coop_installed_peaceful_clock_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_peaceful_clock.py)
  add_test(
    NAME full_engine_coop_installed_aim_landing_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_aim_landing.py)
  add_test(
    NAME full_engine_coop_installed_loaded_attack_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_loaded_attack.py)
  add_test(
    NAME full_engine_coop_installed_training_attack_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_training_attack.py)
  add_test(
    NAME full_engine_coop_installed_coordination_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_coordination.py)
  add_test(
    NAME full_engine_coop_installed_fire_tile_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_fire_tile.py)
  add_test(
    NAME full_engine_coop_installed_use_item_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_use_item.py)
  add_test(
    NAME full_engine_coop_installed_self_aid_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_self_aid.py)
  add_test(
    NAME full_engine_coop_installed_aid_walk_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_aid_walk.py)
  add_test(
    NAME full_engine_coop_installed_melee_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_melee.py)
  add_test(
    NAME full_engine_coop_installed_climb_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_climb.py)
  add_test(
    NAME full_engine_coop_installed_offline_lend_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_offline_lend.py)
  add_test(
    NAME full_engine_coop_installed_late_join_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_late_join.py)
  add_test(
    NAME full_engine_coop_installed_secured_stop_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_secured_stop.py)
  add_test(
    NAME full_engine_coop_installed_hideout_resume_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_hideout_resume.py)
  add_test(
    NAME full_engine_coop_installed_duty_resume_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_duty_resume.py)
  add_test(
    NAME full_engine_coop_installed_talk_abandoned_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_talk_abandoned.py)
  add_test(
    NAME full_engine_coop_installed_containers_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_containers.py)
  add_test(
    NAME full_engine_coop_installed_question_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_question.py)
  add_test(
    NAME full_engine_coop_installed_gear_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_gear.py)
  add_test(
    NAME full_engine_coop_installed_retreat_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_retreat.py)
  add_test(
    NAME full_engine_coop_installed_rooms_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_rooms.py)
  add_test(
    NAME full_engine_coop_installed_lamps_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_lamps.py)
  add_test(
    NAME full_engine_coop_installed_creatures_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_creatures.py)
  add_test(
    NAME full_engine_coop_installed_weeks_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_weeks.py)
  add_test(
    NAME full_engine_coop_installed_campaign_complete_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_campaign_complete.py)
  add_test(
    NAME full_engine_coop_installed_multi_leg_travel_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_multi_leg_travel.py)
  add_test(
    NAME full_engine_coop_installed_wilderness_notice_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_wilderness_notice.py)
  add_test(
    NAME full_engine_coop_installed_throw_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_throw.py)
  add_test(
    NAME full_engine_coop_installed_weapon_mode_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_weapon_mode.py)
  add_test(
    NAME full_engine_coop_installed_door_actions_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_door_actions.py)
  add_test(
    NAME full_engine_coop_installed_map_edge_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_map_edge.py)
  add_test(
    NAME full_engine_coop_installed_auto_bandage_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_auto_bandage.py)
  add_test(
    NAME full_engine_coop_installed_reinforcements_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_reinforcements.py)
  add_test(
    NAME full_engine_coop_installed_militia_battle_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_militia_battle.py)
  add_test(
    NAME full_engine_coop_installed_time_lead_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_time_lead.py)
  add_test(
    NAME full_engine_coop_installed_travel_refusal_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_travel_refusal.py)
  add_test(
    NAME full_engine_coop_installed_npc_dialogue_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_npc_dialogue.py)
  add_test(
    NAME full_engine_coop_installed_peaceful_sector_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_peaceful_sector.py)
  add_test(
    NAME full_engine_coop_installed_pending_hire_arrival_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_pending_hire_arrival.py)
  add_test(
    NAME full_engine_coop_installed_defensive_entry_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_defensive_entry.py)
  add_test(
    NAME full_engine_coop_installed_battle_history_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_battle_history.py)
  add_test(
    NAME full_engine_coop_installed_defensive_battle_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_defensive_battle.py)
  add_test(
    NAME full_engine_coop_installed_surrender_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_surrender.py)
  add_test(
    NAME full_engine_coop_installed_meanwhile_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_meanwhile.py)
  add_test(
    NAME full_engine_coop_installed_battle_notice_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_battle_notice.py)
  add_test(
    NAME full_engine_coop_installed_defeat_restore_probe
    COMMAND "${Python3_EXECUTABLE}" -m unittest discover
      -s "${CMAKE_CURRENT_SOURCE_DIR}"
      -p test_full_engine_coop_installed_defeat_restore.py)
  add_test(
    NAME full_engine_coop_installed_victory_restore_probe
    COMMAND ${Python3_EXECUTABLE} -m unittest discover
      -s ${CMAKE_CURRENT_SOURCE_DIR}
      -p test_full_engine_coop_installed_victory_restore.py)
  # Build-free shape, exact conditioned-value, linked GameStrings adapter,
  # ordered output-byte snapshots, source-derived limits, and exhaustive
  # raw-range/pointer-entry gates for all compiled catalogs. These remain
  # mandatory even while the legacy foreign executable matrix is allowed to
  # fail, and give developers one named no-build target.
  add_custom_target(i18n_text_schema_check
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_text_schema.py
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_text_schema.py
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_conditional_text.py
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_conditional_text.py
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_export_schema.py
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_export_schema.py
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMENT "Validating compiled text ABI, conditioned values, and exporter schema")
  add_test(
    NAME i18n_text_schema
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_text_schema.py)
  add_test(
    NAME i18n_text_schema_tool
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_text_schema.py)
  set_tests_properties(i18n_text_schema_tool PROPERTIES
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(
    NAME i18n_conditional_text_schema
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_conditional_text.py)
  add_test(
    NAME i18n_conditional_text_schema_tool
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_conditional_text.py)
  set_tests_properties(i18n_conditional_text_schema_tool PROPERTIES
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(
    NAME i18n_export_schema
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/check_i18n_export_schema.py)
  add_test(
    NAME i18n_export_schema_tool
    COMMAND ${Python3_EXECUTABLE} -m unittest
      tools/test_check_i18n_export_schema.py)
  set_tests_properties(i18n_export_schema_tool PROPERTIES
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  add_test(
    NAME campaign_compile_guards
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/lint_campaign_compile_guards.py)
  add_test(
    NAME world_tile_access
    COMMAND ${Python3_EXECUTABLE}
      ${CMAKE_SOURCE_DIR}/tools/lint_world_tile_access.py)
endif()

# Standalone multiplayer coordinator/relay server (no game engine).
# Uses the project-native SDL3_net TCP transport. Protocol
# admission and coordinator session behavior are covered above by the real-pump
# loopback test; a complete in-engine playthrough remains experimental. Built
# only when explicitly requested.
option(BUILD_JA2SERVER "Build the standalone ja2server MP coordinator" OFF)
if(BUILD_JA2SERVER)
  add_executable(ja2server
    ${CMAKE_SOURCE_DIR}/Multiplayer/ja2server/ja2server.cpp
    ${CMAKE_SOURCE_DIR}/Multiplayer/LegacyServerIngress.cpp
  )
  target_link_libraries(ja2server PRIVATE SdlNetTransport)
  if(APPLE)
    # The linker's ad-hoc signature on a bare arm64 executable can intermittently
    # fail dyld's page validation at launch (SIGKILL "Code Signature Invalid",
    # crash in dyld before main). Re-sign cleanly after every build to avoid it.
    add_custom_command(TARGET ja2server POST_BUILD
      COMMAND codesign --force --sign - $<TARGET_FILE:ja2server>
      VERBATIM)
  endif()
endif()



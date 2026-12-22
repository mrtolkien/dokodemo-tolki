# Only the half (or dongle) that runs the keymap needs the behavior.
if((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
  target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_LAYER_MODS app PRIVATE src/behaviors/behavior_layer_mods.c)
endif()

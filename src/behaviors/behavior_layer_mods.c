/*
 * SPDX-License-Identifier: MIT
 *
 * &mo that also holds modifiers. A macro of &mo and &kp cannot do this as the
 * hold of a hold-tap: macros run later, after the hold-tap has replayed the keys
 * it had captured, so those would still come from the layer below.
 */

#define DT_DRV_COMPAT zmk_behavior_layer_mods

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/keymap.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct behavior_layer_mods_config {
    uint32_t modifiers;
};

#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)

static const struct behavior_parameter_value_metadata param_values[] = {
    {
        .display_name = "Layer",
        .type = BEHAVIOR_PARAMETER_VALUE_TYPE_LAYER_ID,
    },
};

static const struct behavior_parameter_metadata_set param_metadata_set[] = {{
    .param1_values = param_values,
    .param1_values_len = ARRAY_SIZE(param_values),
}};

static const struct behavior_parameter_metadata metadata = {
    .sets_len = ARRAY_SIZE(param_metadata_set),
    .sets = param_metadata_set,
};

#endif // IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)

static int on_layer_mods_pressed(struct zmk_behavior_binding *binding,
                                 struct zmk_behavior_binding_event event) {
    const struct behavior_layer_mods_config *cfg =
        zmk_behavior_get_binding(binding->behavior_dev)->config;
    int err = zmk_keymap_layer_activate(binding->param1, false);
    if (err < 0) {
        return err;
    }
    return raise_zmk_keycode_state_changed_from_encoded(cfg->modifiers, true, event.timestamp);
}

static int on_layer_mods_released(struct zmk_behavior_binding *binding,
                                  struct zmk_behavior_binding_event event) {
    const struct behavior_layer_mods_config *cfg =
        zmk_behavior_get_binding(binding->behavior_dev)->config;
    // The modifiers go first, and the layer goes even when that fails.
    int err = raise_zmk_keycode_state_changed_from_encoded(cfg->modifiers, false, event.timestamp);
    int layer_err = zmk_keymap_layer_deactivate(binding->param1, false);
    return err < 0 ? err : layer_err;
}

static const struct behavior_driver_api behavior_layer_mods_driver_api = {
    .binding_pressed = on_layer_mods_pressed,
    .binding_released = on_layer_mods_released,
#if IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
    .parameter_metadata = &metadata,
#endif // IS_ENABLED(CONFIG_ZMK_BEHAVIOR_METADATA)
};

#define LAYER_MODS_INST(n)                                                                         \
    static const struct behavior_layer_mods_config behavior_layer_mods_config_##n = {              \
        .modifiers = DT_INST_PROP(n, modifiers),                                                   \
    };                                                                                             \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, NULL, &behavior_layer_mods_config_##n, POST_KERNEL,     \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_layer_mods_driver_api);

DT_INST_FOREACH_STATUS_OKAY(LAYER_MODS_INST)

#endif // DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

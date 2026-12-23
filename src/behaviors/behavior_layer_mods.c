/*
 * SPDX-License-Identifier: MIT
 *
 * &mo that also holds modifiers. A macro of &mo and &kp cannot do this as the
 * hold of a hold-tap: macros run later, after the hold-tap has replayed the keys
 * it had captured, so those would still come from the layer below.
 *
 * A partner modifier that is already held adds more modifiers, so that two keys
 * pressed together send the same chord whichever of them lands first.
 */

#define DT_DRV_COMPAT zmk_behavior_layer_mods

#include <zephyr/device.h>
#include <drivers/behavior.h>
#include <zephyr/logging/log.h>

#include <zmk/behavior.h>
#include <zmk/event_manager.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid.h>
#include <zmk/keymap.h>

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

struct behavior_layer_mods_config {
    uint32_t modifiers;
    // Both are 0 when there is no partner.
    uint32_t partner;
    uint32_t partner_modifiers;
};

struct behavior_layer_mods_data {
    bool partner_active;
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

static bool is_partner_held(const struct behavior_layer_mods_config *cfg) {
    if (!cfg->partner) {
        return false;
    }
    uint8_t bit = ZMK_HID_USAGE_ID(cfg->partner) - HID_USAGE_KEY_KEYBOARD_LEFTCONTROL;
    return zmk_hid_get_explicit_mods() & BIT(bit);
}

static int release_partner_modifiers(const struct device *dev, int64_t timestamp) {
    const struct behavior_layer_mods_config *cfg = dev->config;
    struct behavior_layer_mods_data *data = dev->data;
    if (!data->partner_active) {
        return 0;
    }
    data->partner_active = false;
    return raise_zmk_keycode_state_changed_from_encoded(cfg->partner_modifiers, false, timestamp);
}

static int on_layer_mods_pressed(struct zmk_behavior_binding *binding,
                                 struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct behavior_layer_mods_config *cfg = dev->config;
    struct behavior_layer_mods_data *data = dev->data;
    int err = zmk_keymap_layer_activate(binding->param1, false);
    if (err < 0) {
        return err;
    }
    if (is_partner_held(cfg)) {
        data->partner_active = true;
        raise_zmk_keycode_state_changed_from_encoded(cfg->partner_modifiers, true, event.timestamp);
    }
    return raise_zmk_keycode_state_changed_from_encoded(cfg->modifiers, true, event.timestamp);
}

static int on_layer_mods_released(struct zmk_behavior_binding *binding,
                                  struct zmk_behavior_binding_event event) {
    const struct device *dev = zmk_behavior_get_binding(binding->behavior_dev);
    const struct behavior_layer_mods_config *cfg = dev->config;
    release_partner_modifiers(dev, event.timestamp);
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
        .partner = DT_INST_PROP_OR(n, partner, 0),                                                 \
        .partner_modifiers = DT_INST_PROP_OR(n, partner_modifiers, 0),                             \
    };                                                                                             \
    static struct behavior_layer_mods_data behavior_layer_mods_data_##n;                           \
    BEHAVIOR_DT_INST_DEFINE(n, NULL, NULL, &behavior_layer_mods_data_##n,                          \
                            &behavior_layer_mods_config_##n, POST_KERNEL,                          \
                            CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_layer_mods_driver_api);

DT_INST_FOREACH_STATUS_OKAY(LAYER_MODS_INST)

#define LAYER_MODS_DEV(n) DEVICE_DT_INST_GET(n),

static const struct device *const layer_mods_devs[] = {DT_INST_FOREACH_STATUS_OKAY(LAYER_MODS_DEV)};

// The added modifiers go with the partner, even while the layer stays held.
static int layer_mods_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);
    if (ev == NULL || ev->state || ev->usage_page != HID_USAGE_KEY) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    for (int i = 0; i < ARRAY_SIZE(layer_mods_devs); i++) {
        const struct behavior_layer_mods_config *cfg = layer_mods_devs[i]->config;
        if (cfg->partner && ev->keycode == ZMK_HID_USAGE_ID(cfg->partner)) {
            release_partner_modifiers(layer_mods_devs[i], ev->timestamp);
        }
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(behavior_layer_mods, layer_mods_listener);
ZMK_SUBSCRIPTION(behavior_layer_mods, zmk_keycode_state_changed);

#endif // DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#include "property_handlers.h"
#include "flash.h"
#include "memory_map.h"
#include "openflap.h"

#include <stdint.h>
#include <string.h>

static of_ctx_t *of_ctx = NULL; /* Set during initialization. */

extern uint32_t checksum;

bool property_firmware_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    if (*size != FLASH_PAGE_SIZE + 2) {
        return false;
    }

    uint32_t page = (uint32_t)buf[0] << 8 | (uint32_t)buf[1];
    if (page >= APP_SIZE / FLASH_PAGE_SIZE) {
        return false;
    }

    uint32_t addr = (uint32_t)APP_N_START_PTR(NEW_APP) + page * FLASH_PAGE_SIZE;
    flash_write(addr, (buf + 2), FLASH_PAGE_SIZE);
    return true;
}

bool property_firmware_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size = strlen(GIT_VERSION);
    strncpy((char *)buf, GIT_VERSION, MDL_PAYLOAD_SIZE_MAX); // Reserve 4 bytes for checksum
    // append checksum bytes
    buf[(*size)++] = (checksum >> 24) & 0xFF;
    buf[(*size)++] = (checksum >> 16) & 0xFF;
    buf[(*size)++] = (checksum >> 8) & 0xFF;
    buf[(*size)++] = checksum & 0xFF;
    return true;
}

bool property_command_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    switch (buf[0]) {
        case CMD_REBOOT:
            /* Reboot is handled later to allow graceful end of communication. */
            of_ctx->reboot = true;
            break;
        case CMD_MOTOR_UNLOCK:
            of_ctx->motor_control_override = false; /* Enable the motor control. */
            break;
        case CMD_OFFSET_RESET:
            /* Reset the offset to zero and set the flap setpoint to zero. */
            of_ctx->flap_setpoint = 0;
            of_ctx->flap_position =
                flapIndex_wrap_calc((int16_t)(of_ctx->flap_position) - (int16_t)of_ctx->of_config.encoder_offset);
            of_ctx->of_config.encoder_offset = 0;
            distance_update(of_ctx);
            of_ctx->store_config = true;
            break;
        default:
            break;
    }
    return true;
}

bool property_module_info_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_hal_is_column_end() ? 1 : 0; // Is last module in column
    return true;
}

bool property_character_set_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    if (*size != sizeof(of_ctx->of_config.symbol_set)) {
        return false;
    }

    if (memcmp(of_ctx->of_config.symbol_set, buf, *size)) {
        memcpy(of_ctx->of_config.symbol_set, buf, *size);
        of_ctx->store_config = true;
    }

    return true;
}
bool property_character_set_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size = 4 * SYMBOL_CNT; /* bytes per character to support UTF-8. */
    memcpy(buf, of_ctx->of_config.symbol_set, 4 * SYMBOL_CNT);
    return true;
}

bool property_offset_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    if (*size != 1 || buf[0] >= ENCODER_PULSES_PER_REVOLUTION) {
        return false;
    }

    if (of_ctx->of_config.encoder_offset == buf[0]) {
        return true; /* Already Set. */
    }

    if (of_ctx->flap_distance > 0) {
        // Offset can only be changed when flap is not moving
        return false;
    }

    int16_t offset_delta             = (int16_t)buf[0] - (int16_t)of_ctx->of_config.encoder_offset;
    of_ctx->of_config.encoder_offset = buf[0];
    of_ctx->flap_position            = flapIndex_wrap_calc((int16_t)(of_ctx->flap_position) + offset_delta);
    distance_update(of_ctx);
    of_ctx->store_config = true;
    return true;
}
bool property_offset_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->of_config.encoder_offset;
    return true;
}

bool property_character_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    of_ctx->flap_setpoint = buf[0] * ENCODER_PULSES_PER_SYMBOL;
    distance_update(of_ctx);
    if (of_ctx->flap_distance < of_ctx->of_config.minimum_rotation * ENCODER_PULSES_PER_SYMBOL) {
        of_ctx->extend_revolution = true;
        of_ctx->flap_distance += ENCODER_PULSES_PER_REVOLUTION;
    }
    return true;
}

bool property_character_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->flap_position / ENCODER_PULSES_PER_SYMBOL;
    return true;
}

bool minimum_rotation_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    uint8_t minimum_rotation = (buf[0] < SYMBOL_CNT ? buf[0] : SYMBOL_CNT - 1);
    if (of_ctx->of_config.minimum_rotation == minimum_rotation) {
        return true; /* Already Set. */
    }
    of_ctx->of_config.minimum_rotation = minimum_rotation;
    of_ctx->store_config               = true;
    return true;
}

bool minimum_rotation_property_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->of_config.minimum_rotation;
    return true;
}

bool color_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    uint32_t foreground = (uint32_t)buf[0] << 16 | (uint32_t)buf[1] << 8 | (uint32_t)buf[2];
    uint32_t background = (uint32_t)buf[3] << 16 | (uint32_t)buf[4] << 8 | (uint32_t)buf[5];
    if (of_ctx->of_config.color.foreground == foreground && of_ctx->of_config.color.background == background) {
        return true; /* Already Set. */
    }
    of_ctx->of_config.color.foreground = foreground;
    of_ctx->of_config.color.background = background;
    of_ctx->store_config               = true;
    return true;
}

bool color_property_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->of_config.color.foreground >> 16;
    buf[(*size)++] = of_ctx->of_config.color.foreground >> 8;
    buf[(*size)++] = of_ctx->of_config.color.foreground;
    buf[(*size)++] = of_ctx->of_config.color.background >> 16;
    buf[(*size)++] = of_ctx->of_config.color.background >> 8;
    buf[(*size)++] = of_ctx->of_config.color.background;
    return true;
}

bool motion_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    if (of_ctx->of_config.motion.min_pwm == buf[0] && of_ctx->of_config.motion.max_pwm == buf[1] &&
        of_ctx->of_config.motion.min_ramp_distance == buf[2] && of_ctx->of_config.motion.max_ramp_distance == buf[3]) {
        return true; /* Already Set. */
    }
    of_ctx->of_config.motion.min_pwm           = (buf[0] >= 35 ? buf[0] : 35);
    of_ctx->of_config.motion.max_pwm           = (buf[1] <= 200 ? buf[1] : 200);
    of_ctx->of_config.motion.min_ramp_distance = buf[2];
    of_ctx->of_config.motion.max_ramp_distance = buf[3];
    of_ctx->store_config                       = true;
    return true;
}

bool motion_property_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->of_config.motion.min_pwm;
    buf[(*size)++] = of_ctx->of_config.motion.max_pwm;
    buf[(*size)++] = of_ctx->of_config.motion.min_ramp_distance;
    buf[(*size)++] = of_ctx->of_config.motion.max_ramp_distance;
    return true;
}

bool ir_threshold_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    uint16_t lower = (uint16_t)buf[0] << 8 | (uint16_t)buf[1];
    uint16_t upper = (uint16_t)buf[2] << 8 | (uint16_t)buf[3];
    if (of_ctx->of_config.ir_threshold.lower == lower && of_ctx->of_config.ir_threshold.upper == upper) {
        return true; /* Already Set. */
    }
    if (lower > upper) {
        return false;
    }
    of_ctx->of_config.ir_threshold.lower = lower;
    of_ctx->of_config.ir_threshold.upper = upper;
    of_ctx->store_config                 = true;
    return true;
}

bool ir_threshold_property_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size          = 0;
    buf[(*size)++] = of_ctx->of_config.ir_threshold.lower >> 8;
    buf[(*size)++] = of_ctx->of_config.ir_threshold.lower;
    buf[(*size)++] = of_ctx->of_config.ir_threshold.upper >> 8;
    buf[(*size)++] = of_ctx->of_config.ir_threshold.upper;
    return true;
}

bool backspin_delay_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    if (*size != SYMBOL_CNT) {
        return false;
    }

    if (memcmp(of_ctx->of_config.backspin_delay_ticks, buf, *size)) {
        memcpy(of_ctx->of_config.backspin_delay_ticks, buf, *size);
        of_ctx->store_config = true;
    }

    return true;
}

bool backspin_delay_property_get(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    *size = SYMBOL_CNT;
    memcpy(buf, of_ctx->of_config.backspin_delay_ticks, *size);
    return true;
}

bool led_property_set(void *userdata, uint16_t node_idx, uint8_t *buf, size_t *size)
{
    of_hal_led_set(buf[0] & 1);
    return true;
}

void property_handlers_init(of_ctx_t *ctx)
{
    of_ctx = ctx;

    mdl_prop_list[OF_MDL_PROP_FIRMWARE_VERSION].handler.set = NULL;
    mdl_prop_list[OF_MDL_PROP_FIRMWARE_VERSION].handler.get = property_firmware_get;

    mdl_prop_list[OF_MDL_PROP_FIRMWARE_UPDATE].handler.set = property_firmware_set;
    mdl_prop_list[OF_MDL_PROP_FIRMWARE_UPDATE].handler.get = NULL;

    mdl_prop_list[OF_MDL_PROP_COMMAND].handler.set = property_command_set;
    mdl_prop_list[OF_MDL_PROP_COMMAND].handler.get = NULL;

    mdl_prop_list[OF_MDL_PROP_MODULE_INFO].handler.set = NULL;
    mdl_prop_list[OF_MDL_PROP_MODULE_INFO].handler.get = property_module_info_get;

    mdl_prop_list[OF_MDL_PROP_OFFSET].handler.get = property_offset_get;
    mdl_prop_list[OF_MDL_PROP_OFFSET].handler.set = property_offset_set;

    mdl_prop_list[OF_MDL_PROP_CHARACTER_SET].handler.set = property_character_set_set;
    mdl_prop_list[OF_MDL_PROP_CHARACTER_SET].handler.get = property_character_set_get;

    mdl_prop_list[OF_MDL_PROP_CHARACTER].handler.set = property_character_set;
    mdl_prop_list[OF_MDL_PROP_CHARACTER].handler.get = property_character_get;

    mdl_prop_list[OF_MDL_PROP_MINIMUM_ROTATION].handler.set = minimum_rotation_property_set;
    mdl_prop_list[OF_MDL_PROP_MINIMUM_ROTATION].handler.get = minimum_rotation_property_get;

    mdl_prop_list[OF_MDL_PROP_COLOR].handler.set = color_property_set;
    mdl_prop_list[OF_MDL_PROP_COLOR].handler.get = color_property_get;

    mdl_prop_list[OF_MDL_PROP_MOTION].handler.set = motion_property_set;
    mdl_prop_list[OF_MDL_PROP_MOTION].handler.get = motion_property_get;

    mdl_prop_list[OF_MDL_PROP_IR_THRESHOLD].handler.set = ir_threshold_property_set;
    mdl_prop_list[OF_MDL_PROP_IR_THRESHOLD].handler.get = ir_threshold_property_get;

    mdl_prop_list[OF_MDL_PROP_BACKSPIN_DELAY].handler.set = backspin_delay_property_set;
    mdl_prop_list[OF_MDL_PROP_BACKSPIN_DELAY].handler.get = backspin_delay_property_get;

    mdl_prop_list[OF_MDL_PROP_INDICATOR].handler.set = led_property_set;
    mdl_prop_list[OF_MDL_PROP_INDICATOR].handler.get = NULL;
}

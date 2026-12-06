#include "openflap.h"
#include "rtt_utils.h"

#include <stdio.h>

#define MOTOR_IDLE_TIMEOUT_MS (500)
#define COMMS_IDLE_TIMEOUT_MS (75)

/** The motor will reverse direction for this duration after reaching the desired flap. */
#define MOTOR_BACKSPIN_DURATION_TICKS (25)
/** The motor will revers direction with this pwm value after reaching the desired flap. */
#define MOTOR_BACKSPIN_PWM (350)
/** The motor will use this pwm value while extending its rotation. */
#define MOTOR_EXTENSION_PWM (200)

typedef struct {
    uint8_t increment_pattern;
    uint8_t decrement_pattern;
} encoder_position_comparison_t;

/* Debug IO scope struct */
typedef struct {
    uint32_t setpoint;
    uint32_t actual;
    int32_t p;
    int32_t i;
    int32_t d;
    int32_t pid_out;
    int32_t feed_forward;
    int32_t cl_out;
    int32_t decay;
    // uint32_t pwm;
    // uint32_t avg_speed;
} rtt_scope_t;

//----------------------------------------------------------------------------------------------------------------------

void of_encoder_values_update(of_ctx_t *ctx)
{
    /* Get the new values from the adc. */
    of_hal_encoder_values_get(ctx->encoder.analog);

    /* Digitize the analog values. */
    for (uint8_t i = 0; i < ENCODER_CHANNEL_COUNT; i++) {
        if (ctx->encoder.analog[i] < ctx->of_config.ir_threshold.lower) {
            ctx->encoder.digital[i] = true;
        } else if (ctx->encoder.analog[i] > ctx->of_config.ir_threshold.upper) {
            ctx->encoder.digital[i] = false;
        }
    }
}

//----------------------------------------------------------------------------------------------------------------------

void of_encoder_position_update(of_ctx_t *ctx)
{
    static const uint8_t QEM[16] = {0, -1, 1, 2, 1, 0, 2, -1, -1, 2, 0, 1, 2, 1, -1, 0};

    /* Prevent decrementing the flap position, instead wind up the backspin prevention counter. */
    static int8_t backspin_prevention = -SYMBOL_CNT;
    /* Prevent jumping back from 1 to zero. */
    static bool zero_lockout = false;
    static bool zero_prev    = false;
    /* Encoder increment/decrement is determined based on the old and new pattern. */
    static uint8_t old_pattern = 0x00;

    /* Digitize the ADC signals using the configured IR thresholds. */
    uint8_t new_pattern = (ctx->encoder.digital[ENC_CH_A] << 0) | (ctx->encoder.digital[ENC_CH_B] << 1);

    int8_t qem = QEM[(old_pattern << 2) | new_pattern];

    /* Update the old_pattern. */
    old_pattern = new_pattern;

    if (qem == 2) {
        printf("Invalid QEM value: %d\n", qem);
        return;
    }

    if (qem == 1 && backspin_prevention >= 0) {
        ctx->encoder_pulse_count++;
    }

    /* Check if we have a zero or full pattern. */
    if (ctx->encoder.digital[ENC_CH_Z] == false && zero_prev == true && !zero_lockout) {
        encoder_zero(ctx);
        backspin_prevention = 0;
        zero_lockout        = true;
    } else if (backspin_prevention < 0 || qem != 1) {
        backspin_prevention += qem; /* Only increment the flap position once the backspin prevention reaches 0. */
    } else {
        encoder_increment(ctx);
        if (ctx->flap_position > 5) { /* Make sure we are well past 1 so wid dont flipper between 1 and 0. */
            zero_lockout = false;
        }
    }
    zero_prev = ctx->encoder.digital[ENC_CH_Z];
}

//----------------------------------------------------------------------------------------------------------------------

void distance_update(of_ctx_t *ctx)
{
    int16_t distance = flapIndex_wrap_calc((int16_t)(ctx->flap_setpoint) - ctx->flap_position);
    /* Check if a short rotation needs to be extended. */
    if (ctx->extend_revolution) {
        if (distance < ctx->of_config.minimum_rotation) {
            distance += ENCODER_PULSES_PER_REVOLUTION;
        } else {
            ctx->extend_revolution = false;
        }
    }
    ctx->flap_distance = distance;
}

//----------------------------------------------------------------------------------------------------------------------

void motor_state_update(of_ctx_t *ctx)
{
    if (of_hal_motor_is_running()) {
        ctx->motor_active_timeout_tick = of_hal_tick_count_get() + MOTOR_IDLE_TIMEOUT_MS;
        if (!ctx->motor_active) {
            ctx->motor_active = true;
            of_hal_ir_timer_idle_set(false);
            printf("Motor Active\n");
        }
    } else if (ctx->motor_active && of_hal_tick_count_get() > ctx->motor_active_timeout_tick) {
        ctx->motor_active = false;
        of_hal_ir_timer_idle_set(true);
        printf("Motor Idle\n");
    }
}

//----------------------------------------------------------------------------------------------------------------------

void comms_state_update(of_ctx_t *ctx)
{
    if (mdl_node_is_busy(&ctx->mdl_node_ctx)) {
        ctx->comms_active_timeout_tick = of_hal_tick_count_get() + COMMS_IDLE_TIMEOUT_MS;
        if (!ctx->comms_active) {
            ctx->comms_active = true;
            printf("Comms Active\n");
        }
    } else if (ctx->comms_active && of_hal_tick_count_get() > ctx->comms_active_timeout_tick) {
        ctx->comms_active = false;
        printf("Comms Idle\n");
    }
}

//----------------------------------------------------------------------------------------------------------------------

void encoder_increment(of_ctx_t *ctx)
{
    ctx->flap_position = flapIndex_wrap_calc(ctx->flap_position + 1);
    distance_update(ctx);
}

//----------------------------------------------------------------------------------------------------------------------

void encoder_zero(of_ctx_t *ctx)
{
    ctx->flap_position = ctx->of_config.encoder_offset;
    distance_update(ctx);
}

//----------------------------------------------------------------------------------------------------------------------

void motor_control_loop(of_ctx_t *ctx, uint32_t cl_tick)
{
    int32_t pid_output         = 0; /* Motor speed value as calculated by the PID. */
    int32_t feed_forward_speed = 0; /* Motor speed value from feed-forward control. */
    int32_t cl_speed           = 0; /* Motor speed value as calculated by the control loop. */

    /* Compute the PID and feed forward. */
    if (ctx->encoder_rps_x100_setpoint == 0) {
        ctx->pid_ctx.integral = 0;
    }

    int32_t decay_setpoint =
        (ctx->encoder_rps_x100_setpoint == 0)
            ? 1000
            : interpolation_linear_compute(&ctx->sd_interpolation_ctx, ctx->encoder_rps_x100_setpoint);

    pid_output = pid_compute(&ctx->pid_ctx, ctx->encoder_rps_x100_setpoint - ctx->encoder_rps_x100_actual, 1000);
    feed_forward_speed =
        interpolation_bilinear_compute(&ctx->sdp_interpolation_ctx, ctx->encoder_rps_x100_setpoint, decay_setpoint);

    cl_speed = feed_forward_speed;

    if (pid_output < 0) {
        decay_setpoint -= 4 * pid_output; /* If pid output is negative, we need to increase the decay. */
    } else {
        cl_speed += pid_output; /* If pid output is positive, we need to increase the speed. */
    }

    /* Set motor direction and speed. */
    /* Skip if we are in manual control mode. */
    if (ctx->motor_control_override == false) {
        if (ctx->flap_distance == 0 && ctx->flap_distance_prev != 0) {
            ctx->motor_backspin_duration_tick = MOTOR_BACKSPIN_DURATION_TICKS;
            ctx->motor_backspin_delay_tick =
                ctx->of_config.backspin_delay_ticks[(ctx->flap_setpoint / ENCODER_PULSES_PER_SYMBOL) % SYMBOL_CNT];
        }
        if (ctx->motor_backspin_delay_tick) {
            ctx->motor_backspin_delay_tick--;
            cl_speed       = MOTOR_EXTENSION_PWM;
            decay_setpoint = 1000;
        } else if (ctx->motor_backspin_duration_tick) {
            ctx->motor_backspin_duration_tick--;
            cl_speed       = -MOTOR_BACKSPIN_PWM;
            decay_setpoint = 1000;
        } else if (ctx->flap_distance == 0) {
            cl_speed       = 0;
            decay_setpoint = 0;
        }
        ctx->flap_distance_prev = ctx->flap_distance;
        of_hal_motor_control(cl_speed, decay_setpoint);
    }

    // if (cl_tick % 10 == 1) {
    // rtt_scope_t rtt_scope = {
    //     .setpoint     = ctx->encoder_rps_x100_setpoint,
    //     .actual       = ctx->encoder_rps_x100_actual,
    //     .p            = ctx->pid_ctx.p_error,
    //     .i            = ctx->pid_ctx.i_error,
    //     .d            = ctx->pid_ctx.d_error,
    //     .pid_out      = pid_output,
    //     .feed_forward = feed_forward_speed,
    //     .cl_out       = cl_speed,
    //     .decay        = decay_setpoint,
    // };
    // rtt_scope_push(&rtt_scope, sizeof(rtt_scope));
    // }
}

//----------------------------------------------------------------------------------------------------------------------

void of_encoder_speed_calc(of_ctx_t *ctx, uint32_t sens_tick)
{
    uint8_t pulse_delta = ctx->encoder_pulse_count - ctx->encoder_pulse_count_prev;
    uint32_t tick_delta = sens_tick - ctx->encoder_pulse_tick_prev;

    /* Homing can move flap_position backwards without any corresponding wheel motion. */
    if (pulse_delta != 0 && tick_delta != 0) {
        /* Divide in this order to avoid overflowing after a long idle or needing 64-bit arithmetic. */
        int32_t speed                 = (100000U * pulse_delta / ENCODER_PULSES_PER_REVOLUTION) / tick_delta;
        ctx->encoder_rps_x100_actual  = (ctx->encoder_rps_x100_actual * 7 + speed) / 8;
        ctx->encoder_pulse_tick_prev  = sens_tick;
        ctx->encoder_pulse_count_prev = ctx->encoder_pulse_count;
    } else if (tick_delta >= 200) {
        /* If no forward pulse for a while, reset the average speed. */
        ctx->encoder_rps_x100_actual = 0;
    }
}

//----------------------------------------------------------------------------------------------------------------------

void of_speed_setpoint_set_from_distance(of_ctx_t *ctx)
{
    /* Don't update setpoint if we are in manual override. */
    if (ctx->debug_flags.rps_x100_setpoint_override) {
        return;
    }

    /* Determine the speed setpoint */
    ctx->encoder_rps_x100_setpoint = interpolation_linear_compute(&ctx->ds_interpolation_ctx, ctx->flap_distance);
    if (ctx->flap_distance < ENCODER_PULSES_PER_SYMBOL) {
        ctx->encoder_rps_x100_setpoint = 0;
    }
}

/**
 * @file   telemetry.h
 * @brief  History of the control loop for the web page graphs.
 *
 * The control loop calls telemetry_push() once per period (5 ms). The last
 * TELEMETRY_BUFFER_SIZE samples (10.24 s) are kept in a ring buffer, the
 * HTTP server reads them with telemetry_read().
 *
 * Every sample gets a sequence number (seq). The first pushed sample has
 * seq 1, every next one seq + 1, so the time of a sample is
 * seq * TELEMETRY_SAMPLE_PERIOD_MS.
 *
 * Telemetry never blocks the caller of telemetry_push() and the oldest
 * sample is silently overwritten when the buffer is full.
 */

#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "tx_api.h"

/* Period of the control loop, one sample per period. */
#define TELEMETRY_SAMPLE_PERIOD_MS    5U

/* Number of kept samples, must be a power of two (2048 * 5 ms = 10.24 s). */
#define TELEMETRY_BUFFER_SIZE         2048U

/**
 * One sample in physical units. It is also the wire format of /data,
 * so it must stay three 32-bit integers.
 */
typedef struct
{
    INT actual_deg;      /* actual motor position, whole degrees */
    INT requested_deg;   /* requested position from the reference motor, whole degrees */
    INT pwm_permille;    /* PWM duty cycle, -1000..+1000 = -100.0..+100.0 % */
} telemetry_sample_t;

/**
 * @brief  Stores one sample of the control loop.
 *
 * Call it once per control loop period. It never blocks and takes a few
 * hundred nanoseconds.
 *
 * @param[in] actual_deg     Actual motor position in whole degrees.
 * @param[in] requested_deg  Requested position in whole degrees.
 * @param[in] pwm_raw        PWM as passed to motor_driver_output(),
 *                           -MOTOR_PWM_MAX..+MOTOR_PWM_MAX; stored in permille.
 */
VOID telemetry_push(INT actual_deg, INT requested_deg, INT pwm_raw);

/**
 * @brief  Copies the samples newer than since into out.
 *
 * When since is not within the kept samples (the board restarted, the
 * client paused for longer than the buffer, or since is 0), the whole
 * buffer is returned. The caller detects it by *first_seq != since + 1.
 *
 * Interrupts are disabled while copying, up to ~24 KB for the whole buffer.
 *
 * @param[in]  since      seq of the last sample the caller already has, 0 for none.
 * @param[out] out        Destination, must hold TELEMETRY_BUFFER_SIZE samples.
 * @param[out] first_seq  seq of out[0]; the next samples follow without gaps.
 *
 * @return  Number of samples copied to out, 0 when there is nothing new.
 */
UINT telemetry_read(ULONG since, telemetry_sample_t *out, ULONG *first_seq);

#endif /* TELEMETRY_H */

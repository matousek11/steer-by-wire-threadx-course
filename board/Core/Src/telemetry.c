#include "telemetry.h"
#include "motor_driver.h"
#include <string.h>

#define TELEMETRY_INDEX_MASK    (TELEMETRY_BUFFER_SIZE - 1U)

#if (TELEMETRY_BUFFER_SIZE & TELEMETRY_INDEX_MASK) != 0
#error "TELEMETRY_BUFFER_SIZE must be a power of two"
#endif

/* Sample with seq s is stored at index s & TELEMETRY_INDEX_MASK. */
static telemetry_sample_t telemetry_buffer[TELEMETRY_BUFFER_SIZE];

/* seq of the newest stored sample, 0 = nothing stored yet. */
static ULONG telemetry_latest_seq = 0;

VOID telemetry_push(INT actual_deg, INT requested_deg, INT pwm_raw)
{
    TX_INTERRUPT_SAVE_AREA
    telemetry_sample_t sample;
    ULONG seq;

    sample.actual_deg    = actual_deg;
    sample.requested_deg = requested_deg;
    sample.pwm_permille  = pwm_raw * 1000 / MOTOR_PWM_MAX;

    TX_DISABLE
    seq = telemetry_latest_seq + 1U;
    telemetry_buffer[seq & TELEMETRY_INDEX_MASK] = sample; // Infinite linked list like structure
    telemetry_latest_seq = seq;
    TX_RESTORE
}

UINT telemetry_read(ULONG since, telemetry_sample_t *out, ULONG *first_seq)
{
    TX_INTERRUPT_SAVE_AREA
    ULONG latest;
    ULONG oldest;
    ULONG first;
    UINT  count;
    UINT  start;
    UINT  until_end;

    TX_DISABLE

    latest = telemetry_latest_seq;
    oldest = (latest >= TELEMETRY_BUFFER_SIZE) ? (latest - TELEMETRY_BUFFER_SIZE + 1U) : 1U;

    /* since must be a sample we still keep (or the one just before the oldest). */
    first = ((since >= oldest - 1U) && (since <= latest)) ? (since + 1U) : oldest;
    count = (UINT) (latest + 1U - first);

    /* The requested samples may wrap over the end of the ring buffer. */
    start     = (UINT) (first & TELEMETRY_INDEX_MASK);
    until_end = TELEMETRY_BUFFER_SIZE - start;

    if (count <= until_end)
    {
        memcpy(out, &telemetry_buffer[start], count * sizeof(telemetry_sample_t));
    }
    else
    {
        memcpy(out, &telemetry_buffer[start], until_end * sizeof(telemetry_sample_t));
        memcpy(&out[until_end], &telemetry_buffer[0], (count - until_end) * sizeof(telemetry_sample_t));
    }

    TX_RESTORE

    *first_seq = first;
    return count;
}

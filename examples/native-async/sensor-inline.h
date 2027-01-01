#ifndef ASYNC_EXAMPLE_SENSOR_INLINE_H
#define ASYNC_EXAMPLE_SENSOR_INLINE_H

#ifdef __cplusplus
extern "C" {
#endif

// Puts a sensor written in C in its service slot, where any language reaches it. Returns 0 on success.
int set_inline_sensor(void);

// Starts a calibration from C through the sensor service with the caller's own ticket. Returns 0 on success.
int start_c_calibration(void);

// Takes the result of the calibration start_c_calibration started and checks it. Returns 0 on success.
int take_c_calibration(void);

#ifdef __cplusplus
}
#endif

#endif

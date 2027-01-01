// Implements the static operation of Units in C.

#include <weather/units.h>

polyglue_status weather_units_millimeters_implementation(int32_t centimeters, polyglue_reply* reply, polyglue_error_details** details) {
    const int32_t millimeters = centimeters * 10;
    return polyglue_submit(reply, &millimeters, sizeof(millimeters), details);
}

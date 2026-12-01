#include "plugin.h"

// The second library retains a provider through the core it is linked with, which accepts only tickets that core issued.
polyglue_status second_retain(polyglue_token owner, polyglue_token* copy) {
    return polyglue_provider_retain(owner, copy);
}

polyglue_status second_release(polyglue_token copy) {
    return polyglue_provider_release(copy);
}

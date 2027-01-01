#include "pairs-entry.h"

#include <exception>
#include <iostream>

#include "pairs-run.hpp"

int pairs_run(const char* output) {
    try {
        conformance::pairs::PairsRun::verify();
        conformance::pairs::Roster::save(output);
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\n";
        return 1;
    }

    return 0;
}

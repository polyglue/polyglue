#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <optional>
#include <preferences/ProfileAvailability.hpp>
#include <preferences/ProfileSettings.hpp>
#include <string>

int main() {
    using preferences::ProfileSettings;

    const ProfileSettings defaults{.accountId = 7};
    const ProfileSettings absent{.biography = std::nullopt, .accountId = 8};
    const ProfileSettings empty{.biography = std::string{}, .accountId = 9};
    const std::string greeting("New user\x00\xf0\x9f\x92\xa1", 13);

    const bool correct = defaults.biography == greeting && defaults.accountId == 7 &&
                         defaults.retryCount == std::numeric_limits<std::int64_t>::min() && !defaults.disabled &&
                         std::signbit(defaults.scale) && defaults.availability == preferences::ProfileAvailability::Ready &&
                         !defaults.attachment && defaults.maximum == std::numeric_limits<std::uint64_t>::max() &&
                         defaults.revision == std::numeric_limits<std::int64_t>::min() &&
                         !absent.biography && absent.accountId == 8 && empty.biography == std::string{};
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
}

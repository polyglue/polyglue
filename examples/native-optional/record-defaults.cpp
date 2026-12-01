#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string>
#include <type_traits>

#include "polyglue-native.hpp"

int main() {
    using preferences::ProfileSettings;
    static_assert(!std::is_default_constructible_v<ProfileSettings>);

    const ProfileSettings defaults{7};
    const ProfileSettings absent{8, std::nullopt};
    const ProfileSettings empty{9, std::string{}};
    using Conversion = preferences::detail::Conversion<polyglue_preferences_value_profile_settings>;
    const auto decoded = Conversion::fromNative(Conversion::toNative(absent));
    const std::string greeting("New user\x00\xf0\x9f\x92\xa1", 13);

    const bool correct = defaults.biography == greeting && defaults.accountId == 7 &&
                         defaults.retryCount == std::numeric_limits<int64_t>::min() && !defaults.disabled &&
                         std::signbit(defaults.scale) && defaults.mode == preferences::ProfileMode::Ready &&
                         !defaults.attachment && !decoded.biography && decoded.accountId == 8 &&
                         empty.biography == std::string{};
    return correct ? EXIT_SUCCESS : EXIT_FAILURE;
}

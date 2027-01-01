#include <cstddef>
#include <cstdint>
#include <polyglue/jni/text.hpp>

namespace polyglue::jni {

std::string Text::read(Environment& env, jstring text) {
    Environment::require(text);
    const auto length = env->GetStringLength(text);
    std::u16string units(static_cast<std::size_t>(length), u'\0');
    env->GetStringRegion(text, 0, length, reinterpret_cast<jchar*>(units.data()));
    env.check();

    std::string result;
    result.reserve(units.size());

    for (std::size_t index = 0; index < units.size(); ++index) {
        std::uint32_t code = units[index];

        if (code >= 0xD800 && code < 0xE000) {
            const std::uint32_t next = index + 1 < units.size() ? units[index + 1] : 0;

            if (code >= 0xDC00 || next < 0xDC00 || next >= 0xE000) {
                Environment::refuse("The text holds half of a surrogate pair");
            }

            code = 0x10000 + ((code - 0xD800) << 10) + (next - 0xDC00);
            ++index;
        }

        if (code < 0x80) {
            result.push_back(static_cast<char>(code));
        } else if (code < 0x800) {
            result.push_back(static_cast<char>(0xC0 | (code >> 6)));
            result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else if (code < 0x10000) {
            result.push_back(static_cast<char>(0xE0 | (code >> 12)));
            result.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        } else {
            result.push_back(static_cast<char>(0xF0 | (code >> 18)));
            result.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
            result.push_back(static_cast<char>(0x80 | (code & 0x3F)));
        }
    }

    env.limits.bytes(result.size());
    return result;
}

Local<jstring> Text::write(const Environment& env, std::string_view text) {
    std::u16string units;
    units.reserve(text.size());

    for (std::size_t index = 0; index < text.size();) {
        const auto lead = static_cast<std::uint8_t>(text[index]);
        const std::size_t size = lead < 0x80 ? 1 : lead < 0xE0 ? 2
                                               : lead < 0xF0   ? 3
                                                               : 4;
        std::uint32_t code = size == 1 ? lead : lead & (0xFFu >> (size + 1));

        for (std::size_t offset = 1; offset < size; ++offset) {
            code = (code << 6) | (static_cast<std::uint8_t>(text[index + offset]) & 0x3Fu);
        }

        if (code >= 0x10000) {
            units.push_back(static_cast<char16_t>(0xD800 + ((code - 0x10000) >> 10)));
            units.push_back(static_cast<char16_t>(0xDC00 + ((code - 0x10000) & 0x3FF)));
        } else {
            units.push_back(static_cast<char16_t>(code));
        }

        index += size;
    }

    return env.created(env->NewString(reinterpret_cast<const jchar*>(units.data()), static_cast<jsize>(units.size())));
}

}  // namespace polyglue::jni

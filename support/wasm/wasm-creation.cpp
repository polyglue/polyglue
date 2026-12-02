#include <emscripten.h>

#include <polyglue/wasm-creation.hpp>

// clang-format off
EM_JS(polyglue_status, polyglue_wasm_create, (std::uint32_t language, const std::uint8_t* identity, std::uint32_t identitySize, const std::uint8_t* implementation, std::uint32_t implementationSize, polyglue_error_details** details), {
    return Module["polyglueCreate"](language >>> 0, identity >>> 0, identitySize >>> 0, implementation >>> 0, implementationSize >>> 0, details >>> 0);
});
// clang-format on

namespace polyglue::wasm {

Creation::Declaration::Declaration(polyglue_service_key key, std::uint32_t language, const char* implementation) noexcept {
    polyglue_service_declare(key, language, {reinterpret_cast<const std::uint8_t*>(implementation), std::strlen(implementation)});
}

// JavaScript and Dart Web share the instance, and the generated module of each declares its creators in one place, so the bridge creates both and names the language in its errors.
polyglue_status Creation::bind() noexcept {
    const auto status = polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_JAVASCRIPT, nullptr, createJavaScript);
    return status != POLYGLUE_OK ? status : polyglue_service_bind_creator(POLYGLUE_SERVICE_LANGUAGE_DART, nullptr, createDart);
}

polyglue_status POLYGLUE_CALL Creation::createJavaScript(void*, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
    return polyglue_wasm_create(POLYGLUE_SERVICE_LANGUAGE_JAVASCRIPT, key.identity.data, static_cast<std::uint32_t>(key.identity.size), implementation.data, static_cast<std::uint32_t>(implementation.size), details);
}

polyglue_status POLYGLUE_CALL Creation::createDart(void*, polyglue_service_key key, polyglue_bytes_view implementation, polyglue_error_details** details) {
    return polyglue_wasm_create(POLYGLUE_SERVICE_LANGUAGE_DART, key.identity.data, static_cast<std::uint32_t>(key.identity.size), implementation.data, static_cast<std::uint32_t>(implementation.size), details);
}

}  // namespace polyglue::wasm

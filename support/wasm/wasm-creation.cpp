#include <emscripten.h>

#include <polyglue/wasm-creation.hpp>

// clang-format off
EM_JS(polyglue::Status, polyglue_wasm_create, (std::uint32_t language, const std::uint8_t* identity, std::uint32_t identitySize, const std::uint8_t* implementation, std::uint32_t implementationSize, polyglue::abi::ErrorDetails** details), {
    return Module["polyglueCreate"](language >>> 0, identity >>> 0, identitySize >>> 0, implementation >>> 0, implementationSize >>> 0, details >>> 0);
});
// clang-format on

namespace polyglue::wasm {

Creation::Declaration::Declaration(abi::ServiceKey key, std::uint32_t language, const char* implementation) noexcept {
    polyglue_service_declare(key, language, {reinterpret_cast<const std::uint8_t*>(implementation), std::strlen(implementation)}, nullptr);
}

// JavaScript and Dart Web share the instance, and the generated module of each declares its creators in one place, so the bridge creates both and names the language in its errors.
Status Creation::bind() noexcept {
    const auto status = static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageJavascript, nullptr, createJavaScript, nullptr));
    return status != Status::Ok ? status : static_cast<Status>(polyglue_service_bind_creator(abi::serviceLanguageDart, nullptr, createDart, nullptr));
}

abi::Status POLYGLUE_CALL Creation::createJavaScript(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
    return polyglue_wasm_create(abi::serviceLanguageJavascript, key.identity.data, static_cast<std::uint32_t>(key.identity.size), implementation.data, static_cast<std::uint32_t>(implementation.size), details);
}

abi::Status POLYGLUE_CALL Creation::createDart(void*, abi::ServiceKey key, abi::BytesView implementation, abi::ErrorDetails** details) {
    return polyglue_wasm_create(abi::serviceLanguageDart, key.identity.data, static_cast<std::uint32_t>(key.identity.size), implementation.data, static_cast<std::uint32_t>(implementation.size), details);
}

}  // namespace polyglue::wasm

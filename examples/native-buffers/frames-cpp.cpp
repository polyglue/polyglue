#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <span>
#include <utility>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

class Processor final : public imaging::Processor {
   public:
    uint32_t checksum(std::span<const std::uint8_t> data) override {
        uint32_t sum = 0;

        for (const auto byte : data) {
            sum += byte;
        }

        return sum;
    }

    void invert(std::span<std::uint8_t> data) override {
        for (auto& byte : data) {
            byte = static_cast<std::uint8_t>(~byte);
        }
    }

    void keep(polyglue::DataRef data) override { kept_ = std::move(data); }
    polyglue::DataRef kept() override { return kept_; }
    imaging::Frame frame(int32_t width, polyglue::DataRef pixels) override { return {width, std::move(pixels)}; }
    uint64_t area(imaging::Frame frame) override { return frame.pixels.size() / static_cast<uint64_t>(frame.width); }

   private:
    polyglue::DataRef kept_;
};

uint64_t copies() {
    uint64_t count = 0;
    pg_data_copy_count(&count, nullptr);
    return count;
}

}  // namespace

// Buffers cross the C ABI as borrowed views or shared references, and only the explicit copy copies bytes.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::unique_ptr<imaging::Processor>(std::make_unique<Processor>());
    CHECK(imaging::Processor::bind(context, implementation, &owner) == PG_OK);

    {
        const auto processor = imaging::Processor::connect(owner);
        std::vector<std::uint8_t> pixels{1, 2, 3, 4, 5, 6};
        CHECK(processor->checksum(pixels) == 21);
        processor->invert(pixels);
        CHECK(pixels[0] == 254 && pixels[5] == 249);

        const auto before = copies();
        auto data = polyglue::DataRef::copy(context, pixels);
        CHECK(copies() == before + 1);
        processor->keep(data.slice(0, 4));
        const auto kept = processor->kept();
        CHECK(kept.size() == 4 && kept.bytes() == std::vector<std::uint8_t>({254, 253, 252, 251}));

        const auto frame = processor->frame(2, data);
        CHECK(frame.width == 2 && frame.pixels.size() == 6);
        CHECK(processor->area(frame) == 3);
        CHECK(copies() == before + 1);

        auto writable = polyglue::DataRef::allocate(context, 3);
        writable.write([](std::span<std::uint8_t> bytes) { bytes[1] = 9; });
        auto shared = writable;

        try {
            writable.write([](std::span<std::uint8_t>) {});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_STATE);
        }

        CHECK(shared.bytes() == std::vector<std::uint8_t>({0, 9, 0}));

        try {
            processor->keep(polyglue::DataRef());
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_ARGUMENT);
        }
    }

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("Buffers passed");
}

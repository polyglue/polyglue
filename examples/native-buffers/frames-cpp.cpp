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

namespace imaging::check {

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

    void keep(polyglue::DataRef data) override { storedKept = std::move(data); }
    polyglue::DataRef kept() override { return storedKept; }
    imaging::Frame frame(int32_t width, polyglue::DataRef pixels) override { return {width, std::move(pixels)}; }
    uint64_t area(imaging::Frame frame) override { return frame.pixels.size() / static_cast<uint64_t>(frame.width); }

   private:
    polyglue::DataRef storedKept;
};

class DataCopies {
   public:
    static uint64_t count() {
        uint64_t count = 0;
        polyglue_data_copy_count(&count, nullptr);
        return count;
    }
};

}  // namespace imaging::check

using imaging::check::DataCopies;
using imaging::check::Processor;

// Buffers cross the C ABI as borrowed views or shared references, and only the explicit copy copies bytes.
int main() {
    polyglue_token context{};
    polyglue_token owner{};
    CHECK(polyglue_context_open(&context) == POLYGLUE_OK);
    auto implementation = std::unique_ptr<imaging::Processor>(std::make_unique<Processor>());
    CHECK(imaging::Processor::bind(context, implementation, &owner) == POLYGLUE_OK);

    {
        const auto processor = imaging::Processor::connect(owner);
        std::vector<std::uint8_t> pixels{1, 2, 3, 4, 5, 6};
        CHECK(processor->checksum(pixels) == 21);
        processor->invert(pixels);
        CHECK(pixels[0] == 254 && pixels[5] == 249);

        const auto before = DataCopies::count();
        auto data = polyglue::DataRef::copy(context, pixels);
        CHECK(DataCopies::count() == before + 1);
        processor->keep(data.slice(0, 4));
        const auto kept = processor->kept();
        CHECK(kept.size() == 4 && kept.bytes() == std::vector<std::uint8_t>({254, 253, 252, 251}));

        const auto frame = processor->frame(2, data);
        CHECK(frame.width == 2 && frame.pixels.size() == 6);
        CHECK(processor->area(frame) == 3);
        CHECK(DataCopies::count() == before + 1);

        auto writable = polyglue::DataRef::allocate(context, 3);
        writable.write([](std::span<std::uint8_t> bytes) { bytes[1] = 9; });
        auto shared = writable;

        try {
            writable.write([](std::span<std::uint8_t>) {});
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidState);
        }

        CHECK(shared.bytes() == std::vector<std::uint8_t>({0, 9, 0}));

        try {
            processor->keep(polyglue::DataRef());
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == polyglue::Status::InvalidArgument);
        }
    }

    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);
    CHECK(polyglue_context_close(context) == POLYGLUE_OK && polyglue_context_release(context) == POLYGLUE_OK);
    std::puts("Buffers passed");
}

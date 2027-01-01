#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size);

namespace polyglue::fuzz {

// Runs a fuzz target without libFuzzer: every file named on the command line, then a seeded sweep of random inputs, so a failure reproduces from its seed.
class ReplayDriver {
   public:
    static int run(int count, char** arguments) {
        std::uint64_t seed = 1;
        std::uint64_t runs = 20000;

        for (int index = 1; index < count; ++index) {
            const std::string argument = arguments[index];

            if (argument.rfind("-seed=", 0) == 0) {
                seed = std::strtoull(argument.c_str() + 6, nullptr, 10);
                continue;
            }

            if (argument.rfind("-runs=", 0) == 0) {
                runs = std::strtoull(argument.c_str() + 6, nullptr, 10);
                continue;
            }

            replay(argument);
        }

        sweep(seed, runs);
        std::printf("Replayed %llu random inputs from seed %llu\n", static_cast<unsigned long long>(runs), static_cast<unsigned long long>(seed));
        return EXIT_SUCCESS;
    }

   private:
    static void replay(const std::string& path) {
        std::ifstream file(path, std::ios::binary);

        if (!file) {
            std::fprintf(stderr, "Cannot read %s\n", path.c_str());
            std::exit(EXIT_FAILURE);
        }

        const std::vector<std::uint8_t> input{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        LLVMFuzzerTestOneInput(input.data(), input.size());
    }

    // Short inputs come often and long ones rarely, and a third of the bytes come from a small alphabet, so structured prefixes appear as often as noise.
    static void sweep(std::uint64_t seed, std::uint64_t runs) {
        std::uint64_t state = seed == 0 ? 0x9e3779b97f4a7c15ULL : seed;
        std::vector<std::uint8_t> input;

        for (std::uint64_t run = 0; run < runs; ++run) {
            const auto length = next(state) % ((next(state) % 8 == 0) ? 4096 : 64);
            input.resize(static_cast<std::size_t>(length));

            for (auto& byte : input) {
                const auto value = next(state);
                byte = value % 3 == 0 ? static_cast<std::uint8_t>("\x00\x01\x02\x03\x08\x10\x7f\x80\xbf\xc2\xe0\xed\xf0\xf4\xff-"[value % 16]) : static_cast<std::uint8_t>(value >> 8);
            }

            LLVMFuzzerTestOneInput(input.data(), input.size());
        }
    }

    static std::uint64_t next(std::uint64_t& state) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        return state;
    }
};

}  // namespace polyglue::fuzz

int main(int count, char** arguments) {
    return polyglue::fuzz::ReplayDriver::run(count, arguments);
}

#include <polyglue/bridge.h>
#include <polyglue/value.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <polyglue/bridge/record.hpp>
#include <polyglue/c/convert.hpp>
#include <polyglue/c/value-type.hpp>
#include <polyglue/limits.hpp>
#include <utility>
#include <vector>

namespace polyglue::test {

// A record that lists itself, in C++ and in C, written as the generator writes it.
struct Branch {
    std::int32_t leaves;
    std::vector<Branch> children;
};

struct BranchView {
    std::int32_t leaves;
    polyglue::abi::List children;
};

}  // namespace polyglue::test

template <>
struct polyglue::bridge::Record<polyglue::test::Branch> : Members<&polyglue::test::Branch::leaves, &polyglue::test::Branch::children> {};

template <>
struct polyglue::c::Convert<polyglue::test::Branch> : ConvertRecord<polyglue::test::Branch, polyglue::test::BranchView, &polyglue::test::BranchView::leaves, &polyglue::test::BranchView::children> {};

namespace polyglue::test {

// A value nested up to the limit crosses both ways, and a deeper one, such as a list that holds itself, fails before the stack ends.
class NestedValuesTest {
   public:
    static void run() {
        check(cross(detail::Limits::maximumDepth) == Status::Ok, __LINE__);
        check(cross(detail::Limits::maximumDepth + 1) == Status::ResourceExhausted, __LINE__);

        BranchView cyclic{};
        cyclic.children = {&cyclic, 1};
        abi::Payload value{};
        check(Type::read(&cyclic, &value, nullptr) == Status::ResourceExhausted && value.data == nullptr, __LINE__);

        auto deep = nested(detail::Limits::maximumDepth + 1);
        BranchView view{};
        abi::Payload memory{};
        check(Type::write(&deep, &view, &memory, nullptr) == Status::ResourceExhausted && memory.data == nullptr, __LINE__);
    }

   private:
    using Type = c::ValueType<Branch>;

    static void check(bool condition, int line) {
        if (!condition) {
            std::fprintf(stderr, "nested-values failed at line %d\n", line);
            std::abort();
        }
    }

    static Branch nested(std::size_t depth) {
        Branch branch{1, {}};

        for (std::size_t level = 1; level < depth; ++level) {
            Branch parent{1, {}};
            parent.children.push_back(std::move(branch));
            branch = std::move(parent);
        }

        return branch;
    }

    static abi::Status cross(std::size_t depth) {
        std::vector<BranchView> branches(depth);

        for (std::size_t level = 0; level + 1 < depth; ++level) {
            branches[level].children = {&branches[level + 1], 1};
        }

        abi::Payload value{};
        const auto status = Type::read(branches.data(), &value, nullptr);

        if (status != Status::Ok) {
            return status;
        }

        BranchView view{};
        abi::Payload memory{};
        const auto written = Type::write(value.data, &view, &memory, nullptr);
        value.destroy(value.data);

        if (written == Status::Ok) {
            memory.destroy(memory.data);
        }

        return written;
    }
};

}  // namespace polyglue::test

int main() {
    polyglue::test::NestedValuesTest::run();
    return 0;
}

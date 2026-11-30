#include "polyglue-native.hpp"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

namespace {

class League final : public league::League {
   public:
    league::Board echo(league::Board board) override { return board; }

    std::vector<std::vector<int32_t>> grid(int32_t size) override {
        std::vector<std::vector<int32_t>> rows(static_cast<std::size_t>(size));

        for (int32_t row = 0; row < size; ++row) {
            for (int32_t column = 0; column <= row; ++column) {
                rows[static_cast<std::size_t>(row)].push_back(row * 10 + column);
            }
        }

        return rows;
    }

    std::optional<int32_t> best(std::vector<std::optional<int32_t>> scores) override {
        std::optional<int32_t> result;

        for (const auto& score : scores) {
            if (score && (!result || *score > *result)) {
                result = score;
            }
        }

        return result;
    }

    std::vector<std::optional<std::string>> labels(bool valid) override { return {std::string("ok"), std::nullopt, valid ? std::string("fine") : std::string("\xff")}; }
};

}  // namespace

// Absent elements, inner lists and lists of record lists keep their shape in both directions.
int main() {
    pg_token context{};
    pg_token owner{};
    CHECK(pg_context_open(&context) == PG_OK);
    auto implementation = std::unique_ptr<league::League>(std::make_unique<League>());
    CHECK(league::League::bind(context, implementation, &owner) == PG_OK);

    {
        const auto client = league::League::connect(owner);
        const std::vector<std::optional<int32_t>> scores{7, std::nullopt, 9, std::nullopt};
        const league::Board board{scores, {{1, 2}, {}, {3}}, {std::string("Ana"), std::nullopt, std::string("")}, {{league::Player{"Bo"}}, {}, {league::Player{"Cy"}, league::Player{"Di"}}}, {{true, false}, {}}};
        const auto copy = client->echo(board);
        CHECK(copy.scores == scores && copy.rounds == board.rounds && copy.names == board.names);
        CHECK(copy.teams.size() == 3 && copy.teams[1].empty() && copy.teams[2][1].name == "Di");
        CHECK(copy.marks.size() == 2 && copy.marks[0].size() == 2 && copy.marks[0][0] && !copy.marks[0][1] && copy.marks[1].size() == 0);

        const auto grid = client->grid(3);
        CHECK(grid.size() == 3 && grid[0] == (std::vector<int32_t>{0}) && grid[2] == (std::vector<int32_t>{20, 21, 22}));
        CHECK(client->grid(0).empty());
        CHECK(client->best(scores) == 9 && !client->best({std::nullopt}) && !client->best({}));
        CHECK(client->labels(true).size() == 3 && client->labels(true)[2] == "fine");

        // A failed element after a converted one releases the converted owners, so the context still drains.
        try {
            (void)client->labels(false);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() != PG_OK);
        }

        league::Board invalid{{}, {}, {std::string("ok"), std::string("\xff")}, {}, {}};

        try {
            (void)client->echo(invalid);
            CHECK(false);
        } catch (const polyglue::RuntimeError& error) {
            CHECK(error.status() == PG_INVALID_ARGUMENT);
        }
    }

    CHECK(pg_provider_release(owner) == PG_OK);
    CHECK(pg_context_close(context) == PG_OK && pg_context_release(context) == PG_OK);
    std::puts("C++ nested collections passed");
}

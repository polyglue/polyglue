#ifndef POLYGLUE_EXAMPLE_CPP_STUDIO_HPP
#define POLYGLUE_EXAMPLE_CPP_STUDIO_HPP

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <studio/Agenda.hpp>
#include <studio/Brush.hpp>
#include <studio/Caddy.hpp>
#include <studio/Event.hpp>
#include <studio/Grip.hpp>
#include <studio/Kit.hpp>
#include <studio/Packer.hpp>
#include <studio/Painter.hpp>
#include <studio/Shape.hpp>
#include <studio/Sorter.hpp>
#include <studio/Studio.hpp>
#include <studio/Tag.hpp>
#include <studio/Tip.hpp>
#include <utility>
#include <variant>
#include <vector>

#include "cpp-brush.hpp"

namespace app::studio {

// Answers the Dart studio check: it echoes and builds variants, dates, timestamps, durations and lists of records, and calls a Dart sorter with them. It counts its live instances, so the check sees when Dart releases one or the collector does.
class CppStudio final : public Studio {
   public:
    CppStudio() noexcept {
        storedLive.fetch_add(1, std::memory_order_relaxed);
    }

    CppStudio(const CppStudio&) = delete;
    CppStudio& operator=(const CppStudio&) = delete;

    ~CppStudio() override {
        storedLive.fetch_sub(1, std::memory_order_relaxed);
    }

    static int32_t live() noexcept {
        return storedLive.load(std::memory_order_relaxed);
    }

    std::vector<Tag> reverse(std::vector<Tag> tags) override {
        std::reverse(tags.begin(), tags.end());
        return tags;
    }

    // The newest id is the greatest in network byte order, so it proves the 16 bytes arrive in order.
    polyglue::Uuid newest(std::set<polyglue::Uuid> ids, polyglue::Uuid latest) override {
        ids.insert(latest);
        return *ids.rbegin();
    }

    Agenda plan(Agenda agenda) override {
        std::ranges::reverse(agenda.days);
        std::ranges::reverse(agenda.starts);
        std::ranges::reverse(agenda.lengths);
        std::ranges::reverse(agenda.ids);
        std::ranges::reverse(agenda.groups);
        std::ranges::reverse(agenda.tables);
        return agenda;
    }

    Event echo(Event event) override {
        return event;
    }

    std::string describe(Shape shape) override {
        if (const auto* circle = std::get_if<Shape::Circle>(&shape.value)) {
            return "circle " + circle->value.label;
        }

        if (const auto* label = std::get_if<Shape::Label>(&shape.value)) {
            return "label " + label->value;
        }

        if (const auto* ratio = std::get_if<Shape::Ratio>(&shape.value)) {
            return "ratio " + std::to_string(static_cast<int64_t>(ratio->value * 1000));
        }

        return "empty";
    }

    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override {
        return std::chrono::year_month_day{std::chrono::sys_days{day} + std::chrono::days{1}};
    }

    std::chrono::sys_time<std::chrono::microseconds> later(std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds by) override {
        return at + std::chrono::duration_cast<std::chrono::microseconds>(by);
    }

    // Event number index falls on day index, at microsecond index, lasts minus index nanoseconds and holds its tag in every list.
    std::vector<Event> events(int32_t count) override {
        std::vector<Event> result;

        for (int32_t index = 0; index < count; ++index) {
            const Tag tag{"tag" + std::to_string(index), index};
            const auto day = std::chrono::year_month_day{std::chrono::sys_days{std::chrono::days{index}}};
            result.push_back(Event{day, std::chrono::sys_time<std::chrono::microseconds>{std::chrono::microseconds{index}}, std::chrono::nanoseconds{-index}, Shape{Shape::Circle{tag}}, {tag, tag}, {{tag}, {}}, {tag, std::nullopt}});
        }

        return result;
    }

    std::vector<Tag> sortWith(std::shared_ptr<Sorter> sorter, std::vector<Tag> tags) override {
        return sorter->sort(std::move(tags));
    }

    Shape flipWith(std::shared_ptr<Sorter> sorter, Shape shape) override {
        const std::chrono::year_month_day leapDay{std::chrono::year{2024}, std::chrono::February, std::chrono::day{29}};
        return sorter->flip(std::move(shape), leapDay);
    }

    // A Dart caddy keeps a C++ brush and returns it three times, and each returned reference still reaches the brush.
    std::string carry(std::shared_ptr<Caddy> caddy) override {
        const auto kept = caddy->keep(std::make_shared<CppBrush>("swish"));
        const auto first = caddy->again();
        const auto second = caddy->again();
        return kept->stroke() + " " + first->stroke() + " " + second->stroke();
    }

    std::shared_ptr<Brush> brush(std::string sound) override {
        return std::make_shared<CppBrush>(std::move(sound));
    }

    // Reverses the brushes and adds a new one, and keeps the first brush in the spare slot, so lists and maps carry both lent and new references.
    Kit kit(Kit kit) override {
        std::ranges::reverse(kit.brushes);
        auto added = std::make_shared<CppBrush>("dab");
        kit.brushes.push_back(added);
        kit.slots.emplace("spare", added);
        return kit;
    }

    // Hands a Dart packer a kit of C++ brushes and joins the sounds of the brushes, tips and slots it returns.
    std::string packUp(std::shared_ptr<Packer> packer) override {
        const auto packed = packer->pack(Kit{{std::make_shared<CppBrush>("swish")}, {Tip{std::make_shared<CppBrush>("flick"), 2}}, {{"left", std::make_shared<CppBrush>("swoop")}}});
        std::string brushes;
        std::string tips;
        std::string slots;

        for (const auto& brush : packed.brushes) {
            brushes += (brushes.empty() ? "" : ",") + brush->stroke();
        }

        for (const auto& tip : packed.tips) {
            tips += (tips.empty() ? "" : ",") + tip.brush->stroke() + ":" + std::to_string(tip.size);
        }

        for (const auto& [slot, brush] : packed.slots) {
            slots += (slots.empty() ? "" : ",") + slot + ":" + brush->stroke();
        }

        const auto lined = packer->line({std::make_shared<CppBrush>("tap"), std::make_shared<CppBrush>("drag")});
        std::string sounds;

        for (const auto& brush : lined) {
            sounds += (sounds.empty() ? "" : ",") + brush->stroke();
        }

        const auto held = packer->hold(Grip{Grip::Held{std::make_shared<CppBrush>("sweep")}});
        const auto* tipped = std::get_if<Grip::Tipped>(&held.value);
        const auto grip = tipped == nullptr ? std::string() : tipped->value.brush->stroke() + ":" + std::to_string(tipped->value.size);
        return brushes + "|" + tips + "|" + slots + "|" + sounds + "|" + grip;
    }

    // Turns a held brush into a tip and a tip into its held brush, so variant cases carry references both ways.
    Grip regrip(Grip grip) override {
        if (const auto* held = std::get_if<Grip::Held>(&grip.value)) {
            return Grip{Grip::Tipped{Tip{held->value, 1}}};
        }

        if (const auto* tipped = std::get_if<Grip::Tipped>(&grip.value)) {
            return Grip{Grip::Held{tipped->value.brush}};
        }

        // A bundle spares its last brush, and a spare brush joins a C++ brush in a new bundle.
        if (const auto* bundle = std::get_if<Grip::Bundle>(&grip.value)) {
            return bundle->value.empty() ? Grip{Grip::Spare{std::nullopt}} : Grip{Grip::Spare{bundle->value.back()}};
        }

        if (const auto* spare = std::get_if<Grip::Spare>(&grip.value)) {
            auto brushes = spare->value.has_value() ? std::vector<std::shared_ptr<Brush>>{*spare->value} : std::vector<std::shared_ptr<Brush>>{};
            brushes.push_back(std::make_shared<CppBrush>("dot"));
            return Grip{Grip::Bundle{std::move(brushes)}};
        }

        // A board becomes one tier of its values, and tiers become a board keyed by position.
        if (const auto* board = std::get_if<Grip::Board>(&grip.value)) {
            std::vector<std::shared_ptr<Brush>> tier;

            for (const auto& [key, item] : board->value) {
                tier.push_back(item);
            }

            return Grip{Grip::Tiers{{std::move(tier)}}};
        }

        if (const auto* tiers = std::get_if<Grip::Tiers>(&grip.value)) {
            std::map<std::string, std::shared_ptr<Brush>> keyed;

            for (const auto& tier : tiers->value) {
                for (const auto& item : tier) {
                    keyed.emplace(std::to_string(keyed.size()), item);
                }
            }

            return Grip{Grip::Board{std::move(keyed)}};
        }

        // A blob comes back as it is, so its shared bytes cross both ways.
        if (std::holds_alternative<Grip::Blob>(grip.value)) {
            return grip;
        }

        // A picked value comes back as it is, and a failure comes back with a C++ note.
        if (const auto* pick = std::get_if<Grip::Pick>(&grip.value)) {
            if (pick->value.isSuccess()) {
                return Grip{*pick};
            }

            return Grip{Grip::Pick{polyglue::Result<std::shared_ptr<Brush>, std::string>::failure(pick->value.error() + " in C++")}};
        }

        return Grip{Grip::Held{std::make_shared<CppBrush>("dot")}};
    }

    // Calls every Dart painter in the list and then in the map, in key order.
    std::string paintAll(std::vector<std::shared_ptr<Painter>> painters, std::map<std::string, std::shared_ptr<Painter>> named) override {
        std::string strokes;

        for (const auto& painter : painters) {
            strokes += (strokes.empty() ? "" : ",") + painter->paint();
        }

        for (const auto& [name, painter] : named) {
            strokes += "," + name + ":" + painter->paint();
        }

        return strokes;
    }

    // Reverses the brushes, so a direct list result carries the references Dart lent.
    std::vector<std::shared_ptr<Brush>> line(std::vector<std::shared_ptr<Brush>> brushes) override {
        std::ranges::reverse(brushes);
        return brushes;
    }

    // Keeps every slot and adds a new brush in the top slot, so a direct map result carries both lent and new references.
    std::map<std::string, std::shared_ptr<Brush>> hang(std::map<std::string, std::shared_ptr<Brush>> slots) override {
        slots.emplace("top", std::make_shared<CppBrush>("dot"));
        return slots;
    }

   private:
    static inline std::atomic<int32_t> storedLive{0};
};

}  // namespace app::studio

#endif

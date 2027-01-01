#include <algorithm>
#include <atelier/Agenda.hpp>
#include <atelier/Aisle.hpp>
#include <atelier/Booking.hpp>
#include <atelier/Brush.hpp>
#include <atelier/Cabinet.hpp>
#include <atelier/Courier.hpp>
#include <atelier/Cupboard.hpp>
#include <atelier/Darkroom.hpp>
#include <atelier/Easel.hpp>
#include <atelier/Engraver.hpp>
#include <atelier/Gallery.hpp>
#include <atelier/Grip.hpp>
#include <atelier/Gripper.hpp>
#include <atelier/Inventory.hpp>
#include <atelier/Kettle.hpp>
#include <atelier/Kiln.hpp>
#include <atelier/LabeledCrate.hpp>
#include <atelier/Mood.hpp>
#include <atelier/Mount.hpp>
#include <atelier/Order.hpp>
#include <atelier/Palette.hpp>
#include <atelier/Pegboard.hpp>
#include <atelier/Plaque.hpp>
#include <atelier/Point.hpp>
#include <atelier/PointPage.hpp>
#include <atelier/Postman.hpp>
#include <atelier/Potter.hpp>
#include <atelier/Printer.hpp>
#include <atelier/Progress.hpp>
#include <atelier/Projector.hpp>
#include <atelier/Proof.hpp>
#include <atelier/Rail.hpp>
#include <atelier/Reservation.hpp>
#include <atelier/Retoucher.hpp>
#include <atelier/Rigger.hpp>
#include <atelier/SeatError.hpp>
#include <atelier/Shelf.hpp>
#include <atelier/Steward.hpp>
#include <atelier/Store.hpp>
#include <atelier/Studio.hpp>
#include <atelier/TeaKettle.hpp>
#include <atelier/Tint.hpp>
#include <atelier/Tool.hpp>
#include <atelier/Toolbox.hpp>
#include <chrono>
#include <framing/Hanger.hpp>
#include <framing/Mat.hpp>
#include <framing/Tally.hpp>
#include <framing/Tone.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "cpp-brush.hpp"
#include "cpp-darkroom.hpp"
#include "cpp-easel.hpp"
#include "cpp-gallery.hpp"
#include "cpp-kiln.hpp"
#include "cpp-projector.hpp"
#include "cpp-rail.hpp"
#include "cpp-ruler.hpp"
#include "cpp-store.hpp"
#include "cpp-studio.hpp"
#include "cpp-tea-kettle.hpp"

std::shared_ptr<atelier::Studio> atelier::Studio::create(std::string prefix) {
    return std::make_shared<CppStudio>(std::move(prefix));
}

std::shared_ptr<atelier::Store> atelier::Studio::store() {
    return std::make_shared<CppStore>();
}

// C++ reads whatever store the shared slot holds, a C++ or a Python implementation.
int64_t atelier::Studio::total(std::string key) {
    return polyglue::ServiceRegistry::get<Store>()->find(std::move(key)).value_or(-1);
}

// C++ reaches the Python printer before Python ever uses it, so the first call creates it.
std::string atelier::Studio::printed(std::string text) {
    return polyglue::ServiceRegistry::get<Printer>()->label(std::move(text));
}

// The engraver's class is missing, so C++ reports the message of the failed creation.
std::string atelier::Studio::engraving() {
    try {
        return polyglue::ServiceRegistry::get<Engraver>()->engrave("ring");
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}

// Joins the fields of an order, so Python proves that its default values reach C++.
std::string atelier::Studio::summarize(Order order) {
    return order.canvas + " x" + std::to_string(order.count) + (order.mood == Mood::Calm ? " calm " : " busy ") + order.note;
}

atelier::Agenda atelier::Studio::reverse(Agenda agenda) {
    std::ranges::reverse(agenda.days);
    std::ranges::reverse(agenda.starts);
    std::ranges::reverse(agenda.lengths);
    std::ranges::reverse(agenda.ids);
    std::ranges::reverse(agenda.groups);
    std::ranges::reverse(agenda.tables);
    return agenda;
}

// Moves a booking one day, one microsecond and twice as long, keeps its id and sets the reminder one hour before the start, so Python proves each kind crosses both ways.
atelier::Booking atelier::Studio::postpone(Booking booking) {
    const auto day = std::chrono::sys_days{booking.day} + std::chrono::days{1};
    booking.day = std::chrono::year_month_day{day};
    booking.start += std::chrono::microseconds{1};
    booking.length *= 2;
    booking.reminder = booking.start - std::chrono::hours{1};
    return booking;
}

// Sends the inventory through the Python printer and adds one element to every collection, so each kind crosses from Python to C++, into Python and back.
atelier::Inventory atelier::Studio::restock(Inventory inventory) {
    auto counted = polyglue::ServiceRegistry::get<Printer>()->recount(std::move(inventory));
    counted.samples.push_back(7);
    counted.switches.push_back(true);
    counted.weights.push_back(0.5F);
    counted.moods.push_back(Mood::Busy);
    counted.labels.push_back("cpp");
    counted.blobs.push_back({0, 255});
    counted.points.push_back(Point{3, -4});
    counted.marks = counted.marks.has_value() ? std::nullopt : std::optional<std::vector<int16_t>>{std::vector<int16_t>{-1}};
    counted.tags.insert("cpp");
    counted.stock["cpp"] = 1;
    counted.shelves.push_back({"top", "bottom"});
    return counted;
}

// Asks the Python printer to vet the seats, so a Result crosses from a Python implementation into C++ and on to the Python caller.
polyglue::Result<std::string, atelier::SeatError> atelier::Studio::reserve(int32_t seats) {
    return polyglue::ServiceRegistry::get<Printer>()->vet(seats);
}

// Reads a Result argument, so both branches cross from Python, including the void success.
std::string atelier::Studio::settle(polyglue::Result<void, std::string> outcome) {
    return outcome.isSuccess() ? "settled" : "failed: " + outcome.error();
}

// Turns the outcome around, appends to the history and resolves a pending result, so results inside records, lists and optionals cross both ways.
atelier::Reservation atelier::Studio::review(Reservation reservation) {
    const auto outcome = reservation.outcome;
    reservation.outcome = outcome.isSuccess() ? polyglue::Result<std::string, SeatError>::failure(SeatError::Full) : polyglue::Result<std::string, SeatError>::success("retry");
    reservation.history.push_back(polyglue::Result<int32_t, std::string>::success(static_cast<int32_t>(reservation.history.size())));
    reservation.history.push_back(polyglue::Result<int32_t, std::string>::failure("late"));
    reservation.pending = reservation.pending.has_value() ? std::nullopt : std::optional{polyglue::Result<void, SeatError>::failure(SeatError::Closed)};
    return reservation;
}

// Builds a page of points on the diagonal, so Python receives a generic record instance through its specialize name.
atelier::PointPage atelier::Studio::plot(int32_t count) {
    PointPage page{{}, count * 10};

    for (int32_t index = 0; index < count; ++index) {
        page.items.push_back(Point{index, index});
    }

    return page;
}

// Adds every coordinate and the total, so the generic record crosses from Python too.
int32_t atelier::Studio::measure(Page<Point> page) {
    int32_t sum = page.total;

    for (const auto& point : page.items) {
        sum += point.x + point.y;
    }

    return sum;
}

std::shared_ptr<atelier::Tool> atelier::Studio::ruler() {
    return std::make_shared<CppRuler>();
}

std::shared_ptr<atelier::Brush> atelier::Studio::brush() {
    return std::make_shared<CppBrush>();
}

// Moves the spare brush into the tool place, so a reference Python lends inside a record comes back to Python inside another.
atelier::Shelf atelier::Studio::stock(Shelf shelf) {
    auto label = shelf.label + ":" + shelf.tool->name();
    std::shared_ptr<Tool> tool = shelf.spare ? std::shared_ptr<Tool>(*shelf.spare) : shelf.tool;
    return Shelf{std::move(label), std::move(tool), std::nullopt};
}

std::optional<std::shared_ptr<atelier::Tool>> atelier::Studio::pick(std::optional<std::shared_ptr<Tool>> tool) {
    return tool;
}

// Returns the tools in reverse order, followed by a new ruler, so a list carries both lent and new references.
std::vector<std::shared_ptr<atelier::Tool>> atelier::Studio::rack(std::vector<std::shared_ptr<Tool>> tools) {
    std::vector<std::shared_ptr<Tool>> racked(tools.rbegin(), tools.rend());
    racked.push_back(std::make_shared<CppRuler>());
    return racked;
}

// Hands a Python toolbox a ruler and a brush and joins the names of the tools it returns.
std::string atelier::Studio::tidy(std::shared_ptr<Toolbox> box) {
    std::string names;

    for (const auto& tool : box->sort({std::make_shared<CppRuler>(), std::make_shared<CppBrush>()})) {
        names += names.empty() ? tool->name() : "," + tool->name();
    }

    return names;
}

// The tools reverse, a cabinet without spares keeps its tools as spares, and the first tool is picked, or an empty cabinet is full.
atelier::Cabinet atelier::Studio::shelve(Cabinet cabinet) {
    using Picked = polyglue::Result<std::vector<std::shared_ptr<Tool>>, SeatError>;
    auto spare = cabinet.spare.has_value() ? std::nullopt : std::optional(cabinet.tools);
    auto picked = cabinet.tools.empty() ? Picked::failure(SeatError::Full) : Picked::success({cabinet.tools.front()});
    std::ranges::reverse(cabinet.tools);
    return Cabinet{std::move(cabinet.tools), std::move(spare), std::move(picked)};
}

// Hands a Python cupboard a ruler and a brush and joins the names of the tools, spares and picked tools it returns.
std::string atelier::Studio::stack(std::shared_ptr<Cupboard> cupboard) {
    using Picked = polyglue::Result<std::vector<std::shared_ptr<Tool>>, SeatError>;
    const auto filled = cupboard->fill(Cabinet{{std::make_shared<CppRuler>(), std::make_shared<CppBrush>()}, std::nullopt, Picked::failure(SeatError::Closed)});

    if (!filled.spare.has_value() || !filled.picked.isSuccess()) {
        return "";
    }

    std::string names;

    for (const auto* tools : {&filled.tools, &filled.spare.value(), &filled.picked.value()}) {
        std::string group;

        for (const auto& tool : *tools) {
            group += group.empty() ? tool->name() : "," + tool->name();
        }

        names += names.empty() ? group : "|" + group;
    }

    return names;
}

// Reverses the shelves and adds one with a C++ ruler, so a list of records carries both lent and new references.
std::vector<atelier::Shelf> atelier::Studio::shelves(std::vector<Shelf> shelves) {
    std::ranges::reverse(shelves);
    shelves.push_back(Shelf{"cpp", std::make_shared<CppRuler>(), std::make_shared<CppBrush>()});
    return shelves;
}

// The shelves reverse, and an aisle without spares keeps its shelves as spares.
atelier::Aisle atelier::Studio::aisle(Aisle aisle) {
    auto spare = aisle.spare.has_value() ? std::nullopt : std::optional(aisle.shelves);
    std::ranges::reverse(aisle.shelves);
    return Aisle{std::move(aisle.shelves), std::move(spare)};
}

// Hands a Python steward an aisle with one C++ ruler and joins the labels and tool names of the shelves and spares it returns.
std::string atelier::Studio::tend(std::shared_ptr<Steward> steward) {
    const auto arranged = steward->arrange(Aisle{{Shelf{"top", std::make_shared<CppRuler>(), std::nullopt}}, std::nullopt});

    if (!arranged.spare.has_value()) {
        return "";
    }

    std::string names;

    for (const auto* shelves : {&arranged.shelves, &arranged.spare.value()}) {
        std::string group;

        for (const auto& shelf : *shelves) {
            const auto entry = shelf.label + ":" + shelf.tool->name() + (shelf.spare ? "+" + (*shelf.spare)->paint("dot") : "");
            group += group.empty() ? entry : "," + entry;
        }

        names += names.empty() ? group : "|" + group;
    }

    return names;
}

// Keeps every peg and hangs a C++ ruler on the spare peg, so a map carries both lent and new references.
std::map<std::string, std::shared_ptr<atelier::Tool>> atelier::Studio::pegs(std::map<std::string, std::shared_ptr<Tool>> pegs) {
    pegs.emplace("spare", std::make_shared<CppRuler>());
    return pegs;
}

// Hands a Python rigger a pegboard with one C++ ruler and joins the pegs and tool names of the board it returns.
std::string atelier::Studio::mount(std::shared_ptr<Rigger> rigger) {
    const auto hung = rigger->hang(Pegboard{{{"left", std::make_shared<CppRuler>()}}});
    std::string names;

    for (const auto& [peg, tool] : hung.pegs) {
        const auto entry = peg + ":" + tool->name();
        names += names.empty() ? entry : "," + entry;
    }

    return names;
}

atelier::Grip atelier::Studio::grip(bool held) {
    return held ? Grip{Grip::Held{std::make_shared<CppRuler>()}} : Grip{Grip::Empty{}};
}

// Shelves a held tool and holds the tool of a shelf, so variant cases carry references both ways.
atelier::Grip atelier::Studio::regrip(Grip grip) {
    if (const auto* held = std::get_if<Grip::Held>(&grip.value)) {
        return Grip{Grip::Shelved{Shelf{"cpp", held->value, std::nullopt}}};
    }

    if (const auto* shelved = std::get_if<Grip::Shelved>(&grip.value)) {
        return Grip{Grip::Held{shelved->value.tool}};
    }

    // A rack spares its last tool, and a spare tool joins a C++ ruler in a new rack.
    if (const auto* rack = std::get_if<Grip::Rack>(&grip.value)) {
        return rack->value.empty() ? Grip{Grip::Spare{std::nullopt}} : Grip{Grip::Spare{rack->value.back()}};
    }

    if (const auto* spare = std::get_if<Grip::Spare>(&grip.value)) {
        auto tools = spare->value.has_value() ? std::vector<std::shared_ptr<Tool>>{*spare->value} : std::vector<std::shared_ptr<Tool>>{};
        tools.push_back(std::make_shared<CppRuler>());
        return Grip{Grip::Rack{std::move(tools)}};
    }

    // A board becomes one tier of its values, and tiers become a board keyed by position.
    if (const auto* board = std::get_if<Grip::Board>(&grip.value)) {
        std::vector<std::shared_ptr<Tool>> tier;

        for (const auto& [key, item] : board->value) {
            tier.push_back(item);
        }

        return Grip{Grip::Tiers{{std::move(tier)}}};
    }

    if (const auto* tiers = std::get_if<Grip::Tiers>(&grip.value)) {
        std::map<std::string, std::shared_ptr<Tool>> keyed;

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

        return Grip{Grip::Pick{polyglue::Result<std::shared_ptr<Tool>, std::string>::failure(pick->value.error() + " in C++")}};
    }

    return Grip{Grip::Held{std::make_shared<CppRuler>()}};
}

// Hands a Python gripper a held C++ ruler and names the shelf and tool it returns.
std::string atelier::Studio::flipWith(std::shared_ptr<Gripper> gripper) {
    const auto flipped = gripper->flip(Grip{Grip::Held{std::make_shared<CppRuler>()}});
    const auto* shelved = std::get_if<Grip::Shelved>(&flipped.value);
    return shelved == nullptr ? "" : shelved->value.label + ":" + shelved->value.tool->name();
}

polyglue::Result<std::shared_ptr<atelier::Tool>, atelier::SeatError> atelier::Studio::draw(bool open) {
    using Drawn = polyglue::Result<std::shared_ptr<Tool>, SeatError>;
    return open ? Drawn::success(std::make_shared<CppRuler>()) : Drawn::failure(SeatError::Closed);
}

// Hands the Python printer a shelf with a C++ ruler and calls the tools of the shelf it returns.
std::string atelier::Studio::arrange() {
    const auto shelf = polyglue::ServiceRegistry::get<Printer>()->shelve(Shelf{"oak", std::make_shared<CppRuler>(), std::nullopt});
    return shelf.label + "," + shelf.tool->name() + "," + (shelf.spare ? (*shelf.spare)->paint("blue") : "none");
}

// Reads and returns a record of the framing module, which atelier imports.
framing::Mat atelier::Studio::widen(framing::Mat mat) {
    return framing::Mat{mat.width + 2, mat.tone == framing::Tone::Ivory ? framing::Tone::Black : framing::Tone::Ivory};
}

framing::Tally<int32_t> atelier::Studio::visit(framing::Tally<int32_t> score) {
    return {score.value, score.visits + 1};
}

framing::Tally<atelier::Point> atelier::Studio::recount(framing::Tally<atelier::Point> tally) {
    return {tally.value, tally.visits + 1};
}

framing::Tally<std::shared_ptr<framing::Hanger>> atelier::Studio::relay(framing::Tally<std::shared_ptr<framing::Hanger>> tally) {
    return {tally.value, tally.visits + 1};
}

framing::Tally<polyglue::DataRef> atelier::Studio::stamp(framing::Tally<polyglue::DataRef> tally) {
    return {tally.value, tally.visits + 1};
}

framing::Tally<std::optional<atelier::Point>> atelier::Studio::latest(framing::Tally<std::vector<atelier::Point>> history) {
    if (history.value.empty()) {
        return {std::nullopt, history.visits};
    }

    return {history.value.back(), history.visits};
}

std::shared_ptr<atelier::Rail> atelier::Studio::rail() {
    return std::make_shared<CppRail>();
}

int32_t atelier::Studio::capacityOf(std::shared_ptr<framing::Hanger> hanger) {
    const auto rail = std::dynamic_pointer_cast<Rail>(hanger);
    return rail ? rail->capacity() : -1;
}

std::shared_ptr<framing::Hanger> atelier::Studio::rehang(std::shared_ptr<framing::Hanger> hanger) {
    return hanger;
}

std::shared_ptr<atelier::LabeledCrate> atelier::Studio::keep(std::shared_ptr<LabeledCrate> crate) {
    return crate;
}

std::vector<framing::Mat> atelier::Studio::mats(std::vector<framing::Tone> tones) {
    std::vector<framing::Mat> mats;

    for (const auto tone : tones) {
        mats.push_back(framing::Mat{static_cast<int32_t>(mats.size()), tone});
    }

    return mats;
}

std::string atelier::Studio::hang(std::shared_ptr<framing::Hanger> hanger, std::string title) {
    return hanger->hang(std::move(title), framing::Mat{4, framing::Tone::Black});
}

// Waits on a worker thread for the Python courier, whose coroutine runs on the event loop of the Python thread that set it.
std::string atelier::Studio::send(std::string parcel) {
    const auto courier = polyglue::ServiceRegistry::get<Courier>();
    const auto delivered = courier->deliver(std::move(parcel)).get();
    const auto stocked = courier->stock(Shelf{"top", std::make_shared<CppRuler>(), std::nullopt}).get();
    return delivered + "," + courier->lend("chisel").get()->name() + "," + stocked.front()->name() + "," + stocked.back()->name();
}

// Hands the Python courier a shared photo on a worker thread, awaits the shared photo its coroutine returns and reads it.
std::string atelier::Studio::developed() {
    const std::vector<std::uint8_t> photo{5, 6};
    const auto developed = polyglue::ServiceRegistry::get<Courier>()->develop(polyglue::DataRef::copy(photo)).get();
    std::string result;
    // clang-format off
    developed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// The Python printer asks a C++ callback for a tool, which C++ forges and Python names.
std::string atelier::Studio::crafted() {
    return polyglue::ServiceRegistry::get<Printer>()->craft([](const std::string&) { return std::make_shared<CppRuler>(); });
}

// C++ owns the caption the Python printer returns, so it works after the call and through a copy.
std::string atelier::Studio::titled() {
    const auto title = polyglue::ServiceRegistry::get<Printer>()->titler("No. ");
    const auto copied = title;
    return title("1") + "," + copied("2");
}

// Passes the Python printer no caption, then one that frames the title.
std::string atelier::Studio::recaptioned() {
    const auto printer = polyglue::ServiceRegistry::get<Printer>();
    return printer->recaption("a", std::nullopt) + "," + printer->recaption("b", [](std::string title) { return "[" + title + "]"; });
}

// Hands the Python printer a survey lambda that receives a Python progress function, and a brand lambda that returns a C++ caption.
std::string atelier::Studio::surveyed() {
    const auto printer = polyglue::ServiceRegistry::get<Printer>();
    // clang-format off
    const auto counted = printer->survey(4, [](int32_t count, Progress progress) {
        int32_t accepted = 0;

        for (int32_t done = 1; done <= count; ++done) {
            accepted += progress(done, count) ? 1 : 0;
        }

        return accepted;
    });
    // clang-format on
    return std::to_string(counted) + "," + printer->brand([](std::string prefix) { return [prefix](std::string title) { return prefix + title; }; });
}

// C++ reads Python captions inside a mount, a list and a result, and hands the Python printer a mount of C++ captions that it keeps.
std::string atelier::Studio::captioned() {
    const auto printer = polyglue::ServiceRegistry::get<Printer>();
    const auto mount = printer->mount("p");
    const auto captions = printer->captions({"a", "b"});
    const auto attempted = printer->attempt("t");
    const auto refused = printer->attempt("");
    const auto hung = printer->hang(Mount{"cpp", [](std::string title) { return title + "!"; }, std::nullopt});
    const auto read = mount.caption("x") + (mount.spare ? (*mount.spare)("y") : "") + captions[0]("x") + captions[1]("x") + attempted.value()("x");
    return read + hung + printer->rehang("z") + (refused.isSuccess() ? "" : "-");
}

// C++ reads Python captions inside a plaque and a board, and hands the Python printer C++ captions in both.
std::string atelier::Studio::plaqued() {
    const auto printer = polyglue::ServiceRegistry::get<Printer>();
    const auto plaqueOf = printer->plaqueOf("v");
    const auto* captioned = std::get_if<Plaque::Captioned>(&plaqueOf.value);
    const auto boards = printer->boards({"m", "n"});
    const auto board = printer->board({{"b", [](std::string title) { return title + "2"; }}, {"a", [](std::string title) { return title + "1"; }}});
    return (captioned != nullptr ? captioned->value("x") : "") + printer->plaque(Plaque{Plaque::Captioned{[](std::string title) { return title + "#"; }}}) + printer->plaque(Plaque{Plaque::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;
}

// Tracks a delivery with the Python courier, whose coroutine reports each leg to a C++ callback.
std::string atelier::Studio::tracked() {
    std::string legs;
    // clang-format off
    const auto done = polyglue::ServiceRegistry::get<Courier>()->track(3, [&legs](std::int32_t leg, std::int32_t) {
        legs += std::to_string(leg);
        return leg < 2;
    }).get();
    // clang-format on
    return std::to_string(done) + ":" + legs;
}

// C++ awaits Python progress callbacks and captions, alone and in a list, and lends the Python courier an optional progress callback until the operation completes.
std::string atelier::Studio::awaited() {
    const auto courier = polyglue::ServiceRegistry::get<Courier>();
    const auto pace = courier->pacing(2).get();
    const auto lineup = courier->lineup({"a", "b"}).get();
    const auto probed = std::to_string(courier->probe(4, std::nullopt).get()) + "," + std::to_string(courier->probe(4, [](std::int32_t done, std::int32_t) { return done % 2 == 1; }).get());
    const auto lined = lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx";
    return std::string(pace(1, 3) && !pace(2, 3) ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + probed;
}

// Hands the Python courier proofs that hold shared photos and names the caption and bytes of the proof it mounts, so DataRef values cross inside async values both ways.
std::string atelier::Studio::mounted() {
    const std::vector<std::uint8_t> dawn{7};
    const std::vector<std::uint8_t> dusk{8, 9};
    const auto proof = polyglue::ServiceRegistry::get<Courier>()->mount({Proof{polyglue::DataRef::copy(dawn), "dawn"}, Proof{polyglue::DataRef::copy(dusk), "dusk"}}).get();

    if (!proof) {
        return "none";
    }

    std::string result = proof->caption + ":";
    // clang-format off
    proof->photo.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Reads the streams of the Python potter on a worker thread, while their async generators run on the event loop of the Python thread that set it.
std::string atelier::Studio::throwPots() {
    const auto potter = polyglue::ServiceRegistry::get<Potter>();
    auto pieces = potter->pieces(3).subscribe();
    auto names = potter->names().subscribe();
    std::string thrown;

    while (const auto piece = pieces.next()) {
        thrown += std::to_string(piece->x) + ":" + std::to_string(piece->y) + ",";
    }

    while (const auto name = names.next()) {
        thrown += "[" + *name + "]";
    }

    return thrown;
}

// Returns the status a Python generator raised after its first item, or -1 when its message did not reach C++.
int32_t atelier::Studio::dropPot() {
    auto broken = polyglue::ServiceRegistry::get<Potter>()->broken().subscribe();

    try {
        while (broken.next()) {
        }

        return 0;
    } catch (const polyglue::RuntimeError& error) {
        const auto explained = std::string_view(error.what()).ends_with("The pot broke") && error.details().phase() == "provider";
        return explained ? static_cast<int32_t>(error.status()) : -1;
    }
}

// Reads two items of an endless Python generator, then cancels it.
int64_t atelier::Studio::sample() {
    auto endless = polyglue::ServiceRegistry::get<Potter>()->endless().subscribe();
    const auto first = endless.next();
    const auto second = endless.next();
    endless.cancel();
    return first.value_or(0) + second.value_or(0);
}

// Joins the names of the tools the Python potter streams, which are Python and C++ objects.
std::string atelier::Studio::toolNames() {
    auto tools = polyglue::ServiceRegistry::get<Potter>()->tools().subscribe();
    std::string names;

    while (const auto tool = tools.next()) {
        names += (names.empty() ? "" : ",") + (*tool)->name();
    }

    return names;
}

// Awaits the stream an async Python operation returns, then reads its batches in order.
int64_t atelier::Studio::batched() {
    auto batches = polyglue::ServiceRegistry::get<Potter>()->batches(4).get().subscribe();
    int64_t total = 0;

    while (const auto batch = batches.next()) {
        total = total * 10 + *batch;
    }

    return total;
}

// Names the captions and bytes of the proofs the Python potter streams, so DataRef values cross inside stream items from Python.
std::string atelier::Studio::proofed() {
    auto proofs = polyglue::ServiceRegistry::get<Potter>()->proofs().subscribe();
    std::string proofed;

    while (const auto proof = proofs.next()) {
        proofed += "[" + proof->caption + ":";
        // clang-format off
        proof->photo.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                proofed += std::to_string(byte);
            }
        });
        // clang-format on
        proofed += "]";
    }

    return proofed;
}

// Adds the sizes of the shared buffers the Python potter streams.
int64_t atelier::Studio::frameSizes() {
    auto frames = polyglue::ServiceRegistry::get<Potter>()->frames().subscribe();
    int64_t total = 0;

    while (const auto frame = frames.next()) {
        total += static_cast<int64_t>(frame->size());
    }

    return total;
}

// Posts a letter through the postman service, or reports the status and message of a failed creation.
std::string atelier::Studio::mail(std::string letter) {
    try {
        return polyglue::ServiceRegistry::get<Postman>()->post(std::move(letter)).get();
    } catch (const polyglue::RuntimeError& error) {
        return std::to_string(static_cast<int>(error.status())) + " " + std::string(error.details().message());
    }
}

std::shared_ptr<atelier::Postman> atelier::Studio::forward(std::shared_ptr<Postman> postman) {
    return postman;
}

// Awaits a postman passed as a reference. A Python postman runs its coroutine on the loop it was bound to, so the caller waits on another thread.
std::string atelier::Studio::mailWith(std::shared_ptr<Postman> postman, std::string letter) {
    return postman->post(std::move(letter)).get();
}

// Reports the status and message of a failed Python coroutine.
std::string atelier::Studio::weigh(std::string parcel) {
    try {
        return std::to_string(polyglue::ServiceRegistry::get<Courier>()->weigh(std::move(parcel)).get());
    } catch (const polyglue::RuntimeError& error) {
        return std::to_string(static_cast<int>(error.status())) + " " + std::string(error.details().message());
    }
}

// Casts a tool down to a brush, so a Python brush passed as a tool keeps its derived view.
std::string atelier::Studio::use(std::shared_ptr<Tool> tool) {
    if (auto brush = std::dynamic_pointer_cast<Brush>(tool)) {
        return brush->paint("wave");
    }

    return tool->name();
}

std::string atelier::Studio::title(std::shared_ptr<Brush> brush) {
    return brush->name(true);
}

std::string atelier::Studio::useService() {
    return use(polyglue::ServiceRegistry::get<Tool>());
}

std::shared_ptr<atelier::TeaKettle> atelier::Studio::teaKettle() {
    return std::make_shared<CppTeaKettle>();
}

std::shared_ptr<atelier::Kettle> atelier::Studio::kettle() {
    return teaKettle();
}

bool atelier::Studio::isTeaKettle(std::shared_ptr<Kettle> kettle) {
    return std::dynamic_pointer_cast<TeaKettle>(kettle) != nullptr;
}

int32_t atelier::Studio::kettleSpouts() {
    const auto kettle = std::dynamic_pointer_cast<TeaKettle>(polyglue::ServiceRegistry::get<Kettle>());
    return kettle == nullptr ? -1 : kettle->spouts();
}

bool atelier::Studio::isPalette(std::shared_ptr<Tool> tool) {
    return std::dynamic_pointer_cast<Palette>(tool) != nullptr;
}

std::shared_ptr<atelier::Darkroom> atelier::Darkroom::create() {
    return std::make_shared<CppDarkroom>();
}

// Lends a Python function a photo to tint and a shared negative, and reads the print it returns, so buffers reach a Python callback and come back.
std::string atelier::Darkroom::tint(Tint tint) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const std::vector<std::uint8_t> negative{9};
    const auto printed = tint(photo, polyglue::DataRef::copy(negative));
    std::string result = std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":";
    // clang-format off
    printed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Hands a Python retoucher a proof, a list, an optional and a result that hold shared photos, and reads what it returns, so a DataRef inside other values reaches Python and comes back.
std::string atelier::Darkroom::frame(std::shared_ptr<Retoucher> retoucher) {
    const std::vector<std::uint8_t> photo{5, 6};
    std::string result;
    // clang-format off
    const auto append = [&](const polyglue::DataRef& data) {
        data.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                result += std::to_string(byte);
            }
        });
    };
    // clang-format on
    const auto framed = retoucher->frame(Proof{polyglue::DataRef::copy(photo), "dawn"});
    result += framed.caption + ":";
    append(framed.photo);
    result += "|";
    const std::vector<std::uint8_t> first{1};
    const std::vector<std::uint8_t> second{2};
    const std::vector<std::uint8_t> extra{3};

    for (const auto& gathered : retoucher->gather({polyglue::DataRef::copy(first), polyglue::DataRef::copy(second)}, polyglue::DataRef::copy(extra))) {
        append(gathered);
    }

    result += "|";
    const auto chosen = retoucher->choose(polyglue::DataRef::copy(extra));

    if (chosen.isSuccess()) {
        append(chosen.value());
    } else {
        result += chosen.error();
    }

    const std::vector<std::uint8_t> dawn{5};
    const std::vector<std::uint8_t> dusk{6};

    for (const auto& [name, shelved] : retoucher->shelve({{"dawn", polyglue::DataRef::copy(dawn)}, {"dusk", polyglue::DataRef::copy(dusk)}})) {
        result += "|" + name + ":";
        append(shelved);
    }

    return result;
}

// Lends a Python retoucher views of a photo, pins a shared photo with it and reads the photo it prints, so buffers reach a Python implementation and come back.
std::string atelier::Darkroom::retouch(std::shared_ptr<Retoucher> retoucher) {
    std::vector<std::uint8_t> photo{1, 2, 3};
    const auto measured = retoucher->measure(photo);
    retoucher->brighten(photo);
    retoucher->pin(polyglue::DataRef::copy(photo));
    std::string printed;
    // clang-format off
    retoucher->print(2).read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            printed += std::to_string(byte);
        }
    });
    // clang-format on
    return std::to_string(measured) + ":" + std::to_string(photo[0]) + std::to_string(photo[1]) + std::to_string(photo[2]) + ":" + printed;
}

std::shared_ptr<atelier::Projector> atelier::Projector::create() {
    return std::make_shared<CppProjector>();
}

std::shared_ptr<atelier::Kiln> atelier::Kiln::create() {
    return std::make_shared<CppKiln>();
}

std::int32_t atelier::Kiln::burning() {
    return CppKiln::burning();
}

// Bakes the clay and finishes the operation, or fails it with a message the caller receives.
void atelier::Kiln::bake(std::string clay, std::int32_t minutes, polyglue::Completion<std::string> completion) {
    if (minutes <= 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "minutes must be positive");
        return;
    }

    (void)completion.complete(clay + " baked for " + std::to_string(minutes) + " minutes");
}

std::shared_ptr<atelier::Gallery> atelier::Gallery::create() {
    return std::make_shared<CppGallery>();
}

std::shared_ptr<atelier::Easel> atelier::Easel::create() {
    return std::make_shared<CppEasel>();
}

// Hands C++ functions to the Python printer: a scoped caption it calls during the call and a retained progress it keeps.
std::string atelier::Studio::framed(std::string title) {
    const auto printer = polyglue::ServiceRegistry::get<Printer>();
    printer->follow([](int32_t done, int32_t total) { return done == total; });
    return printer->frame(std::move(title), [](std::string text) { return "<" + text + ">"; });
}

int32_t atelier::Studio::alive() {
    return CppStudio::alive();
}

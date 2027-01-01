#include "cpp-bakery.hpp"

#include <memory>
#include <tasks/Batcher.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <string>
#include <string_view>
#include <utility>

#include "cpp-receipt.hpp"

std::shared_ptr<tasks::Bakery> tasks::Bakery::shared() {
    static const auto instance = std::make_shared<fixture::CppBakery>();
    return instance;
}

namespace fixture {

void CppBakery::count(tasks::Order order, polyglue::Completion<int32_t> completion) {
    (void)completion.complete(order.size * 2);
}

void CppBakery::repeat(tasks::Order order, polyglue::Completion<tasks::Order> completion) {
    order.name += "!";
    order.size += 1;
    (void)completion.complete(order);
}

void CppBakery::reset(polyglue::Completion<void> completion) {
    (void)completion.complete();
}

void CppBakery::find(std::string name, polyglue::Completion<std::optional<std::string>> completion) {
    if (name == "none") {
        (void)completion.complete(std::optional<std::string>());
        return;
    }

    (void)completion.complete(std::optional<std::string>("found " + name));
}

void CppBakery::open(std::string name, polyglue::Completion<std::shared_ptr<tasks::Receipt>> completion) {
    std::shared_ptr<tasks::Receipt> receipt = std::make_shared<CppReceipt>("receipt " + name);
    (void)completion.complete(std::move(receipt));
}

void CppBakery::flag(bool on, polyglue::Completion<bool> completion) {
    (void)completion.complete(!on);
}

void CppBakery::refuse(polyglue::Completion<int32_t> completion) {
    (void)completion.fail(polyglue::Status::InvalidState, "The bakery is closed");
}

int32_t CppBakery::progress(int32_t steps, tasks::Progress report) {
    for (int32_t step = 1; step <= steps; ++step) {
        report(step, steps);
    }

    return steps;
}

void CppBakery::keep(tasks::Progress report) {
    const std::lock_guard lock(storedLock);
    storedReport = std::move(report);
}

int32_t CppBakery::fire(int32_t done) {
    tasks::Progress report;

    {
        const std::lock_guard lock(storedLock);
        report = storedReport;
    }

    report(done, 100);
    return done;
}

std::string CppBakery::apply(tasks::Transform transform, std::string text) {
    return transform(std::move(text)) + "|";
}

int32_t CppBakery::visit(std::shared_ptr<tasks::Taster> taster) {
    tasks::Step step = [](int32_t index) { return index * 10; };
    return taster->taste(step, 3);
}

// Reads the rolls an Objective-C producer block delivers, in order.
int64_t CppBakery::rolled(std::shared_ptr<tasks::Oven> oven) {
    auto rolls = oven->rolls(4).subscribe();
    int64_t total = 0;

    while (const auto roll = rolls.next()) {
        total = total * 10 + *roll;
    }

    return total;
}

// Joins the names an Objective-C producer block delivers, including an empty one.
std::string CppBakery::named(std::shared_ptr<tasks::Oven> oven) {
    auto names = oven->names().subscribe();
    std::string joined;

    while (const auto name = names.next()) {
        joined += "[" + *name + "]";
    }

    return joined;
}

// An Objective-C producer that delivers an error ends the stream with the status of that error, or -1 when its description did not reach C++.
int32_t CppBakery::spoiled(std::shared_ptr<tasks::Oven> oven) {
    auto items = oven->spoiled().subscribe();

    try {
        while (items.next()) {
        }
    } catch (const polyglue::RuntimeError& failure) {
        const auto explained = std::string_view(failure.what()) == "The dough spoiled" && failure.details().phase() == "provider";
        return explained ? static_cast<int32_t>(failure.status()) : -1;
    }

    return 0;
}

// Reads three items of an endless Objective-C stream and cancels, so the producer block is not asked again.
int64_t CppBakery::stopEarly(std::shared_ptr<tasks::Oven> oven) {
    auto items = oven->endless().subscribe();
    int64_t total = 0;

    for (int index = 0; index < 3; ++index) {
        total += items.next().value_or(0);
    }

    items.cancel();
    return total;
}

// The pump asks the silent oven for its first item at once, so the subscription ends while the Objective-C stream waits.
void CppBakery::leave(std::shared_ptr<tasks::Oven> oven) {
    auto items = oven->silent().subscribe();
    items.cancel();
}

int32_t CppBakery::dropped(std::shared_ptr<tasks::Oven> oven) {
    auto items = oven->dropped().subscribe();

    try {
        (void)items.next();
    } catch (const polyglue::RuntimeError& failure) {
        return static_cast<int32_t>(failure.status());
    }

    return 0;
}

std::shared_ptr<tasks::Baker> CppBakery::hand(std::shared_ptr<tasks::Baker> baker) {
    return baker;
}

// Reads the stream an async Objective-C operation completes with, once it arrives.
int64_t CppBakery::batched() {
    auto batches = polyglue::ServiceRegistry::get<tasks::Batcher>()->batches(3).get().subscribe();
    int64_t total = 0;

    while (const auto batch = batches.next()) {
        total += *batch;
    }

    return total;
}

void CppBakery::proof(int32_t count, tasks::Step step, polyglue::Completion<int32_t> completion) {
    storedWorkers.emplace_back([count, step = std::move(step), completion = std::move(completion)]() mutable {
        int32_t total = 0;

        for (int32_t index = 1; index <= count; ++index) {
            total += step(index);
        }

        (void)completion.complete(total);
    });
}

// Kneads with the Objective-C batcher, which calls the C++ step from a global queue after the call that started it returned.
int32_t CppBakery::kneaded() {
    return polyglue::ServiceRegistry::get<tasks::Batcher>()->knead(3, [](int32_t index) { return index * 10; }).get();
}

void CppBakery::pacing(int32_t factor, polyglue::Completion<tasks::Step> completion) {
    (void)completion.complete(multiplier(factor));
}

void CppBakery::probe(int32_t count, std::optional<tasks::Step> step, polyglue::Completion<int32_t> completion) {
    if (!step) {
        (void)completion.complete(int32_t{-1});
        return;
    }

    proof(count, std::move(*step), std::move(completion));
}

void CppBakery::stack(tasks::Tray tray, polyglue::Completion<std::string> completion) {
    auto loaded = tray.transform("a");
    std::lock_guard lock(storedLock);
    storedTray = std::move(tray);
    (void)completion.complete(std::move(loaded));
}

std::string CppBakery::restack(std::string text) {
    return reload(std::move(text));
}

// Owns the Objective-C blocks async batcher operations complete with, and lends the batcher an optional step until the operation completes.
std::string CppBakery::awaited() {
    const auto batcher = polyglue::ServiceRegistry::get<tasks::Batcher>();
    const auto pace = batcher->pacing(3).get();
    const auto lineup = batcher->lineup({"a", "b"}).get();
    const auto probed = std::to_string(batcher->probe(3, std::nullopt).get()) + "," + std::to_string(batcher->probe(3, [](int32_t index) { return index * 2; }).get());
    const auto lined = lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx";
    return std::string(pace(2) == 6 ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + probed;
}

std::string CppBakery::inspect(tasks::Inspect inspect) {
    return inspect(std::make_shared<fixture::CppReceipt>("rye"));
}

std::string CppBakery::issued(tasks::Issue issue) {
    return issue("oat")->label();
}

// An Objective-C taster asks a C++ lambda for a receipt and labels it.
std::string CppBakery::labelWith(std::shared_ptr<tasks::Taster> taster) {
    return taster->label([](std::string name) { return std::make_shared<fixture::CppReceipt>(name + " receipt"); });
}

tasks::Step CppBakery::multiplier(int32_t factor) {
    return [factor](int32_t index) { return index * factor; };
}

// C++ owns the step block an Objective-C taster returns, so it works after the call and through a copy.
int32_t CppBakery::steppedWith(std::shared_ptr<tasks::Taster> taster) {
    const auto step = taster->stepper(3);
    const auto copied = step;
    return step(2) + copied(3);
}

int32_t CppBakery::sparedWith(std::shared_ptr<tasks::Taster> taster) {
    const auto none = taster->spare(0);
    const auto step = taster->spare(4);
    return none || !step ? -1 : (*step)(5);
}

int32_t CppBakery::maybe(int32_t count, std::optional<tasks::Step> step) {
    if (!step) {
        return -1;
    }

    int32_t total = 0;

    for (int32_t index = 1; index <= count; ++index) {
        total += (*step)(index);
    }

    return total;
}

// An Objective-C taster takes an absent and a present optional step lambda.
int32_t CppBakery::retastedWith(std::shared_ptr<tasks::Taster> taster) {
    if (taster->retaste(3, std::nullopt) != -1) {
        return 0;
    }

    return taster->retaste(3, [](int32_t index) { return index * 2; });
}

int32_t CppBakery::survey(int32_t count, tasks::Survey survey) {
    return survey(count, [](int32_t index) { return index * 2; });
}

std::string CppBakery::brand(tasks::Brand brand) {
    const auto transform = brand("#");
    return transform("a") + transform("b");
}

std::string CppBakery::load(tasks::Tray tray) {
    const auto loaded = tray.transform("a") + (tray.spare ? (*tray.spare)("b") : "");
    std::lock_guard lock(storedLock);
    storedTray = std::move(tray);
    return loaded;
}

std::string CppBakery::reload(std::string text) {
    std::lock_guard lock(storedLock);
    return storedTray ? storedTray->transform(text) : "";
}

tasks::Tray CppBakery::tray(std::string prefix) {
    return tasks::Tray{"cpp", [prefix](std::string text) { return prefix + text; }, [](std::string text) { return text + "?"; }};
}

std::string CppBakery::tally(std::vector<tasks::Transform> transforms) {
    std::string tallied;

    for (const auto& transform : transforms) {
        tallied += transform("x");
    }

    return tallied;
}

std::vector<tasks::Transform> CppBakery::transforms(std::vector<std::string> prefixes) {
    std::vector<tasks::Transform> transforms;

    for (const auto& prefix : prefixes) {
        transforms.push_back([prefix](std::string text) { return prefix + text; });
    }

    return transforms;
}

polyglue::Result<tasks::Transform, tasks::Spoil> CppBakery::attempt(std::string prefix) {
    if (prefix.empty()) {
        return polyglue::Result<tasks::Transform, tasks::Spoil>::failure(tasks::Spoil::Burnt);
    }

    return polyglue::Result<tasks::Transform, tasks::Spoil>::success([prefix](std::string text) { return prefix + text; });
}

// C++ reads Objective-C transforms inside a tray, a list and a result, and hands an Objective-C taster a tray of C++ transforms that it keeps.
std::string CppBakery::trayedWith(std::shared_ptr<tasks::Taster> taster) {
    const auto tray = taster->tray("o");
    const auto transforms = taster->transforms({"a", "b"});
    const auto attempted = taster->attempt("t");
    const auto refused = taster->attempt("");
    const auto loaded = taster->load(tasks::Tray{"cpp", [](std::string text) { return text + "!"; }, std::nullopt});
    const auto read = tray.transform("x") + (tray.spare ? (*tray.spare)("y") : "") + transforms[0]("x") + transforms[1]("x") + attempted.value()("x");
    return read + loaded + taster->reload("z") + (refused.isSuccess() ? "" : "-");
}

std::string CppBakery::glaze(tasks::Glaze glaze) {
    std::string glazed;

    if (const auto* plain = std::get_if<tasks::Glaze::Plain>(&glaze.value)) {
        glazed = plain->value;
    } else if (const auto* brushed = std::get_if<tasks::Glaze::Brushed>(&glaze.value)) {
        glazed = brushed->value("a");
    } else if (const auto* spare = std::get_if<tasks::Glaze::Spare>(&glaze.value)) {
        glazed = spare->value ? (*spare->value)("s") : "-";
    } else if (const auto* many = std::get_if<tasks::Glaze::Many>(&glaze.value)) {
        glazed = tally(many->value);
    }

    storedGlaze = std::move(glaze);
    return glazed;
}

std::string CppBakery::reglaze(std::string text) {
    const auto* brushed = storedGlaze ? std::get_if<tasks::Glaze::Brushed>(&storedGlaze->value) : nullptr;
    return brushed != nullptr ? brushed->value(text) : "";
}

tasks::Glaze CppBakery::glazeOf(std::string prefix) {
    return tasks::Glaze{tasks::Glaze::Brushed{[prefix](std::string text) { return prefix + text; }}};
}

std::string CppBakery::board(std::map<std::string, tasks::Transform> transforms) {
    std::string boarded;

    for (const auto& [key, transform] : transforms) {
        boarded += transform(key);
    }

    return boarded;
}

std::map<std::string, tasks::Transform> CppBakery::boards(std::vector<std::string> prefixes) {
    std::map<std::string, tasks::Transform> boards;

    for (const auto& prefix : prefixes) {
        boards.emplace(prefix, [prefix](std::string text) { return prefix + text; });
    }

    return boards;
}

// C++ reads Objective-C transforms inside a glaze and a board, and hands an Objective-C taster C++ transforms in both.
std::string CppBakery::glazedWith(std::shared_ptr<tasks::Taster> taster) {
    const auto glazeOf = taster->glazeOf("v");
    const auto* brushed = std::get_if<tasks::Glaze::Brushed>(&glazeOf.value);
    const auto boards = taster->boards({"m", "n"});
    const auto board = taster->board({{"b", [](std::string text) { return text + "2"; }}, {"a", [](std::string text) { return text + "1"; }}});
    return (brushed != nullptr ? brushed->value("x") : "") + taster->glaze(tasks::Glaze{tasks::Glaze::Brushed{[](std::string text) { return text + "#"; }}}) + taster->glaze(tasks::Glaze{tasks::Glaze::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;
}

// An Objective-C taster calls a C++ survey lambda with an Objective-C step block, and a C++ brand lambda that returns a C++ transform.
std::string CppBakery::surveyedWith(std::shared_ptr<tasks::Taster> taster) {
    // clang-format off
    const auto summed = taster->survey(3, [](int32_t count, tasks::Step step) {
        int32_t total = 0;

        for (int32_t index = 1; index <= count; ++index) {
            total += step(index);
        }

        return total;
    });
    // clang-format on
    return std::to_string(summed) + "," + taster->brand([](std::string prefix) { return [prefix](std::string text) { return prefix + text; }; });
}

int32_t CppBakery::serve() {
    return served(polyglue::ServiceRegistry::get<tasks::Baker>());
}

// The Objective-C baker completes on its own queue, and each failure it reports reaches C++ with its status. It comes from the service slot or as a reference.
int32_t CppBakery::served(std::shared_ptr<tasks::Baker> baker) {
    const tasks::Order order{"a", 3};

    if (baker->bake(order).get() != 6 || baker->label(order).get() != "label a" || baker->maybe("x").get() != std::optional<std::string>("x?") || baker->maybe("none").get().has_value() || baker->ready(true).get()) {
        return -1;
    }

    try {
        (void)baker->maybe("drop").get();
        return -2;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::ProviderFailed) {
            return -3;
        }
    }

    try {
        baker->reset().get();
        return -4;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::DeadlineExceeded || std::string_view(error.what()) != "The oven is still cold" || error.details().phase() != "provider" || error.details().operation() != "tasks.Baker.reset") {
            return -5;
        }
    }

    try {
        (void)baker->label({"broken", 1}).get();
        return -9;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidDescriptor || error.details().operation() != "tasks.Baker.label" || error.details().phase() != "provider" || error.details().message().empty()) {
            return -10;
        }
    }

    try {
        (void)baker->maybe("raise").get();
        return -6;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::ProviderFailed || std::string_view(error.what()) != "No baker is named raise" || error.details().phase() != "provider" || error.details().operation() != "tasks.Baker.maybe") {
            return -8;
        }
    }

    return 7;
}

CppBakery::~CppBakery() {
    for (auto& worker : storedWorkers) {
        worker.join();
    }
}

Loaves CppBakery::loaves(int32_t count) {
    auto [producer, source] = Loaves::create(2);

    storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
        for (int32_t index = 0; index < count; ++index) {
            if (producer.send(tasks::Order{"loaf " + std::to_string(index), index}) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    return std::move(source);
}

// Produces until the reader cancels, which a reader that stops early must do.
Crumbs CppBakery::crumbs() {
    auto [producer, source] = Crumbs::create(1);

    storedWorkers.emplace_back([this, producer = std::move(producer)]() mutable {
        for (int64_t crumb = 0;; ++crumb) {
            const auto status = producer.send(crumb);

            if (status != polyglue::Status::Ok) {
                storedCrumbsStopped = status == polyglue::Status::Cancelled;
                return;
            }
        }
    });

    return std::move(source);
}

bool CppBakery::crumbsStopped() {
    return storedCrumbsStopped;
}

Burnt CppBakery::burnt() {
    auto [producer, source] = Burnt::create();
    (void)producer.fail(polyglue::Status::ProviderFailed, "The bread burnt");
    return std::move(source);
}

Tickets CppBakery::tickets(int32_t count) {
    auto [producer, source] = Tickets::create(2);

    storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
        for (int32_t index = 0; index < count; ++index) {
            std::shared_ptr<tasks::Receipt> receipt = std::make_shared<CppReceipt>("ticket " + std::to_string(index));

            if (producer.send(std::move(receipt)) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    return std::move(source);
}

Labels CppBakery::labels() {
    auto [producer, source] = Labels::create(2);

    storedWorkers.emplace_back([producer = std::move(producer)]() mutable {
        if (producer.send(std::optional<std::string>("rye")) == polyglue::Status::Ok && producer.send(std::optional<std::string>()) == polyglue::Status::Ok) {
            (void)producer.end();
        }
    });

    return std::move(source);
}

Slips CppBakery::slips() {
    auto [producer, source] = Slips::create(2);

    storedWorkers.emplace_back([producer = std::move(producer)]() mutable {
        std::shared_ptr<tasks::Receipt> receipt = std::make_shared<CppReceipt>("slip");

        if (producer.send(std::optional(std::move(receipt))) == polyglue::Status::Ok && producer.send(std::nullopt) == polyglue::Status::Ok) {
            (void)producer.end();
        }
    });

    return std::move(source);
}

void CppBakery::batch(int32_t count, polyglue::Completion<Batch> completion) {
    auto [producer, source] = Batch::create(2);

    storedWorkers.emplace_back([count, producer = std::move(producer)]() mutable {
        for (int32_t index = 0; index < count; ++index) {
            if (producer.send("batch " + std::to_string(index)) != polyglue::Status::Ok) {
                return;
            }
        }

        (void)producer.end();
    });

    (void)completion.complete(std::move(source));
}

}  // namespace fixture

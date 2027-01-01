#include <algorithm>
#include <cstdint>
#include <ledger/Account.hpp>
#include <ledger/Agenda.hpp>
#include <ledger/Amount.hpp>
#include <ledger/AmountPage.hpp>
#include <ledger/Attachment.hpp>
#include <ledger/Auditor.hpp>
#include <ledger/Bank.hpp>
#include <ledger/Booth.hpp>
#include <ledger/Branch.hpp>
#include <ledger/Budget.hpp>
#include <ledger/CityBoard.hpp>
#include <ledger/Counter.hpp>
#include <ledger/Drawer.hpp>
#include <ledger/Envelope.hpp>
#include <ledger/Exchange.hpp>
#include <ledger/Holder.hpp>
#include <ledger/Kind.hpp>
#include <ledger/Ledger.hpp>
#include <ledger/Memo.hpp>
#include <ledger/Method.hpp>
#include <ledger/Page.hpp>
#include <ledger/Payment.hpp>
#include <ledger/Price.hpp>
#include <ledger/Progress.hpp>
#include <ledger/Receipt.hpp>
#include <ledger/Refusal.hpp>
#include <ledger/Savings.hpp>
#include <ledger/Scanner.hpp>
#include <ledger/Scheduler.hpp>
#include <ledger/Seal.hpp>
#include <ledger/SmartWallet.hpp>
#include <ledger/SpotSource.hpp>
#include <ledger/Teller.hpp>
#include <ledger/Ticker.hpp>
#include <ledger/Ticket.hpp>
#include <ledger/Till.hpp>
#include <ledger/Tint.hpp>
#include <ledger/Transfer.hpp>
#include <ledger/Trust.hpp>
#include <ledger/Vault.hpp>
#include <ledger/Wallet.hpp>
#include <map>
#include <memory>
#include <optional>
#include <polyglue/data-ref.hpp>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <rates/Converter.hpp>
#include <rates/Feed.hpp>
#include <rates/Quote.hpp>
#include <rates/Rate.hpp>
#include <rates/RateSource.hpp>
#include <rates/Tally.hpp>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "cpp-accounts.hpp"
#include "cpp-bank.hpp"
#include "cpp-ledger.hpp"
#include "cpp-live-feed.hpp"
#include "cpp-scanner.hpp"
#include "cpp-scheduler.hpp"
#include "cpp-smart-wallet.hpp"
#include "cpp-spot-source.hpp"
#include "cpp-stamp.hpp"
#include "cpp-ticker.hpp"

std::shared_ptr<app::ledger::Ledger> app::ledger::Ledger::create(std::string holder) {
    return std::make_shared<CppLedger>(std::move(holder));
}

// C++ reaches the C# teller before C# uses its service, so the first call creates it.
std::string app::ledger::Ledger::greeting(std::string name) {
    return polyglue::ServiceRegistry::get<Teller>()->greet(std::move(name));
}

// The vault's C# constructor throws, so C++ reports the message of the failed creation.
std::string app::ledger::Ledger::vaultFailure() {
    try {
        return polyglue::ServiceRegistry::get<Vault>()->open();
    } catch (const polyglue::RuntimeError& error) {
        return error.details().message();
    }
}

// Asks the C# auditor to recount the budget, then adds one item to every collection, so each one crosses from C# to C++ and back.
app::ledger::Budget app::ledger::Ledger::plan(Budget budget) {
    auto counted = polyglue::ServiceRegistry::get<Auditor>()->recount(std::move(budget));
    counted.daily.push_back(7);
    counted.paid.push_back(true);
    counted.rates.push_back(0.5F);
    counted.kinds.push_back(Kind::Expense);
    counted.payees.push_back("cpp");
    counted.receipts.push_back({0, 255});
    counted.amounts.push_back(Amount{3, "USD"});
    counted.adjustments = counted.adjustments.has_value() ? std::nullopt : std::optional<std::vector<int16_t>>{std::vector<int16_t>{-1}};
    counted.tags.insert("cpp");
    counted.limits["cpp"] = 1;
    counted.groups.push_back({"rent", "food"});
    return counted;
}

// Moves the payment one day and one microsecond later, doubles its grace and sets a reminder an hour before, so every temporal value crosses both ways.
app::ledger::Payment app::ledger::Ledger::postpone(Payment payment) {
    const auto day = std::chrono::sys_days{payment.day} + std::chrono::days{1};
    payment.day = std::chrono::year_month_day{day};
    payment.posted += std::chrono::microseconds{1};
    payment.grace *= 2;
    payment.reminder = payment.posted - std::chrono::hours{1};
    payment.payees.insert(payment.id);
    return payment;
}

app::ledger::Agenda app::ledger::Ledger::reverse(Agenda agenda) {
    std::ranges::reverse(agenda.days);
    std::ranges::reverse(agenda.starts);
    std::ranges::reverse(agenda.lengths);
    std::ranges::reverse(agenda.ids);
    std::ranges::reverse(agenda.groups);
    std::ranges::reverse(agenda.tables);
    return agenda;
}

// Asks the C# auditor, so a Result crosses from a C# implementation into C++ and on to the C# caller.
polyglue::Result<std::string, app::ledger::Refusal> app::ledger::Ledger::approve(int64_t cents) {
    return polyglue::ServiceRegistry::get<Auditor>()->approve(cents);
}

// Reads a Result argument, so both branches cross from C#, including the void success.
std::string app::ledger::Ledger::settle(polyglue::Result<void, std::string> outcome) {
    return outcome.isSuccess() ? "settled" : "failed: " + outcome.error();
}

// Turns the outcome around, appends to the history and resolves a pending result, so results inside records, lists and optionals cross both ways.
app::ledger::Transfer app::ledger::Ledger::review(Transfer transfer) {
    const auto outcome = transfer.outcome;
    transfer.outcome = outcome.isSuccess() ? polyglue::Result<std::string, Refusal>::failure(Refusal::Overdrawn) : polyglue::Result<std::string, Refusal>::success("retry");
    transfer.history.push_back(polyglue::Result<int32_t, std::string>::success(static_cast<int32_t>(transfer.history.size())));
    transfer.history.push_back(polyglue::Result<int32_t, std::string>::failure("late"));
    transfer.pending = transfer.pending.has_value() ? std::nullopt : std::optional{polyglue::Result<void, Refusal>::failure(Refusal::Closed)};
    return transfer;
}

// Moves each method on to the next one, so every case of a variant crosses both ways.
app::ledger::Method app::ledger::Ledger::switchMethod(Method method) {
    if (const auto* card = std::get_if<Method::Card>(&method.value)) {
        return Method{Method::Wire{Amount{static_cast<int64_t>(card->value.size()), "EUR"}}};
    }

    if (std::holds_alternative<Method::Wire>(method.value)) {
        return Method{Method::Cash{}};
    }

    return Method{Method::Card{"4111"}};
}

// Moves a staffing teller to booth 4 and staffs the teller of a booth, so variant cases carry references both ways.
app::ledger::Counter app::ledger::Ledger::rotate(Counter counter) {
    if (const auto* staffed = std::get_if<Counter::Staffed>(&counter.value)) {
        return Counter{Counter::Run{Booth{staffed->value, 4}}};
    }

    if (const auto* run = std::get_if<Counter::Run>(&counter.value)) {
        return Counter{Counter::Staffed{run->value.teller}};
    }

    // A shift hands over its last teller as relief, and a relief teller works a double shift.
    if (const auto* shift = std::get_if<Counter::Shift>(&counter.value)) {
        return shift->value.empty() ? Counter{Counter::Relief{std::nullopt}} : Counter{Counter::Relief{shift->value.back()}};
    }

    if (const auto* relief = std::get_if<Counter::Relief>(&counter.value)) {
        return relief->value.has_value() ? Counter{Counter::Shift{{*relief->value, *relief->value}}} : Counter{Counter::Shift{{}}};
    }

    // A board becomes one tier of its values, and tiers become a board keyed by position.
    if (const auto* board = std::get_if<Counter::Board>(&counter.value)) {
        std::vector<std::shared_ptr<Teller>> tier;

        for (const auto& [key, item] : board->value) {
            tier.push_back(item);
        }

        return Counter{Counter::Tiers{{std::move(tier)}}};
    }

    if (const auto* tiers = std::get_if<Counter::Tiers>(&counter.value)) {
        std::map<std::string, std::shared_ptr<Teller>> keyed;

        for (const auto& tier : tiers->value) {
            for (const auto& item : tier) {
                keyed.emplace(std::to_string(keyed.size()), item);
            }
        }

        return Counter{Counter::Board{std::move(keyed)}};
    }

    // A blob comes back as it is, so its shared bytes cross both ways.
    if (std::holds_alternative<Counter::Blob>(counter.value)) {
        return counter;
    }

    // A picked value comes back as it is, and a failure comes back with a C++ note.
    if (const auto* pick = std::get_if<Counter::Pick>(&counter.value)) {
        if (pick->value.isSuccess()) {
            return Counter{*pick};
        }

        return Counter{Counter::Pick{polyglue::Result<std::shared_ptr<Teller>, std::string>::failure(pick->value.error() + " in C++")}};
    }

    return Counter{Counter::Closed{}};
}

// Switches every method of a list, so variants cross inside a list.
std::vector<app::ledger::Method> app::ledger::Ledger::methods(std::vector<Method> methods) {
    std::vector<Method> switched;

    for (auto& method : methods) {
        switched.push_back(switchMethod(std::move(method)));
    }

    return switched;
}

// C++ awaits an async operation of a C# exchange passed to it as a reference.
int64_t app::ledger::Ledger::convertWith(std::shared_ptr<Exchange> exchange, int64_t cents) {
    return exchange->convert(cents).get();
}

std::shared_ptr<app::ledger::Exchange> app::ledger::Ledger::forward(std::shared_ptr<Exchange> exchange) {
    return exchange;
}

// C++ owns the caption a C# exchange returns, so it works after the call and through a copy.
std::string app::ledger::Ledger::titledWith(std::shared_ptr<Exchange> exchange) {
    const auto title = exchange->titler("No. ");
    const auto copied = title;
    return title("1") + "," + copied("2");
}

// Passes a C# exchange no caption, then one that frames the title.
std::string app::ledger::Ledger::recaptionedWith(std::shared_ptr<Exchange> exchange) {
    return exchange->recaption("a", std::nullopt) + "," + exchange->recaption("b", [](std::string title) { return "[" + title + "]"; });
}

// C++ reads C# captions inside an envelope, a list and a result, and hands the C# exchange an envelope of C++ captions that it keeps.
std::string app::ledger::Ledger::sealedWith(std::shared_ptr<Exchange> exchange) {
    const auto envelope = exchange->envelope("c");
    const auto captions = exchange->captions({"a", "b"});
    const auto attempted = exchange->attempt("t");
    const auto refused = exchange->attempt("");
    const auto sealed = exchange->seal(Envelope{"cpp", [](std::string title) { return title + "!"; }, std::nullopt});
    const auto read = envelope.caption("x") + (envelope.spare ? (*envelope.spare)("y") : "") + captions[0]("x") + captions[1]("x") + attempted.value()("x");
    return read + sealed + exchange->reseal("z") + (refused.isSuccess() ? "" : "-");
}

// C++ reads C# captions inside a seal and a board, and hands the C# exchange C++ captions in both.
std::string app::ledger::Ledger::stampedSealsWith(std::shared_ptr<Exchange> exchange) {
    const auto sealOf = exchange->sealOf("v");
    const auto* captioned = std::get_if<Seal::Captioned>(&sealOf.value);
    const auto boards = exchange->boards({"m", "n"});
    const auto board = exchange->board({{"b", [](std::string title) { return title + "2"; }}, {"a", [](std::string title) { return title + "1"; }}});
    return (captioned != nullptr ? captioned->value("x") : "") + exchange->stamp(Seal{Seal::Captioned{[](std::string title) { return title + "#"; }}}) + exchange->stamp(Seal{Seal::Plain{"p"}}) + boards.at("m")("x") + boards.at("n")("x") + board;
}

// Hands a C# exchange a survey lambda that receives a C# progress delegate, and a brand lambda that returns a C++ caption.
std::string app::ledger::Ledger::surveyedWith(std::shared_ptr<Exchange> exchange) {
    // clang-format off
    const auto counted = exchange->survey(4, [](int32_t count, Progress progress) {
        int32_t accepted = 0;

        for (int32_t done = 1; done <= count; ++done) {
            accepted += progress(done, count) ? 1 : 0;
        }

        return accepted;
    });
    // clang-format on
    return std::to_string(counted) + "," + exchange->brand([](std::string prefix) { return [prefix](std::string title) { return prefix + title; }; });
}

// A C# exchange asks a C++ callback for a stamp, which C++ carves and C# reads.
std::string app::ledger::Ledger::stampedWith(std::shared_ptr<Exchange> exchange) {
    return exchange->stampWith([](std::string text) { return std::make_shared<CppStamp>(text + "!"); });
}

// Tracks a delivery with a C# exchange, whose async method reports each leg to a C++ callback.
std::string app::ledger::Ledger::trackWith(std::shared_ptr<Exchange> exchange) {
    std::string legs;
    // clang-format off
    const auto done = exchange->track(3, [&legs](std::int32_t leg, std::int32_t) {
        legs += std::to_string(leg);
        return leg < 2;
    }).get();
    // clang-format on
    return std::to_string(done) + ":" + legs;
}

// C++ awaits C# progress callbacks and captions, alone and in a list, and lends a C# exchange an optional progress callback until the operation completes.
std::string app::ledger::Ledger::awaitedWith(std::shared_ptr<Exchange> exchange) {
    const auto pace = exchange->pacing(2).get();
    const auto lineup = exchange->lineup({"a", "b"}).get();
    const auto probed = std::to_string(exchange->probe(4, std::nullopt).get()) + "," + std::to_string(exchange->probe(4, [](std::int32_t done, std::int32_t) { return done % 2 == 1; }).get());
    const auto lined = lineup.size() == 2 && lineup[0]("x") == "ax" && lineup[1]("x") == "bx";
    return std::string(pace(1, 3) && !pace(2, 3) ? "pacing" : "no pacing") + "," + (lined ? "lineup" : "no lineup") + "," + probed;
}

// Reads the attachments a C# exchange streams and names their titles and bytes, so DataRef values cross inside stream items from C#.
std::string app::ledger::Ledger::clipWith(std::shared_ptr<Exchange> exchange) {
    auto clippings = exchange->clippings(2).get().subscribe();
    std::string clipped;

    while (const auto clipping = clippings.next()) {
        clipped += "[" + clipping->title + ":";
        // clang-format off
        clipping->image.read([&](std::span<const std::uint8_t> bytes) {
            for (const auto byte : bytes) {
                clipped += std::to_string(byte);
            }
        });
        // clang-format on
        clipped += "]";
    }

    return clipped;
}

// Hands a C# exchange attachments that hold shared images and names the title and bytes of the attachment it mounts, so DataRef values cross inside async values both ways.
std::string app::ledger::Ledger::mountWith(std::shared_ptr<Exchange> exchange) {
    const std::vector<std::uint8_t> dawn{7};
    const std::vector<std::uint8_t> dusk{8, 9};
    const auto attachment = exchange->mount({Attachment{"dawn", polyglue::DataRef::copy(dawn)}, Attachment{"dusk", polyglue::DataRef::copy(dusk)}}).get();

    if (!attachment) {
        return "none";
    }

    std::string result = attachment->title + ":";
    // clang-format off
    attachment->image.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

// Hands a C# exchange a booth of the teller, awaits the tellers it staffs and greets through each one.
std::string app::ledger::Ledger::staffWith(std::shared_ptr<Exchange> exchange, std::shared_ptr<Teller> teller) {
    const auto tellers = exchange->staff(Booth{std::move(teller), 3}).get();
    std::string greetings;

    for (const auto& staffed : tellers) {
        greetings += (greetings.empty() ? "" : ",") + staffed->greet("Ana");
    }

    return greetings;
}

// Lists the first amounts of a statement, so a named generic instance crosses from C++.
app::ledger::AmountPage app::ledger::Ledger::statement(int32_t count) {
    AmountPage page{{}, count * 10};

    for (int32_t index = 0; index < count; ++index) {
        page.items.push_back(Amount{index, "EUR"});
    }

    return page;
}

// Adds the length of every name to the page total, so an unnamed generic instance crosses from C#.
int32_t app::ledger::Ledger::countNames(Page<std::string> page) {
    for (const auto& name : page.items) {
        page.total += static_cast<int32_t>(name.size());
    }

    return page.total;
}

// Sums the amounts, which C# calls as Balance because the IDL names it with @csharp.name.
int64_t app::ledger::Ledger::total(std::vector<Amount> amounts) {
    int64_t sum = 0;

    for (const auto& amount : amounts) {
        sum += amount.cents;
    }

    return sum;
}

std::shared_ptr<app::ledger::Account> app::ledger::Ledger::loan() {
    return std::make_shared<CppLoan>();
}

std::shared_ptr<app::ledger::Savings> app::ledger::Ledger::savings() {
    return std::make_shared<CppSavings>();
}

// Reads the formal name of a savings account of either language.
std::string app::ledger::Ledger::title(std::shared_ptr<Savings> savings) {
    return savings->name(true);
}

// Casts an account down to savings, so a C# savings account passed as an account keeps its derived view.
std::string app::ledger::Ledger::describe(std::shared_ptr<Account> account) {
    if (auto savings = std::dynamic_pointer_cast<Savings>(account)) {
        return savings->name() + " earned " + std::to_string(savings->earn(100));
    }

    return account->name();
}

std::string app::ledger::Ledger::describeService() {
    return describe(polyglue::ServiceRegistry::get<Account>());
}

std::shared_ptr<app::ledger::SmartWallet> app::ledger::Ledger::smartWallet() {
    return std::make_shared<CppSmartWallet>();
}

std::shared_ptr<app::ledger::Wallet> app::ledger::Ledger::wallet() {
    return smartWallet();
}

bool app::ledger::Ledger::isSmartWallet(std::shared_ptr<Wallet> wallet) {
    return std::dynamic_pointer_cast<SmartWallet>(wallet) != nullptr;
}

int32_t app::ledger::Ledger::walletCards() {
    const auto wallet = std::dynamic_pointer_cast<SmartWallet>(polyglue::ServiceRegistry::get<Wallet>());
    return wallet == nullptr ? -1 : wallet->cards();
}

bool app::ledger::Ledger::isTrust(std::shared_ptr<Account> account) {
    return std::dynamic_pointer_cast<Trust>(account) != nullptr;
}

// Returns a till as a drawer, so C# receives the most derived class its provider supports.
std::shared_ptr<app::ledger::Drawer> app::ledger::Ledger::till() {
    return Till::install();
}

// Opens a branch whose references C# adopts from a field, an optional and a result.
app::ledger::Branch app::ledger::Ledger::branch() {
    return Branch{"main", std::make_shared<CppSavings>(), std::make_shared<CppLoan>(), polyglue::Result<std::shared_ptr<Drawer>, Refusal>::success(Drawer::create())};
}

// Reads every reference a C# branch lends, including an absent loan and a failed drawer.
std::string app::ledger::Ledger::audit(Branch branch) {
    const auto loan = branch.loan.has_value() ? (*branch.loan)->name() : std::string{"none"};
    const auto drawer = branch.drawer.isSuccess() ? std::to_string(branch.drawer.value()->count()) : std::string{"refused"};
    return branch.title + " " + branch.vault->name() + " " + std::to_string(branch.vault->earn(100)) + " " + loan + " " + drawer;
}

// Hands a person's account back as it came, so a reference crosses inside a variant both ways.
app::ledger::Holder app::ledger::Ledger::reach(Holder holder) {
    if (const auto* person = std::get_if<Holder::Person>(&holder.value)) {
        return Holder{Holder::Person{person->value}};
    }

    return Holder{Holder::Person{std::make_shared<CppLoan>()}};
}

// Sends a C++ branch to the C# auditor, which retains its references and returns them with one of its own.
std::string app::ledger::Ledger::inspectBranch() {
    const auto inspected = polyglue::ServiceRegistry::get<Auditor>()->inspect(branch());
    return audit(inspected);
}

// Returns accounts C++ opens, so C# receives a list of references it adopts.
std::vector<std::shared_ptr<app::ledger::Account>> app::ledger::Ledger::accounts() {
    return {std::make_shared<CppLoan>(), std::make_shared<CppSavings>()};
}

// Names every account of a list and a map, so C# lends its own accounts inside collections.
std::string app::ledger::Ledger::roster(std::vector<std::shared_ptr<Account>> accounts, std::map<std::string, std::shared_ptr<Account>> named) {
    std::string text;

    for (const auto& account : accounts) {
        text += account->name() + ",";
    }

    for (const auto& [key, account] : named) {
        text += key + "=" + account->name() + ",";
    }

    return text;
}

// Hands the C# auditor a list of C++ accounts, and names the list it returns, which holds them and an account of its own.
std::string app::ledger::Ledger::rosterTeam() {
    const auto team = polyglue::ServiceRegistry::get<Auditor>()->team(accounts());
    return roster(team, {});
}

std::shared_ptr<app::ledger::Ticker> app::ledger::Ticker::create() {
    return std::make_shared<CppTicker>();
}

std::int32_t app::ledger::Ticker::running() {
    return CppTicker::running();
}

std::shared_ptr<app::ledger::Scanner> app::ledger::Scanner::create() {
    return std::make_shared<CppScanner>();
}

// Lends a C# delegate a receipt to tint and a shared stamp, and reads the print it returns, so buffers reach a C# callback and come back.
std::string app::ledger::Scanner::tint(Tint tint) {
    std::vector<std::uint8_t> receipt{1, 2, 3};
    const std::vector<std::uint8_t> stamp{9};
    const auto printed = tint(receipt, polyglue::DataRef::copy(stamp));
    std::string result = std::to_string(receipt[0]) + std::to_string(receipt[1]) + std::to_string(receipt[2]) + ":";
    // clang-format off
    printed.read([&](std::span<const std::uint8_t> bytes) {
        for (const auto byte : bytes) {
            result += std::to_string(byte);
        }
    });
    // clang-format on
    return result;
}

std::shared_ptr<app::ledger::Scheduler> app::ledger::Scheduler::create() {
    return std::make_shared<CppScheduler>();
}

// Hands C++ functions to the C# auditor: a scoped caption it calls during the call, a retained progress it keeps and a scoped progress it keeps past its call.
std::string app::ledger::Ledger::framed(std::string title) {
    const auto auditor = polyglue::ServiceRegistry::get<Auditor>();
    auditor->follow([](int32_t done, int32_t total) { return done == total; });
    auditor->peek([](int32_t, int32_t) { return true; });
    return auditor->frame(std::move(title), [](std::string text) { return "<" + text + ">"; });
}

// Lends a receipt to the C# auditor, which reads and marks its bytes in place during each call, and archives a shared copy that it hands back.
std::string app::ledger::Ledger::auditReceipt() {
    const auto auditor = polyglue::ServiceRegistry::get<Auditor>();
    std::vector<std::uint8_t> receipt{1, 2, 3, 250};
    const auto weight = auditor->weigh(receipt);
    auditor->mark(receipt);
    auditor->archive(polyglue::DataRef::copy(receipt));
    const auto archived = auditor->archived().bytes();
    return std::to_string(weight) + " " + std::to_string(receipt[0]) + " " + std::to_string(archived.size()) + " " + std::to_string(archived[0]);
}

// Hands the C# auditor shared images inside a record, an optional and a list, and reads the ones it returns the same ways.
std::string app::ledger::Ledger::auditAttachments() {
    const auto auditor = polyglue::ServiceRegistry::get<Auditor>();
    const auto front = polyglue::DataRef::copy(std::vector<std::uint8_t>{1, 2});
    const auto back = polyglue::DataRef::copy(std::vector<std::uint8_t>{3});
    const auto images = auditor->attach(Attachment{"lunch", front}, back);
    const auto chosen = auditor->choose(images);
    const auto empty = auditor->choose({});
    std::string shelved;

    for (const auto& [name, image] : auditor->shelve({{"dawn", polyglue::DataRef::copy(std::vector<std::uint8_t>{5})}, {"dusk", polyglue::DataRef::copy(std::vector<std::uint8_t>{6})}})) {
        shelved += " " + name + ":" + std::to_string(image.bytes().at(0));
    }

    return std::to_string(images.size()) + " " + std::to_string(images[1].bytes().at(0)) + " " + chosen.value().title + " " + std::to_string(chosen.value().image.size()) + " " + (empty.isSuccess() ? "chosen" : "refused") + shelved;
}

// Reads every amount the C# auditor produces into a stream, and names the status of a stream that fails partway.
std::string app::ledger::Ledger::tallied(std::int32_t count) {
    auto amounts = polyglue::ServiceRegistry::get<Auditor>()->tally(count).subscribe();
    std::string read;

    try {
        while (const auto amount = amounts.next()) {
            read += std::to_string(amount->cents) + amount->currency + " ";
        }
    } catch (const polyglue::RuntimeError& error) {
        return read + polyglue_status_name(error.status()) + ": " + error.what();
    }

    return read + "end";
}

// Reads the first amount of a long stream and stops, which cancels the C# producer.
std::string app::ledger::Ledger::tallyFirst() {
    auto amounts = polyglue::ServiceRegistry::get<Auditor>()->tally(1000).subscribe();
    const auto first = amounts.next();
    return std::to_string(first.value().cents);
}

// Returns a record of the rates module, which ledger imports.
app::rates::Rate app::ledger::Ledger::spot(std::string pair) {
    return app::rates::Rate{std::move(pair), 1800, app::rates::Quote::Spot};
}

// Converts through the converter of the rates module.
int64_t app::ledger::Ledger::convert(int64_t cents, app::rates::Rate rate) {
    return app::rates::Converter::create()->convert(cents, std::move(rate));
}

app::rates::Tally<int32_t> app::ledger::Ledger::visit(app::rates::Tally<int32_t> score) {
    return {score.value, score.visits + 1};
}

app::rates::Tally<app::ledger::Amount> app::ledger::Ledger::recount(app::rates::Tally<app::ledger::Amount> tally) {
    return {tally.value, tally.visits + 1};
}

app::rates::Tally<std::shared_ptr<app::rates::RateSource>> app::ledger::Ledger::relay(app::rates::Tally<std::shared_ptr<app::rates::RateSource>> tally) {
    return {tally.value, tally.visits + 1};
}

app::rates::Tally<polyglue::DataRef> app::ledger::Ledger::stamp(app::rates::Tally<polyglue::DataRef> tally) {
    return {tally.value, tally.visits + 1};
}

app::rates::Tally<std::optional<app::ledger::Amount>> app::ledger::Ledger::latest(app::rates::Tally<std::vector<app::ledger::Amount>> history) {
    if (history.value.empty()) {
        return {std::nullopt, history.visits};
    }

    return {history.value.back(), history.visits};
}

std::vector<app::rates::Quote> app::ledger::Ledger::quotes(std::vector<app::rates::Rate> rates) {
    std::vector<app::rates::Quote> quotes;

    for (const auto& rate : rates) {
        quotes.push_back(rate.quote);
    }

    return quotes;
}

// Asks a source of the rates module, which C# implements, for a rate.
int32_t app::ledger::Ledger::ask(std::shared_ptr<app::rates::RateSource> source, std::string pair) {
    return source->current(std::move(pair)).basis;
}

std::shared_ptr<app::ledger::SpotSource> app::ledger::Ledger::spotSource() {
    return std::make_shared<CppSpotSource>();
}

// A source of the rates module casts to the spot source of this module only when its provider advertises it.
int32_t app::ledger::Ledger::spreadOf(std::shared_ptr<app::rates::RateSource> source) {
    const auto spotSource = std::dynamic_pointer_cast<SpotSource>(source);
    return spotSource ? spotSource->spread() : -1;
}

std::shared_ptr<app::rates::RateSource> app::ledger::Ledger::resend(std::shared_ptr<app::rates::RateSource> source) {
    return source;
}

std::shared_ptr<app::ledger::CityBoard> app::ledger::Ledger::keep(std::shared_ptr<CityBoard> board) {
    return board;
}

std::shared_ptr<app::rates::Feed> app::ledger::Ledger::feed() {
    return std::make_shared<CppLiveFeed>();
}

std::string app::ledger::Ledger::openTill(polyglue::WeakRef<Till> till) {
    const auto locked = till.lock();
    return locked ? locked->open() : "gone";
}

app::ledger::Ticket app::ledger::Ledger::ticket(Ticket ticket, Price price) {
    const auto* amount = std::get_if<Price::Fixed>(&price.value);
    ticket.key += amount != nullptr ? std::to_string(amount->value.cents) : "free";
    return ticket;
}

app::ledger::Memo app::ledger::Ledger::memo(Memo memo) {
    return memo;
}

// Describes every field of a receipt, so the defaults C# filled in reach C++ exactly.
std::string app::ledger::Ledger::stamp(Receipt receipt) {
    return receipt.payee + " " + std::to_string(receipt.cents) + " " + receipt.currency + " " + std::to_string(static_cast<int32_t>(receipt.kind)) + " " + receipt.tags.at(0) + " " + std::to_string(receipt.rate) + " " + receipt.note.value_or("none");
}

std::shared_ptr<app::ledger::Drawer> app::ledger::Drawer::create() {
    return std::make_shared<CppDrawer>(2);
}

std::shared_ptr<app::ledger::Till> app::ledger::Till::install() {
    return std::make_shared<CppTill>();
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::create() {
    return std::make_shared<CppBank>();
}

std::shared_ptr<app::ledger::Bank> app::ledger::Bank::shared() {
    static const auto instance = std::make_shared<CppBank>();
    return instance;
}

int32_t app::ledger::Bank::opened() {
    return CppBank::opened();
}

// Audits the amount and finishes the operation, or fails it with a message the caller receives.
void app::ledger::Bank::audit(int64_t cents, polyglue::Completion<std::string> completion) {
    if (cents < 0) {
        (void)completion.fail(polyglue::Status::InvalidArgument, "cents must not be negative");
        return;
    }

    (void)completion.complete("audited " + std::to_string(cents));
}

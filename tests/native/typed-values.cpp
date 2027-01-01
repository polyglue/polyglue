#include <polyglue/abi.h>
#include <polyglue/async.h>
#include <polyglue/bridge.h>
#include <polyglue/error-details.h>
#include <polyglue/service.h>
#include <polyglue/stream.h>
#include <polyglue/value.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace polyglue::test {

#define CHECK(condition)                                                                 \
    do {                                                                                 \
        if (!(condition)) {                                                              \
            std::fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            std::abort();                                                                \
        }                                                                                \
    } while (0)

// The typed functions of C over two value types written by hand: a note that borrows its text and a ticket that its receiver releases.
class TypedValuesTest {
   public:
    static void run() {
        CHECK(polyglue_context_open(nullptr, &context, nullptr) == Status::Ok);
        verifySubmit();
        verifyBind();
        verifyAdopt();
        verifyTake();
        verifyRefusedResult();
        verifyFailure();
        verifyEndWithoutResult();
        verifyCancelWhileTaking();
        verifyStream();
        verifyAbandonedStream();
        verifyKeptMemory();
        verifyWeakObject();
        CHECK(live == 0);
        CHECK(polyglue_context_close(context, nullptr) == Status::Ok && polyglue_context_release(context, nullptr) == Status::Ok);
    }

   private:
    // The C++ value of a note, which counts its instances.
    struct Note {
        explicit Note(std::string content) : text(std::move(content)) { ++live; }
        Note(const Note&) = delete;
        Note& operator=(const Note&) = delete;
        ~Note() { --live; }

        std::string text;
    };

    struct NoteView {
        abi::BytesView text;
    };

    // One started operation, with what its implementation received.
    struct Call {
        abi::Token provider{};
        abi::Token operation{};
        abi::Completion completion{};
        abi::Status launch = Status::Ok;
        bool keeps = false;
    };

    static constexpr abi::AbiHeader table{abi::abiVersion, sizeof(abi::AbiHeader)};
    static constexpr abi::ContractId contract{{71}};

    static inline abi::Token context{};
    static inline abi::Token cancelledByView{};
    static inline int live = 0;

    // Every function the runtime calls enters the runtime again, so a call under a runtime lock never returns.
    static void enterRuntime() {
        abi::ContextCounts counts{};
        counts.header = {abi::abiVersion, sizeof(counts)};
        CHECK(polyglue_context_counts_read(context, &counts, nullptr) == Status::Ok);
    }

    static void POLYGLUE_CALL destroyNote(void* note) {
        enterRuntime();
        const std::unique_ptr<Note> owned(static_cast<Note*>(note));
    }

    static abi::Payload payloadOf(std::unique_ptr<Note> note) { return {note.release(), destroyNote, sizeof(Note)}; }

    static abi::Status POLYGLUE_CALL readNote(const void* view, abi::Payload* value, abi::ErrorDetails** details) {
        const auto text = static_cast<const NoteView*>(view)->text;

        if (text.size == 0) {
            return polyglue_fail(Status::InvalidArgument, polyglue_text("A note needs a text"), details);
        }

        *value = payloadOf(std::make_unique<Note>(std::string(reinterpret_cast<const char*>(text.data), static_cast<std::size_t>(text.size))));
        return Status::Ok;
    }

    static abi::Status POLYGLUE_CALL viewNote(void* value, void* view, abi::Payload* memory, abi::ErrorDetails**) {
        enterRuntime();
        auto held = std::make_unique<Note>(std::move(static_cast<Note*>(value)->text));
        static_cast<NoteView*>(view)->text = polyglue_text(held->text.c_str());
        *memory = payloadOf(std::move(held));
        return Status::Ok;
    }

    static constexpr abi::ValueType notes{{{72}}, sizeof(NoteView), 1, readNote, viewNote};

    static abi::Status POLYGLUE_CALL readTicket(const void* view, abi::Payload* value, abi::ErrorDetails**) {
        *value = {new abi::Token(*static_cast<const abi::Token*>(view)), destroyTicket, sizeof(abi::Token)};
        return Status::Ok;
    }

    static abi::Status POLYGLUE_CALL viewTicket(void* value, void* view, abi::Payload*, abi::ErrorDetails**) {
        *static_cast<abi::Token*>(view) = std::exchange(*static_cast<abi::Token*>(value), {});

        if (cancelledByView.ticket != 0) {
            CHECK(polyglue_async_cancel(cancelledByView, nullptr) == Status::Ok);
        }

        return Status::Ok;
    }

    static void POLYGLUE_CALL destroyTicket(void* value) {
        const std::unique_ptr<abi::Token> owned(static_cast<abi::Token*>(value));
        polyglue_provider_clear(owned.get());
    }

    static constexpr abi::ValueType tickets{{{73}}, sizeof(abi::Token), 0, readTicket, viewTicket};

    static NoteView note(const char* text) { return {polyglue_text(text)}; }

    static std::string_view textOf(abi::BytesView text) { return {reinterpret_cast<const char*>(text.data), static_cast<std::size_t>(text.size)}; }

    static void POLYGLUE_CALL ignore(void*) {}

    static void POLYGLUE_CALL count(void* signals) { ++*static_cast<int*>(signals); }

    static abi::Token provider(void* cookie) {
        const abi::ProviderDescriptor descriptor{{abi::abiVersion, sizeof(abi::ProviderDescriptor)}, contract, &table, cookie, ignore, 0, nullptr};
        abi::Token owner{};
        CHECK(polyglue_provider_create(context, &descriptor, &owner, nullptr) == Status::Ok);
        return owner;
    }

    static abi::Status POLYGLUE_CALL enter(const abi::AsyncInvocation* invocation) {
        auto& call = *static_cast<Call*>(invocation->cookie);
        call.completion = {invocation->completion, invocation->execution, "shop.Cart.note"};

        if (call.keeps) {
            auto memory = payloadOf(std::make_unique<Note>("arguments"));
            CHECK(polyglue_async_execution_keep(invocation->execution, &memory, nullptr) == Status::Ok && memory.data == nullptr);
        }

        return call.launch;
    }

    static void start(Call& call, const abi::ValueType& type) {
        abi::Payload arguments{};
        abi::Token prepared{};
        call.provider = provider(&call);
        CHECK(polyglue_async_prepare(context, call.provider, contract, sizeof(table), type.contract, enter, &arguments, &prepared, nullptr) == Status::Ok);
        CHECK(polyglue_async_start(prepared, &call.operation, nullptr) == Status::Ok);
        CHECK(polyglue_async_prepared_release(prepared, nullptr) == Status::Ok);
    }

    static void release(Call& call) {
        CHECK(polyglue_async_operation_release(call.operation, nullptr) == Status::Ok);
        CHECK(polyglue_provider_release(call.provider, nullptr) == Status::Ok);
    }

    // Both sides of a value of one language.
    static abi::Status bind(abi::Token token, const abi::ValueType* type) {
        const auto reader = polyglue_value_bind(token, abi::valueReader, type, nullptr);
        return reader == Status::Ok ? polyglue_value_bind(token, abi::valueWriter, type, nullptr) : reader;
    }

    static void verifySubmit() {
        abi::Reply reply{&notes, {}};
        abi::ErrorDetails* details = nullptr;
        const auto first = note("first");
        const auto missing = note("");
        CHECK(polyglue_submit(nullptr, &first, sizeof(first), nullptr) == Status::InvalidState);
        CHECK(polyglue_submit(&reply, &first, sizeof(first) - 1, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_submit(&reply, nullptr, sizeof(first), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_submit(&reply, &missing, sizeof(missing), &details) == Status::InvalidArgument && reply.value.data == nullptr);
        CHECK(textOf(polyglue_error_details_message(details)) == "A note needs a text");
        polyglue_error_details_destroy(details);

        CHECK(polyglue_submit(&reply, &first, sizeof(first), nullptr) == Status::Ok && static_cast<const Note*>(reply.value.data)->text == "first");
        CHECK(polyglue_submit(&reply, &first, sizeof(first), nullptr) == Status::InvalidState && live == 1);
        reply.value.destroy(reply.value.data);
        CHECK(live == 0);
    }

    // Only an operation, a completion or a stream has a value, and the type of one never changes.
    static void verifyBind() {
        auto incomplete = notes;
        incomplete.view = nullptr;
        Call call;
        start(call, notes);
        CHECK(polyglue_value_bind(call.operation, 0, &notes, nullptr) == Status::InvalidArgument);
        CHECK(bind(call.operation, nullptr) == Status::InvalidDescriptor);
        CHECK(bind(call.operation, &incomplete) == Status::InvalidDescriptor);
        CHECK(bind(call.provider, &notes) == Status::WrongHandleKind);
        CHECK(bind(call.completion.execution, &notes) == Status::WrongHandleKind);
        CHECK(bind(call.completion.completion, &notes) == Status::Ok);
        CHECK(bind(call.operation, &notes) == Status::Ok);
        CHECK(bind(call.operation, &tickets) == Status::IncompatibleContract);

        const auto finished = call.completion.completion;
        CHECK(polyglue_async_end(call.completion, nullptr) == Status::Ok);
        CHECK(bind(finished, &notes) == Status::StaleHandle);
        release(call);
    }

    static void verifyAdopt() {
        abi::Payload memory = payloadOf(std::make_unique<Note>("adopted"));
        abi::Payload empty{};
        abi::Token owner{};
        auto foreign = context;
        ++foreign.origin[0];
        CHECK(polyglue_value_adopt(context, &empty, &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_value_adopt(foreign, &memory, &owner, nullptr) == Status::InvalidOrigin && memory.data != nullptr && owner.ticket == 0);
        CHECK(polyglue_value_adopt({}, &memory, &owner, nullptr) == Status::StaleHandle && memory.data != nullptr);
        CHECK(polyglue_value_adopt(context, &memory, &owner, nullptr) == Status::Ok && memory.data == nullptr);
        CHECK(polyglue_value_adopt(context, &memory, &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_value_release(owner, nullptr) == Status::Ok && live == 0);
        CHECK(polyglue_value_release(owner, nullptr) == Status::StaleHandle);
    }

    // A refused take leaves the result where it is, and the owner keeps the memory of the result after the operation is gone.
    static void verifyTake() {
        Call call;
        start(call, notes);
        auto sent = std::string("Bring the receipt");
        const auto view = note(sent.c_str());
        NoteView taken{};
        abi::Token owner{};
        CHECK(polyglue_async_complete(call.completion, &view, sizeof(view), nullptr) == Status::InvalidState);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &owner, nullptr) == Status::InvalidState);
        CHECK(bind(call.completion.completion, &notes) == Status::Ok);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &owner, nullptr) == Status::NotReady);

        CHECK(polyglue_async_complete(call.completion, &view, sizeof(view) - 1, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_complete(call.completion, nullptr, sizeof(view), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_complete(call.completion, &view, sizeof(view), nullptr) == Status::Ok);
        CHECK(polyglue_async_complete(call.completion, &view, sizeof(view), nullptr) == Status::InvalidState && live == 1);
        CHECK(polyglue_async_end(call.completion, nullptr) == Status::Ok);
        sent = "Overwritten";

        abi::Token used = context;
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken) + 1, &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_take(call.operation, nullptr, sizeof(taken), &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), nullptr, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &used, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &owner, nullptr) == Status::Ok);

        NoteView again{};
        abi::Token second{};
        CHECK(polyglue_async_take(call.operation, &again, sizeof(again), &second, nullptr) == Status::InvalidState && second.ticket == 0);
        release(call);
        CHECK(live == 1 && textOf(taken.text) == "Bring the receipt");
        CHECK(polyglue_value_release(owner, nullptr) == Status::Ok && live == 0);
    }

    // A result that the type refuses ends the call with that failure, so its caller never waits for another one.
    static void verifyRefusedResult() {
        Call call;
        start(call, notes);
        const auto refused = note("");
        const auto valid = note("too late");
        NoteView taken{};
        abi::Token owner{};
        CHECK(bind(call.completion.completion, &notes) == Status::Ok);
        CHECK(polyglue_async_complete(call.completion, &refused, sizeof(refused), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_complete(call.completion, &valid, sizeof(valid), nullptr) == Status::InvalidState);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &owner, nullptr) == Status::InvalidArgument && owner.ticket == 0);
        CHECK(polyglue_async_end(call.completion, nullptr) == Status::Ok);
        release(call);
        CHECK(live == 0);
    }

    static void verifyFailure() {
        Call call;
        start(call, notes);
        NoteView taken{};
        abi::Token owner{};
        abi::ErrorDetails* details = nullptr;
        CHECK(bind(call.operation, &notes) == Status::Ok);
        CHECK(polyglue_async_fail(call.completion, Status::Ok, polyglue_text("no failure"), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_async_fail(call.completion, Status::ProviderFailed, polyglue_text("The shop is closed"), nullptr) == Status::Ok);
        CHECK(polyglue_async_take(call.operation, &taken, sizeof(taken), &owner, &details) == Status::ProviderFailed);
        CHECK(textOf(polyglue_error_details_operation(details)) == "shop.Cart.note" && textOf(polyglue_error_details_message(details)) == "The shop is closed");
        polyglue_error_details_destroy(details);
        CHECK(polyglue_async_end(call.completion, nullptr) == Status::Ok);
        release(call);
    }

    // The notification of a cancellation needs no destroy function.
    static void verifyEndWithoutResult() {
        Call ended;
        Call cancelled;
        start(ended, notes);
        start(cancelled, notes);
        NoteView taken{};
        abi::Token owner{};
        std::uint8_t stopped = 1;
        int signals = 0;
        abi::Notification notification{&signals, count, nullptr};
        CHECK(bind(ended.operation, &notes) == Status::Ok);
        CHECK(polyglue_async_end(ended.completion, nullptr) == Status::Ok);
        CHECK(polyglue_async_take(ended.operation, &taken, sizeof(taken), &owner, nullptr) == Status::ProviderFailed);
        release(ended);

        CHECK(polyglue_async_cancelled(cancelled.completion, &stopped, nullptr) == Status::Ok && stopped == 0);
        CHECK(polyglue_async_on_cancel(cancelled.completion, &notification, nullptr) == Status::Ok);
        CHECK(polyglue_async_cancel(cancelled.operation, nullptr) == Status::Ok && signals == 1);
        CHECK(polyglue_async_cancelled(cancelled.completion, &stopped, nullptr) == Status::Ok && stopped == 1);
        CHECK(polyglue_async_end(cancelled.completion, nullptr) == Status::Ok);
        release(cancelled);
    }

    // A caller that cancels while it takes a result receives the ticket or nothing, and never an object that nobody releases.
    static void verifyCancelWhileTaking() {
        int cookie = 0;
        Call call;
        start(call, tickets);
        const auto sent = provider(&cookie);
        abi::Token taken{};
        CHECK(bind(call.completion.completion, &tickets) == Status::Ok);
        CHECK(polyglue_async_complete(call.completion, &sent, sizeof(sent), nullptr) == Status::Ok);
        CHECK(polyglue_async_end(call.completion, nullptr) == Status::Ok);

        cancelledByView = call.operation;
        const auto status = polyglue_async_take(call.operation, &taken, sizeof(taken), nullptr, nullptr);
        cancelledByView = {};
        CHECK(status == Status::Ok && polyglue_provider_release(taken, nullptr) == Status::Ok);
        release(call);
    }

    static void verifyStream() {
        abi::Token producer{};
        abi::Token source{};
        abi::Token subscription{};
        abi::Token owner{};
        abi::Token used = context;
        abi::ErrorDetails* details = nullptr;
        const auto item = note("first");
        const auto refused = note("");
        NoteView taken{};
        std::uint8_t present = 0;
        CHECK(polyglue_stream_create(context, 2, &producer, &source, nullptr) == Status::Ok);
        CHECK(polyglue_stream_offer(producer, &item, sizeof(item), nullptr) == Status::NotReady);
        CHECK(bind(source, &notes) == Status::Ok);
        CHECK(polyglue_stream_offer(producer, &item, sizeof(item), nullptr) == Status::NotReady && live == 0);
        CHECK(polyglue_stream_subscribe(source, &subscription, nullptr) == Status::Ok && polyglue_stream_request(subscription, 2, nullptr) == Status::Ok);

        CHECK(polyglue_stream_offer(producer, &item, sizeof(item) - 1, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_offer(producer, &refused, sizeof(refused), nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken), &owner, nullptr) == Status::NotReady);
        CHECK(polyglue_stream_offer(producer, &item, sizeof(item), nullptr) == Status::Ok && live == 1);

        CHECK(polyglue_stream_take(subscription, nullptr, &taken, sizeof(taken), &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken) + 1, &owner, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken), nullptr, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken), &used, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_stream_take(producer, &present, &taken, sizeof(taken), &owner, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken), &owner, nullptr) == Status::Ok && present == 1 && textOf(taken.text) == "first");
        CHECK(polyglue_value_release(owner, nullptr) == Status::Ok && live == 0);

        CHECK(polyglue_error_details_create(Status::ProviderFailed, polyglue_text("shop.Cart.watch"), polyglue_text("provider"), polyglue_text("The shop is closed"), &details) == Status::Ok);
        CHECK(polyglue_stream_fail(producer, details, nullptr) == Status::Ok);
        details = nullptr;
        owner = {};
        CHECK(polyglue_stream_take(subscription, &present, &taken, sizeof(taken), &owner, &details) == Status::ProviderFailed && present == 0 && owner.ticket == 0);
        CHECK(textOf(polyglue_error_details_message(details)) == "The shop is closed");
        polyglue_error_details_destroy(details);

        for (auto* token : {&producer, &source, &subscription}) {
            polyglue_stream_clear(token);
        }
    }

    // A producer whose source is gone, or that ended, learns it from its next offer, also when no reader ever named the type.
    static void verifyAbandonedStream() {
        const auto item = note("unread");

        for (const auto abandoned : {true, false}) {
            abi::Token producer{};
            abi::Token source{};
            CHECK(polyglue_stream_create(context, 2, &producer, &source, nullptr) == Status::Ok);
            CHECK((abandoned ? polyglue_stream_release(source, nullptr) : polyglue_stream_end(producer, Status::Ok, nullptr)) == Status::Ok);
            CHECK(polyglue_stream_offer(producer, &item, sizeof(item), nullptr) == (abandoned ? Status::Cancelled : Status::InvalidState));
            CHECK(polyglue_stream_release(producer, nullptr) == Status::Ok);

            if (!abandoned) {
                CHECK(polyglue_stream_release(source, nullptr) == Status::Ok);
            }
        }
    }

    static void verifyKeptMemory() {
        Call ended;
        ended.keeps = true;
        start(ended, notes);
        auto late = payloadOf(std::make_unique<Note>("late"));
        CHECK(live == 2);
        CHECK(polyglue_async_execution_keep(ended.completion.completion, &late, nullptr) == Status::WrongHandleKind);
        CHECK(polyglue_async_execution_end(ended.completion.execution, nullptr) == Status::Ok && live == 1);
        CHECK(polyglue_async_execution_keep(ended.completion.execution, &late, nullptr) == Status::InvalidState && late.data != nullptr);
        late.destroy(late.data);
        CHECK(polyglue_async_execution_release(ended.completion.execution, nullptr) == Status::Ok);
        CHECK(polyglue_async_completion_release(ended.completion.completion, nullptr) == Status::Ok);
        release(ended);

        Call failed;
        failed.keeps = true;
        failed.launch = Status::ProviderFailed;
        start(failed, notes);
        CHECK(live == 0);
        release(failed);
    }

    // The object of a weak reference is code of the app, so its lock and its destroy function can enter the runtime.
    struct Shelf {
        std::weak_ptr<int> object;
        abi::Status status = Status::Ok;
        int destroys = 0;
    };

    static abi::Status POLYGLUE_CALL lockShelf(void* object, abi::Token* owner, std::uint32_t* present) {
        auto& shelf = *static_cast<Shelf*>(object);
        const auto locked = shelf.object.lock();

        if (locked) {
            *owner = provider(locked.get());
            *present = 1;
        }

        return shelf.status;
    }

    static void POLYGLUE_CALL destroyShelf(void* object) {
        enterRuntime();
        ++static_cast<Shelf*>(object)->destroys;
    }

    static void verifyWeakObject() {
        auto strong = std::make_shared<int>(7);
        Shelf shelf{strong};
        abi::Payload object{&shelf, destroyShelf, sizeof(shelf)};
        abi::Payload empty{};
        abi::Token weak{};
        abi::Token copy{};
        abi::Token owner{};
        abi::ProviderCall call{};
        std::uint32_t present = 0;
        CHECK(polyglue_weak_create(context, &empty, lockShelf, &weak, nullptr) == Status::InvalidArgument);
        CHECK(polyglue_weak_create(context, &object, nullptr, &weak, nullptr) == Status::InvalidArgument && object.data == &shelf);
        CHECK(polyglue_weak_create({}, &object, lockShelf, &weak, nullptr) == Status::StaleHandle && object.data == &shelf);
        CHECK(polyglue_weak_create(context, &object, lockShelf, &weak, nullptr) == Status::Ok && object.data == nullptr);
        CHECK(polyglue_weak_retain(weak, &copy, nullptr) == Status::Ok);

        CHECK(polyglue_weak_upgrade(copy, &owner, &present, nullptr) == Status::Ok && present == 1);
        CHECK(polyglue_provider_enter(owner, contract, sizeof(table), &call, nullptr) == Status::Ok && call.cookie == strong.get());
        CHECK(polyglue_provider_leave(call.pin, nullptr) == Status::Ok && polyglue_provider_release(owner, nullptr) == Status::Ok);
        CHECK(polyglue_weak_release(copy, nullptr) == Status::Ok && shelf.destroys == 0);

        strong.reset();
        CHECK(polyglue_weak_upgrade(weak, &owner, &present, nullptr) == Status::Ok && present == 0 && owner.ticket == 0);
        shelf.status = Status::ProviderFailed;
        CHECK(polyglue_weak_upgrade(weak, &owner, &present, nullptr) == Status::ProviderFailed && present == 0);
        CHECK(polyglue_weak_release(weak, nullptr) == Status::Ok && shelf.destroys == 1);
    }
};

#undef CHECK

}  // namespace polyglue::test

int main() {
    polyglue::test::TypedValuesTest::run();
    return 0;
}

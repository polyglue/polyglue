#include <polyglue/executor.h>
#include <polyglue/service.h>

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <polyglue/dart/attachment.hpp>
#include <polyglue/dart/entry.hpp>
#include <polyglue/dart/isolate-end.hpp>
#include <polyglue/dart/jobs.hpp>
#include <polyglue/dart/vm.hpp>
#include <system_error>
#include <thread>

namespace abi = polyglue::abi;
namespace dart = polyglue::dart;
using polyglue::Status;

extern "C" {

// The version of the functions of this folder, which the Dart files beside them check.
POLYGLUE_WIRE_API std::uint32_t polyglue_dart_abi() {
    return 15;
}

POLYGLUE_WIRE_API void* polyglue_dart_allocate(std::size_t bytes) {
    return std::calloc(1, bytes);
}

POLYGLUE_WIRE_API void polyglue_dart_free(void* storage) {
    std::free(storage);
}

// Each isolate attaches to the process runtime, so closing the attachment clears the services it set. The api is the function table of the Dart VM that runs the isolate.
POLYGLUE_WIRE_API abi::Status polyglue_dart_attach(const void* api, dart::Invoke invoke, dart::Notify notify, dart::Attachment** output, abi::Token* scope) {
    dart::Vm vm;

    if (!dart::Vm::resolve(api, vm)) {
        return Status::IncompatibleAbi;
    }

    if (vm.currentIsolate() == nullptr) {
        return Status::WrongExecutor;
    }

    std::unique_ptr<dart::Attachment> attachment(new (std::nothrow) dart::Attachment(vm, invoke, notify));

    if (!attachment) {
        return Status::ResourceExhausted;
    }

    const abi::Executor executor{{abi::abiVersion, sizeof(abi::Executor)}, attachment.get(), dart::Attachment::isCurrent, dart::Attachment::release};
    abi::Token context{};
    const auto opened = polyglue_runtime_context(&context, nullptr);

    if (opened != Status::Ok) {
        return opened;
    }

    const auto attached = polyglue_context_attach(context, &executor, abi::entryAnyThread, scope, nullptr);

    if (attached != Status::Ok) {
        return attached;
    }

    attachment->adoptScope(*scope);
    *output = attachment.release();
    return Status::Ok;
}

// Runs the calls that other threads queued for the isolate.
POLYGLUE_WIRE_API void polyglue_dart_run(dart::Attachment* attachment) {
    const dart::Entry entry(attachment);
    dart::Jobs::run(*attachment);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_close_services(dart::Attachment* attachment) {
    return dart::IsolateEnd::closeServices(*attachment);
}

POLYGLUE_WIRE_API abi::Status polyglue_dart_detach(dart::Attachment* attachment, std::uint64_t timeoutMilliseconds) {
    std::unique_ptr<dart::Attachment> owned(attachment);
    const auto status = dart::IsolateEnd::detach(owned, timeoutMilliseconds);
    (void)owned.release();
    return status;
}

// A native finalizer calls this when the isolate group of an open attachment ends, as when the app restarts its Dart code. Its calls and streams fail and its implementations leave their slots. Those steps reach other isolates, and the VM forbids that during a finalizer, so one thread runs them after the finalizer returns. Nobody receives a failure here: when the thread cannot start, the attachment stays open.
POLYGLUE_WIRE_API void polyglue_dart_isolate_end(void* attachment) {
    auto* ended = static_cast<dart::Attachment*>(attachment);
    ended->end();

    try {
        std::thread(dart::IsolateEnd::cleanUp, ended).detach();
    } catch (const std::system_error&) {
        return;
    }
}
}

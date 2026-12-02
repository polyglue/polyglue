#include "cpp-tasks.hpp"

#include "cpp-handle.hpp"

#include <memory>
#include <polyglue/runtime-error.hpp>
#include <polyglue/service-registry.hpp>
#include <utility>

std::shared_ptr<objc_tasks::Tasks> objc_tasks::Tasks::shared() {
    static const auto instance = Tasks::wrap(std::make_shared<fixture::CppTasks>());
    return instance;
}

namespace fixture {

void CppTasks::count(objc_tasks::Job job, polyglue::Completion<int32_t> completion) {
    (void)completion.complete(job.size * 2);
}

void CppTasks::echo(objc_tasks::Job job, polyglue::Completion<objc_tasks::Job> completion) {
    job.name += "!";
    job.size += 1;
    (void)completion.complete(job);
}

void CppTasks::reset(polyglue::Completion<void> completion) {
    (void)completion.complete();
}

void CppTasks::find(std::string name, polyglue::Completion<std::optional<std::string>> completion) {
    if (name == "none") {
        (void)completion.complete(std::optional<std::string>());
        return;
    }

    (void)completion.complete(std::optional<std::string>("found " + name));
}

void CppTasks::open(std::string name, polyglue::Completion<std::shared_ptr<objc_tasks::Handle>> completion) {
    std::shared_ptr<objc_tasks::Handle> handle = std::make_shared<CppHandle>("handle " + name);
    (void)completion.complete(std::move(handle));
}

void CppTasks::flag(bool on, polyglue::Completion<bool> completion) {
    (void)completion.complete(!on);
}

void CppTasks::refuse(polyglue::Completion<int32_t> completion) {
    (void)completion.fail(polyglue::Status::InvalidState);
}

int32_t CppTasks::progress(int32_t steps, objc_tasks::Progress report) {
    for (int32_t step = 1; step <= steps; ++step) {
        report(step, steps);
    }

    return steps;
}

void CppTasks::keep(objc_tasks::Progress report) {
    const std::lock_guard lock(storedLock);
    storedReport = std::move(report);
}

int32_t CppTasks::fire(int32_t done) {
    objc_tasks::Progress report;

    {
        const std::lock_guard lock(storedLock);
        report = storedReport;
    }

    report(done, 100);
    return done;
}

// A one-shot block runs once during the call, and a second call is rejected.
int32_t CppTasks::once(objc_tasks::Progress report) {
    report(1, 1);

    try {
        report(2, 1);
    } catch (const polyglue::RuntimeError&) {
        return 1;
    }

    return 0;
}

std::string CppTasks::apply(objc_tasks::Transform transform, std::string text) {
    return transform(std::move(text)) + "|";
}

int32_t CppTasks::visit(std::shared_ptr<objc_tasks::Visitor> visitor) {
    objc_tasks::Step step = [](int32_t index) { return index * 10; };
    return visitor->walk(step, 3);
}

// The Objective-C worker completes on its own queue, and each failure it reports reaches C++ with its status.
int32_t CppTasks::drive() {
    const auto worker = polyglue::ServiceRegistry::get<objc_tasks::Worker>();
    const objc_tasks::Job job{"a", 3};

    if (worker->run(job).get() != 6 || worker->label(job).get() != "label a" || worker->maybe("x").get() != std::optional<std::string>("x?") || worker->maybe("none").get().has_value() || worker->ready(true).get()) {
        return -1;
    }

    try {
        (void)worker->maybe("drop").get();
        return -2;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::ProviderFailed) {
            return -3;
        }
    }

    try {
        worker->reset().get();
        return -4;
    } catch (const polyglue::RuntimeError& error) {
        if (error.status() != polyglue::Status::InvalidState) {
            return -5;
        }
    }

    return 7;
}

}  // namespace fixture

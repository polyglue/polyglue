#include <memory>
#include <optional>
#include <utility>

#include "cpp-downloader.hpp"
#include "cpp-receipt.hpp"

namespace app::callbacks::example {

int64_t CppDownloader::run(int64_t size, app::callbacks::Progress progress) {
    int64_t done = 0;

    while (done < size && progress(done + 1, size)) {
        ++done;
    }

    return done;
}

void CppDownloader::keep(app::callbacks::Progress progress) {
    kept = std::move(progress);
}

bool CppDownloader::fire(int64_t done) {
    return kept(done, done);
}

void CppDownloader::forget() {
    kept = nullptr;
}

// A one-shot label admits one call, so the second call reports InvalidState.
std::string CppDownloader::once(app::callbacks::Label label, std::string text) {
    auto first = label(text);

    try {
        (void)label(text);
        return "invoked twice";
    } catch (const polyglue::RuntimeError& error) {
        return error.status() == polyglue::Status::InvalidState ? first : "unexpected status";
    }
}

void CppDownloader::escape(app::callbacks::Progress progress) {
    escaped = std::move(progress);
}

// A scoped callback kept past its call is stale, so calling it reports the status instead of reaching Swift.
int32_t CppDownloader::late() {
    try {
        (void)escaped(1, 1);
        return 0;
    } catch (const polyglue::RuntimeError& error) {
        return static_cast<int32_t>(error.status());
    }
}

bool CppDownloader::audit(int64_t total, app::callbacks::Inspect inspect) {
    return inspect(std::make_shared<CppReceipt>(total));
}

int64_t CppDownloader::settle(int64_t total, app::callbacks::Issue issue) {
    return issue(total)->total();
}

int64_t CppDownloader::maybe(int64_t count, std::optional<app::callbacks::Progress> progress) {
    if (!progress) {
        return -1;
    }

    int64_t accepted = 0;

    for (int64_t done = 1; done <= count; ++done) {
        accepted += (*progress)(done, count) ? 1 : 0;
    }

    return accepted;
}

int64_t CppDownloader::survey(int64_t size, app::callbacks::Survey survey) {
    return survey(size, [](int64_t done, int64_t total) { return done < total; });
}

std::string CppDownloader::brand(app::callbacks::Brand brand) {
    const auto label = brand("#");
    return label("a") + label("b");
}

std::string CppDownloader::wrap(app::callbacks::Parcel parcel) {
    const auto wrapped = parcel.label("a") + (parcel.spare ? (*parcel.spare)("b") : "");
    storedParcel = std::move(parcel);
    return wrapped;
}

std::string CppDownloader::rewrap(std::string text) {
    return storedParcel ? storedParcel->label(text) : "";
}

app::callbacks::Parcel CppDownloader::parcel(std::string prefix) {
    return app::callbacks::Parcel{"cpp", [prefix](std::string value) { return prefix + value; }, [](std::string value) { return value + "?"; }};
}

std::string CppDownloader::tally(std::vector<app::callbacks::Label> labels) {
    std::string tallied;

    for (const auto& label : labels) {
        tallied += label("x");
    }

    return tallied;
}

std::vector<app::callbacks::Label> CppDownloader::labels(std::vector<std::string> prefixes) {
    std::vector<app::callbacks::Label> labels;

    for (const auto& prefix : prefixes) {
        labels.push_back([prefix](std::string value) { return prefix + value; });
    }

    return labels;
}

polyglue::Result<app::callbacks::Label, app::callbacks::Refusal> CppDownloader::attempt(std::string prefix) {
    if (prefix.empty()) {
        return polyglue::Result<app::callbacks::Label, app::callbacks::Refusal>::failure(app::callbacks::Refusal::Closed);
    }

    return polyglue::Result<app::callbacks::Label, app::callbacks::Refusal>::success([prefix](std::string value) { return prefix + value; });
}

app::callbacks::Progress CppDownloader::pacer(int64_t step) {
    return [step](int64_t done, int64_t total) { return done + step <= total; };
}

}  // namespace app::callbacks::example

std::shared_ptr<app::callbacks::Downloader> app::callbacks::Downloader::create() {
    return std::make_shared<app::callbacks::example::CppDownloader>();
}

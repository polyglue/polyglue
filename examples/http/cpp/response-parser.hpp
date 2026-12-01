#ifndef SAMPLE_HTTP_RESPONSE_PARSER_HPP
#define SAMPLE_HTTP_RESPONSE_PARSER_HPP

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <polyglue-native.hpp>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sample::http {

// Parses an HTTP/1.1 response that arrives in arbitrary pieces. It keeps repeated header fields, follows Content-Length, chunked encoding or end of stream, and checks every length against the budget before it grows the body.
class ResponseParser {
   public:
    enum class Progress { More,
                          Done,
                          Invalid,
                          TooLarge };

    explicit ResponseParser(std::size_t budget) : storedBudget(budget) {}

    std::int32_t status = 0;
    std::vector<HttpHeader> headers;
    std::vector<std::uint8_t> body;

    Progress feed(std::span<const std::uint8_t> bytes) {
        pending.append(reinterpret_cast<const char*>(bytes.data()), bytes.size());
        return advance();
    }

    // The peer closed the connection. That only ends a response whose length is the rest of the stream.
    Progress finish() {
        if (stage == Stage::UntilClose) {
            stage = Stage::Done;
            return Progress::Done;
        }

        return stage == Stage::Done ? Progress::Done : Progress::Invalid;
    }

   private:
    enum class Stage { Head,
                       Length,
                       ChunkSize,
                       ChunkData,
                       Trailer,
                       UntilClose,
                       Done };

    static constexpr std::size_t headLimit = 64 * 1024;

    Progress advance() {
        while (true) {
            const auto progress = step();

            if (progress != Progress::More || !moved) {
                return progress;
            }
        }
    }

    Progress step() {
        moved = false;

        switch (stage) {
            case Stage::Head:
                return head();
            case Stage::Length:
                return length();
            case Stage::ChunkSize:
                return chunkSize();
            case Stage::ChunkData:
                return chunkData();
            case Stage::Trailer:
                return trailer();
            case Stage::UntilClose:
                return take(pending.size(), Stage::UntilClose) ? Progress::More : Progress::TooLarge;
            case Stage::Done:
                return pending.empty() ? Progress::Done : Progress::Invalid;
        }

        return Progress::Invalid;
    }

    Progress head() {
        const auto end = pending.find("\r\n\r\n");

        if (end == std::string::npos) {
            return pending.size() > headLimit ? Progress::TooLarge : Progress::More;
        }

        const std::string_view text(pending.data(), end);
        const auto lineEnd = text.find("\r\n");
        const auto statusLine = text.substr(0, lineEnd);

        if (!statusLine.starts_with("HTTP/1.") || statusLine.size() < 12 || !digits(statusLine.substr(9, 3), status)) {
            return Progress::Invalid;
        }

        auto rest = lineEnd == std::string_view::npos ? std::string_view{} : text.substr(lineEnd + 2);
        bool chunked = false;
        bool sized = false;

        while (!rest.empty()) {
            const auto next = rest.find("\r\n");
            const auto line = rest.substr(0, next);
            rest = next == std::string_view::npos ? std::string_view{} : rest.substr(next + 2);
            const auto colon = line.find(':');

            if (colon == std::string_view::npos || colon == 0) {
                return Progress::Invalid;
            }

            const auto name = line.substr(0, colon);
            const auto value = trim(line.substr(colon + 1));
            headers.push_back(HttpHeader{std::string(name), std::string(value)});

            if (named(name, "content-length")) {
                if (sized || !digits(value, remaining)) {
                    return Progress::Invalid;
                }

                sized = true;
            }

            if (named(name, "transfer-encoding")) {
                chunked = named(value, "chunked");
            }
        }

        pending.erase(0, end + 4);
        moved = true;

        if (chunked) {
            stage = Stage::ChunkSize;
            return Progress::More;
        }

        if (sized) {
            if (remaining > storedBudget) {
                return Progress::TooLarge;
            }

            body.reserve(static_cast<std::size_t>(remaining));
            stage = remaining == 0 ? Stage::Done : Stage::Length;
            return stage == Stage::Done && pending.empty() ? Progress::Done : Progress::More;
        }

        stage = Stage::UntilClose;
        return Progress::More;
    }

    Progress length() {
        const auto count = static_cast<std::size_t>(std::min<std::uint64_t>(remaining, pending.size()));

        if (!take(count, Stage::Length)) {
            return Progress::TooLarge;
        }

        remaining -= count;

        if (remaining == 0) {
            stage = Stage::Done;
            moved = true;
            return pending.empty() ? Progress::Done : Progress::Invalid;
        }

        return Progress::More;
    }

    Progress chunkSize() {
        const auto end = pending.find("\r\n");

        if (end == std::string::npos) {
            return pending.size() > headLimit ? Progress::Invalid : Progress::More;
        }

        const auto line = std::string_view(pending).substr(0, end);
        const auto size = line.substr(0, line.find(';'));
        const auto parsed = std::from_chars(size.data(), size.data() + size.size(), remaining, 16);

        if (size.empty() || parsed.ec != std::errc{} || parsed.ptr != size.data() + size.size()) {
            return Progress::Invalid;
        }

        if (remaining > storedBudget - body.size()) {
            return Progress::TooLarge;
        }

        pending.erase(0, end + 2);
        stage = remaining == 0 ? Stage::Trailer : Stage::ChunkData;
        moved = true;
        return Progress::More;
    }

    Progress chunkData() {
        if (pending.size() < remaining + 2) {
            return Progress::More;
        }

        if (pending.compare(static_cast<std::size_t>(remaining), 2, "\r\n") != 0) {
            return Progress::Invalid;
        }

        take(static_cast<std::size_t>(remaining), Stage::ChunkData);
        pending.erase(0, 2);
        stage = Stage::ChunkSize;
        moved = true;
        return Progress::More;
    }

    Progress trailer() {
        const auto end = pending.find("\r\n");

        if (end == std::string::npos) {
            return Progress::More;
        }

        pending.erase(0, end + 2);
        moved = true;

        if (end == 0) {
            stage = Stage::Done;
            return pending.empty() ? Progress::Done : Progress::Invalid;
        }

        return Progress::More;
    }

    bool take(std::size_t count, Stage next) {
        if (count > storedBudget - body.size()) {
            return false;
        }

        body.insert(body.end(), pending.begin(), pending.begin() + static_cast<std::ptrdiff_t>(count));
        pending.erase(0, count);
        stage = next;
        moved = moved || count != 0;
        return true;
    }

    template <typename Number>
    static bool digits(std::string_view text, Number& value) {
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
        return !text.empty() && parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
    }

    static std::string_view trim(std::string_view text) {
        while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) {
            text.remove_prefix(1);
        }

        while (!text.empty() && (text.back() == ' ' || text.back() == '\t')) {
            text.remove_suffix(1);
        }

        return text;
    }

    // Header names match without regard to ASCII case, which is the HTTP rule, not the IDL string rule.
    static bool named(std::string_view text, std::string_view expected) {
        if (text.size() != expected.size()) {
            return false;
        }

        for (std::size_t index = 0; index < text.size(); ++index) {
            const auto character = text[index] >= 'A' && text[index] <= 'Z' ? static_cast<char>(text[index] - 'A' + 'a') : text[index];

            if (character != expected[index]) {
                return false;
            }
        }

        return true;
    }

    std::size_t storedBudget;
    std::string pending;
    Stage stage = Stage::Head;
    std::uint64_t remaining = 0;
    bool moved = false;
};

}  // namespace sample::http

#endif

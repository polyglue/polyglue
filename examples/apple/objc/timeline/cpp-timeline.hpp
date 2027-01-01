#pragma once

#include <timeline/Admission.hpp>
#include <timeline/Agenda.hpp>
#include <timeline/Alarm.hpp>
#include <timeline/Crowd.hpp>
#include <timeline/Entry.hpp>
#include <timeline/Event.hpp>
#include <timeline/Flag.hpp>
#include <timeline/Guest.hpp>
#include <timeline/Host.hpp>
#include <timeline/Mark.hpp>
#include <timeline/Mood.hpp>
#include <timeline/Mount.hpp>
#include <timeline/Pass.hpp>
#include <timeline/Point.hpp>
#include <timeline/Proof.hpp>
#include <timeline/Reading.hpp>
#include <timeline/Retoucher.hpp>
#include <timeline/Sheet.hpp>
#include <timeline/Shift.hpp>
#include <timeline/Timeline.hpp>
#include <timeline/Tint.hpp>
#include <timeline/Verdict.hpp>
#include <timeline/Watch.hpp>

#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace timeline::fixture {

// The C++ timeline that Objective-C creates through Timeline.create(). It is a provider because it completes an async operation.
class CppTimeline final : public Timeline {
   public:
    using Members = decltype(std::declval<Timeline&>().members(std::declval<Crowd>()));
    using Crowds = decltype(std::declval<Timeline&>().crowds(std::declval<Crowd>()));
    using Laps = decltype(std::declval<Timeline&>().laps(std::chrono::nanoseconds{}, 0));

    CppTimeline() = default;
    CppTimeline(const CppTimeline&) = delete;
    CppTimeline& operator=(const CppTimeline&) = delete;
    ~CppTimeline() override;

    std::shared_ptr<Host> invite(std::string name) override;
    Admission admit(Admission admission) override;
    Entry echo(Entry entry) override;
    Sheet echoSheet(Sheet sheet) override;
    Reading echoReading(Reading reading) override;
    Flag flip(Flag flag) override;
    std::optional<Entry> maybe(std::optional<Entry> entry) override;
    std::chrono::year_month_day nextDay(std::chrono::year_month_day day) override;
    std::chrono::sys_time<std::chrono::microseconds> shift(std::chrono::sys_time<std::chrono::microseconds> at, std::chrono::nanoseconds by) override;
    std::chrono::nanoseconds span(std::chrono::sys_time<std::chrono::microseconds> from, std::chrono::sys_time<std::chrono::microseconds> to) override;
    Shift echoShift(Shift shift) override;
    Mark echoMark(Mark mark) override;
    std::chrono::microseconds snooze(std::chrono::microseconds at, std::chrono::nanoseconds by) override;
    ::polyglue::Result<std::chrono::nanoseconds, std::chrono::microseconds> pause(std::chrono::microseconds at, std::chrono::nanoseconds by) override;
    std::optional<std::chrono::nanoseconds> twice(std::optional<std::chrono::nanoseconds> lasting) override;
    std::chrono::nanoseconds ring(Alarm alarm, std::chrono::microseconds at, std::chrono::nanoseconds after) override;
    std::chrono::microseconds follow(std::shared_ptr<Guest> guest, std::chrono::microseconds at) override;
    void remaining(std::chrono::microseconds at, std::chrono::nanoseconds limit, ::polyglue::Completion<std::chrono::nanoseconds> completion) override;
    Laps laps(std::chrono::nanoseconds lap, int32_t count) override;
    ::polyglue::Uuid newest(std::set<::polyglue::Uuid> ids, ::polyglue::Uuid latest) override;
    Event describe(Event event) override;
    Entry visit(std::shared_ptr<Guest> guest, Event event) override;
    Agenda reverse(Agenda agenda) override;
    Agenda consult(std::shared_ptr<Guest> guest, Agenda agenda) override;
    Verdict review(Verdict verdict) override;
    std::vector<::polyglue::Result<int64_t, Mood>> repeat(std::optional<::polyglue::Result<int64_t, Mood>> step) override;
    std::optional<::polyglue::Result<int32_t, Mood>> pick(std::optional<::polyglue::Result<int32_t, Mood>> score) override;
    std::string settle(::polyglue::Result<void, Point> done) override;
    Verdict ask(std::shared_ptr<Guest> guest, Verdict verdict) override;
    std::string retouch(std::shared_ptr<Retoucher> retoucher) override;
    std::string tint(Tint tint) override;
    std::string developWith(std::shared_ptr<Retoucher> retoucher) override;
    std::string mountWith(std::shared_ptr<Retoucher> retoucher) override;
    std::string frame(std::shared_ptr<Retoucher> retoucher, Mount mount) override;
    std::string collect(std::shared_ptr<Retoucher> retoucher) override;
    std::string catalog(std::shared_ptr<Retoucher> retoucher) override;
    std::map<std::string, ::polyglue::DataRef> albumOf(::polyglue::DataRef photo) override;
    std::vector<::polyglue::DataRef> bundlePhotos(Proof proof, std::optional<::polyglue::DataRef> extra) override;
    ::polyglue::Result<::polyglue::DataRef, std::string> choosePhoto(std::optional<::polyglue::DataRef> photo) override;
    void develop(::polyglue::DataRef photo, ::polyglue::Completion<::polyglue::DataRef> completion) override;
    void album(Proof proof, ::polyglue::Completion<std::vector<Proof>> completion) override;
    void seat(std::vector<Pass> passes, ::polyglue::Completion<std::optional<Pass>> completion) override;
    std::string greetWith(std::shared_ptr<Retoucher> retoucher) override;
    decltype(std::declval<Retoucher&>().proofs()) relayProofs(std::shared_ptr<Retoucher> retoucher) override;
    void remember(::polyglue::WeakRef<Host> host) override;
    ::polyglue::WeakRef<Host> recall() override;
    Watch rewatch(Watch watch) override;
    Watch relayWatch(std::shared_ptr<Retoucher> retoucher, Watch watch) override;
    std::vector<::polyglue::WeakRef<Host>> roster(std::shared_ptr<Retoucher> retoucher, std::vector<::polyglue::WeakRef<Host>> hosts, std::map<std::string, ::polyglue::WeakRef<Host>> named) override;
    ::polyglue::Result<::polyglue::WeakRef<Host>, std::string> occupant(std::map<std::string, ::polyglue::WeakRef<Host>> named, std::string name) override;
    Crowd regroup(Crowd crowd) override;
    Crowd relayCrowd(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override;
    void noticeLater(::polyglue::WeakRef<Host> host, ::polyglue::Completion<::polyglue::WeakRef<Host>> completion) override;
    void regroupLater(::polyglue::WeakRef<Host> lead, Crowd crowd, ::polyglue::Completion<Crowd> completion) override;
    void relayLater(std::shared_ptr<Retoucher> retoucher, ::polyglue::WeakRef<Host> lead, Crowd crowd, ::polyglue::Completion<Crowd> completion) override;
    Members members(Crowd crowd) override;
    Crowds crowds(Crowd crowd) override;
    Members relayMembers(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override;
    Crowds relayCrowds(std::shared_ptr<Retoucher> retoucher, Crowd crowd) override;

   private:
    ::polyglue::WeakRef<Host> storedRemembered;
    std::mutex storedMutex;
    std::vector<std::thread> storedWorkers;
};

}  // namespace timeline::fixture

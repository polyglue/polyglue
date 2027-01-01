from pairs.stamp_partner import StampPartner
from polyglue_support.status import PolyGlueStatus
from python_recorder import PythonRecorder
from python_stamp_cases import PythonStampCases


# Calls every operation of a stamp partner from Python and records each passed case.
class PythonStampConsumer:
    def __init__(self, partner: StampPartner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    def verify(self) -> None:
        partner = self.partner
        self.recorder.run(PythonStampCases.DATES, partner.next_date, partner.echo_date)
        self.recorder.run(PythonStampCases.TIMES, partner.next_time, partner.echo_time)
        self.recorder.run(PythonStampCases.TIMESTAMPS, partner.next_timestamp, partner.echo_timestamp)
        self.recorder.run(PythonStampCases.DURATIONS, partner.next_duration, partner.echo_duration)
        self.recorder.run(PythonStampCases.UUIDS, partner.next_uuid, partner.echo_uuid)
        self.recorder.run(PythonStampCases.LEVELS, partner.next_level, partner.echo_level)
        self.recorder.run(PythonStampCases.ACCESSES, partner.next_access, partner.echo_access)
        self.verify_badges()
        self.verify_rejections()

    # Enums and flags travel as record fields and inside list elements.
    def verify_badges(self) -> None:
        low, high = (badge for _, badge in PythonStampCases.BADGES)
        fields = self.partner.next_badge(low) == high
        elements = tuple(self.partner.reversed_badges((low, low, high))) == (high, low, low)
        self.recorder.require(fields and elements, "named-types.enum.members", "record-and-collection")
        self.recorder.require(fields and elements, "named-types.flags.combined", "record-and-collection")

    # Python cannot build a date outside its range or an unknown enum or flags value, and a provider that returns one fails its call.
    def verify_rejections(self) -> None:
        sent_date = self.recorder.refuses(PythonStampCases.distant_date)
        self.recorder.require(sent_date and self.recorder.failure(self.partner.distant_date) != PolyGlueStatus.OK, "time-uuid.date.out-of-range", "invalid-values")
        built_level = self.recorder.refuses(PythonStampCases.unknown_level)
        self.recorder.require(built_level and self.recorder.failure(self.partner.unknown_level) != PolyGlueStatus.OK, "named-types.enum.unknown-value", "invalid-values")
        built_access = self.recorder.refuses(PythonStampCases.unknown_access)
        self.recorder.require(built_access and self.recorder.failure(self.partner.unknown_access) != PolyGlueStatus.OK, "named-types.flags.unknown-bits", "invalid-values")

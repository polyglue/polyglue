import asyncio

from pairs.buffer_partner import BufferPartner
from pairs.roster import Roster
from polyglue_support.data import PolyGlueData
from polyglue_support.status import PolyGlueStatus
from python_bytes import PythonBytes
from python_recorder import PythonRecorder


# Lends and shares bytes with a partner from Python and records each passed case.
class PythonBufferConsumer:
    def __init__(self, partner: BufferPartner, provider: str) -> None:
        self.partner = partner
        self.recorder = PythonRecorder(provider)

    async def verify(self) -> None:
        self.verify_views()
        await self.verify_retention()
        self.verify_copies()
        self.verify_release()

    def verify_views(self) -> None:
        data = PythonBytes.create(3, 100)
        self.require_borrowed(self.partner.checksum(data) == 5250, "data-view.scoped-view")
        self.require_borrowed(not self.partner.reads_old_view(), "data-view.rejected-escape")
        self.partner.advance(data)
        advanced = PythonBytes.are(data, 4, 100)
        part = data.slice(0, 4)
        refused = self.recorder.failure(lambda: self.partner.advance(data)) == PolyGlueStatus.INVALID_STATE and PythonBytes.are(data, 4, 100)
        part.release()
        self.partner.advance(data)
        self.require_borrowed(advanced and refused and PythonBytes.are(data, 5, 100), "mutable-data-view.mutation-exclusivity")

    # The call takes its own reference when its task starts, so the caller releases the bytes while it runs.
    async def verify_retention(self) -> None:
        data = PythonBytes.create(3, 100)
        total = asyncio.create_task(self.partner.sum_when_open(data))
        await asyncio.sleep(0)
        data.release()
        self.partner.open()
        self.require_owned(await total == 5250, "async-retention")
        whole = PythonBytes.create(3, 100)
        self.partner.keep_slice(whole, 10, 20)
        whole.release()
        self.require_owned(PythonBytes.are(self.partner.kept(), 13, 20), "retained-slice")
        self.partner.drop()

    def verify_copies(self) -> None:
        data = PythonBytes.create(3, 100)
        before, _ = PolyGlueData.copy_count()
        self.partner.keep(data)
        returned = self.partner.kept()
        shared, _ = PolyGlueData.copy_count()
        copy = PolyGlueData.copy(PythonBytes.count(7, 3))
        after, _ = PolyGlueData.copy_count()
        self.require_owned(shared == before and after == before + 1 and PythonBytes.are(returned, 3, 100) and PythonBytes.are(copy, 7, 3), "copy-count")
        self.partner.drop()

    def verify_release(self) -> None:
        created = self.partner.create(40, 16)
        data = PythonBytes.create(3, 100)
        self.partner.keep(data)
        shared = self.recorder.failure(lambda: data.write(PythonBytes.count(60, 100)))
        self.partner.drop()
        data.write(PythonBytes.count(60, 100))
        self.require_owned(PythonBytes.are(created, 40, 16) and shared == PolyGlueStatus.INVALID_STATE and PythonBytes.are(data, 60, 100), "owner-release")
        before = Roster.freed_count()
        tracked = Roster.tracked_data()
        self.partner.keep(tracked)
        tracked.release()
        held = Roster.freed_count() == before
        self.partner.drop()
        self.require_owned(held and Roster.freed_count() == before + 1, "teardown")

    def require_borrowed(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"buffers.{name}", "borrowed-data")

    def require_owned(self, condition: bool, name: str) -> None:
        self.recorder.require(condition, f"buffers.data-ref.{name}", "owned-data")

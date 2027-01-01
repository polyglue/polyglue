import asyncio
import gc

from pairs.clerk import Clerk
from pairs.roster import Roster
from polyglue_support.error import PolyGlueError
from polyglue_support.services import ServiceRegistry
from polyglue_support.status import PolyGlueStatus
from python_buffer_consumer import PythonBufferConsumer
from python_buffer_partner import PythonBufferPartner
from python_clerk import PythonClerk
from python_consumer import PythonConsumer
from python_flow_consumer import PythonFlowConsumer
from python_flow_partner import PythonFlowPartner
from python_loop import PythonLoop
from python_model_consumer import PythonModelConsumer
from python_model_partner import PythonModelPartner
from python_object_consumer import PythonObjectConsumer
from python_object_partner import PythonObjectPartner
from python_partner import PythonPartner
from python_recorder import PythonRecorder
from python_slot_consumer import PythonSlotConsumer
from python_slot_partner import PythonSlotPartner
from python_stamp_consumer import PythonStampConsumer
from python_stamp_partner import PythonStampPartner
from python_travel_consumer import PythonTravelConsumer
from python_travel_partner import PythonTravelPartner


# Python as one host of the process. The C++ host calls each action with the name of a host and reads whether it is done.
class PythonHost:
    loop = PythonLoop()
    met: Clerk | None = None

    @staticmethod
    def join(host: str) -> bool:
        Roster.join(host, PythonPartner())
        Roster.join_stamps(host, PythonStampPartner())
        Roster.join_models(host, PythonModelPartner())
        Roster.join_objects(host, PythonObjectPartner())
        Roster.join_slots(host, PythonSlotPartner())
        PythonHost.loop.run(PythonHost.join_async(host))
        return True

    # These partners have async operations, so they join on the event loop that runs them.
    @staticmethod
    async def join_async(host: str) -> None:
        Roster.join_flows(host, PythonFlowPartner())
        Roster.join_buffers(host, PythonBufferPartner())
        Roster.join_travels(host, PythonTravelPartner())

    @staticmethod
    def verify(provider: str) -> bool:
        PythonConsumer(Roster.find(provider), provider).verify()
        PythonStampConsumer(Roster.find_stamps(provider), provider).verify()
        PythonModelConsumer(Roster.find_models(provider), provider).verify()
        PythonObjectConsumer(Roster.find_objects(provider), provider).verify()
        PythonSlotConsumer(Roster.find_slots(provider), provider).verify()
        asyncio.run(PythonHost.verify_async(provider))
        return True

    @staticmethod
    async def verify_async(provider: str) -> None:
        await PythonFlowConsumer(Roster.find_flows(provider), provider).verify()
        await PythonBufferConsumer(Roster.find_buffers(provider), provider).verify()
        await PythonTravelConsumer(Roster.find_travels(provider), provider).verify()

    @staticmethod
    def attach(host: str) -> bool:
        ServiceRegistry.set(Clerk, PythonClerk(9))
        return ServiceRegistry.get(Clerk).name() == f"{host}:9"

    # Releases the references of the consumers that ended, so their hosts can release the objects.
    @staticmethod
    def collect(host: str) -> bool:
        gc.collect()
        return True

    # Reports whether Python left the process runtime. Another host can still hold a Python object for a moment.
    @staticmethod
    def detach(host: str) -> bool:
        try:
            ServiceRegistry.close(100)
        except PolyGlueError as error:
            if error.status != PolyGlueStatus.DRAIN_PENDING:
                raise

            return False

        return True

    # Calls the clerk of a host before it detaches, and miss finds the slot empty after that.
    @staticmethod
    def meet(provider: str) -> bool:
        PythonHost.met = ServiceRegistry.get(Clerk)
        return PythonHost.met.name() == f"{provider}:9"

    @staticmethod
    def miss(provider: str) -> bool:
        clerk = PythonHost.met
        PythonHost.met = None
        PythonRecorder(provider).require(clerk is not None and PythonSlotConsumer.is_empty(clerk), "services.slot.host-detach", "input-output")
        return True

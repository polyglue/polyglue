import asyncio

from atelier.tea_kettle import TeaKettle


# A Python tea kettle. Passed or stored as a kettle, it still binds as a tea kettle, so C++ casts it down.
class PythonTeaKettle(TeaKettle):
    async def boil(self, cups: int) -> int:
        await asyncio.sleep(0)
        return cups * 3

    async def whistle(self) -> str:
        return "lit"

    def spouts(self) -> int:
        return 2

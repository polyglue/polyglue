import asyncio

from atelier.postman import Postman


# The app's postman, which the generated code creates on the first call through the empty postman slot.
class PythonPostman(Postman):
    async def post(self, letter: str) -> str:
        await asyncio.sleep(0)
        return f"{letter} posted"

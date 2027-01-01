from atelier.palette import Palette


# A Python palette is a tool, a synchronous interface, so it answers its name at once and mixes asynchronously.
class PythonPalette(Palette):
    def name(self) -> str:
        return "palette"

    async def mix(self) -> str:
        return "ochre"

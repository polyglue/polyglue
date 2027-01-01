from collections.abc import AsyncIterator

from atelier.film_lab import FilmLab
from atelier.reel import Reel
from atelier_film import Film
from atelier_pencil import PythonPencil


class PythonFilmLab(FilmLab):
    async def reels(self) -> AsyncIterator[Reel]:
        yield Reel("day", Film(bytes([1, 2])), PythonPencil())
        yield Reel("night", Film(bytes([3, 4])), PythonPencil())

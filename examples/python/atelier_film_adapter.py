from atelier.film_value import FilmValue
from atelier_film import Film
from polyglue_support.data import PolyGlueData


# Copies a film into new shared bytes that only the representation owns, and refuses a film whose first grain is blank when it comes back.
class FilmAdapter:
    @staticmethod
    def to_representation(film: Film) -> FilmValue:
        return FilmValue(PolyGlueData.copy(film.grains))

    @staticmethod
    def from_representation(value: FilmValue) -> Film:
        grains = value.photo.to_bytes()

        if grains.startswith(b"\x00"):
            raise ValueError("The film is blank")

        return Film(grains)

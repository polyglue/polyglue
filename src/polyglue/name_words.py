from collections.abc import Callable
from dataclasses import dataclass

DEFAULT_ACRONYMS = ("HTTP", "URL", "UUID", "ID", "GPU", "XML", "JSON", "API", "RGBA", "IPv6")


# One casing resolver for every generated name. It splits a name into lowercase words at underscores, case changes and digit runs, matching the longest dictionary acronym at a word start, and renders the words in a case so that resolving a resolved name again gives the same name.
@dataclass(frozen=True, slots=True)
class NameWords:
    acronyms: tuple[str, ...] = DEFAULT_ACRONYMS

    def split(self, name: str) -> list[str]:
        words = []

        for part in name.split("_"):
            index = 0

            while index < len(part):
                # A character that is neither a letter nor a digit, such as the brackets of a generic name, separates words like an underscore.
                if not part[index].isalnum():
                    index += 1
                    continue

                end = self.acronym_end(part, index) or NameWords.word_end(part, index)
                words.append(part[index:end].lower())
                index = end

        return words

    # Adjacent words can lose their boundary in PascalCase or camelCase, as with the one-letter words a and b in AB. Rendering the words of the first rendering again gives a name that splits back into its own words, so resolving a resolved name changes nothing.
    def resolve(self, name: str, case: str) -> str:
        rendered = NameWords.render(self.split(name), case)
        return NameWords.render(self.split(rendered), case)

    def acronym_end(self, part: str, index: int) -> int | None:
        for acronym in sorted(self.acronyms, key=lambda item: (-len(item), item)):
            end = index + len(acronym)
            matched = part[index:end]

            if matched.lower() == acronym.lower() and NameWords.acronym_boundary(part, matched, end):
                return end

        return None

    @staticmethod
    def acronym_boundary(part: str, matched: str, end: int) -> bool:
        if end == len(part):
            return True

        following = part[end]

        if following.isdigit():
            return not matched[-1].isdigit()

        if following.islower():
            return False

        # An all-uppercase match runs on into an uppercase word, as in IDENTITY, unless the next uppercase letter starts a capitalized word.
        return not matched.isupper() or (end + 1 < len(part) and part[end + 1].islower())

    @staticmethod
    def word_end(part: str, index: int) -> int:
        character = part[index]

        if character.isdigit():
            return NameWords.letters_end(part, NameWords.run_end(part, index, str.isdigit))

        if character.islower():
            return NameWords.run_end(part, index, str.islower)

        end = NameWords.run_end(part, index, str.isupper)

        if end < len(part) and part[end].islower():
            return NameWords.run_end(part, end, str.islower) if end - index == 1 else end - 1

        return end

    # Letters after a digit run stay with the digits, as in 2D, unless an uppercase letter starts a capitalized word.
    @staticmethod
    def letters_end(part: str, end: int) -> int:
        if end < len(part) and part[end].islower():
            return NameWords.run_end(part, end, str.islower)

        upper = NameWords.run_end(part, end, str.isupper)

        if upper < len(part) and part[upper].islower():
            return upper - 1

        return upper

    @staticmethod
    def run_end(part: str, index: int, matches: Callable[[str], bool]) -> int:
        end = index

        while end < len(part) and matches(part[end]):
            end += 1

        return end

    @staticmethod
    def render(words: list[str], case: str) -> str:
        if case == "snake_case":
            return "_".join(words)

        if case == "SCREAMING_SNAKE_CASE":
            return "_".join(words).upper()

        if case == "kebab-case":
            return "-".join(words)

        pascal = [NameWords.capitalized(word) for word in words]

        if case == "camelCase" and words:
            pascal[0] = words[0]

        return "".join(pascal)

    @staticmethod
    def capitalized(word: str) -> str:
        for index, character in enumerate(word):
            if character.isalpha():
                return word[:index] + character.upper() + word[index + 1 :]

        return word


NAME_WORDS = NameWords()

import pytest

from polyglue.name_words import NAME_WORDS, NameWords


@pytest.mark.parametrize(
    ("name", "camel", "snake"), [("HTTPClient", "httpClient", "http_client"), ("getUserID", "getUserId", "get_user_id"), ("GPUTexture2D", "gpuTexture2D", "gpu_texture_2d"), ("XMLParser", "xmlParser", "xml_parser"), ("URLRequest", "urlRequest", "url_request"), ("IPv6Address", "ipv6Address", "ipv6_address")]
)
def test_section_seven_examples_resolve_acronyms_and_digits(name, camel, snake):
    assert NAME_WORDS.resolve(name, "camelCase") == camel
    assert NAME_WORDS.resolve(name, "snake_case") == snake
    assert NAME_WORDS.resolve(snake, "camelCase") == camel
    assert NAME_WORDS.resolve(camel, "snake_case") == snake


@pytest.mark.parametrize(
    ("name", "words"),
    [
        ("IDENTITY", ["identity"]),
        ("Identity", ["identity"]),
        ("UserIds", ["user", "ids"]),
        ("RGBAColor", ["rgba", "color"]),
        ("GPU2", ["gpu", "2"]),
        ("IPv66", ["i", "pv", "66"]),
        ("ID9", ["id", "9"]),
        ("vec3d", ["vec", "3d"]),
        ("Texture2DArray", ["texture", "2d", "array"]),
        ("Mode2Dtexture", ["mode", "2", "dtexture"]),
        ("item2_value", ["item", "2", "value"]),
        ("X", ["x"]),
    ],
)
def test_words_split_at_case_changes_digit_runs_and_acronym_boundaries(name, words):
    assert NAME_WORDS.split(name) == words


@pytest.mark.parametrize("name", ["shop_order_line", "ShopOrderLine", "shop-order-line"])
def test_file_names_resolve_to_kebab_case(name):
    assert NAME_WORDS.resolve(name, "kebab-case") == "shop-order-line"


def test_one_letter_words_and_digits_resolve_to_a_stable_name():
    assert NAME_WORDS.resolve("aA", "PascalCase") == "Aa"
    assert NAME_WORDS.resolve("Aa", "PascalCase") == "Aa"
    assert NAME_WORDS.resolve("A0a", "PascalCase") == "A0A"
    assert NAME_WORDS.resolve("A0A", "PascalCase") == "A0A"
    assert NAME_WORDS.resolve("x_y_z", "SCREAMING_SNAKE_CASE") == "X_Y_Z"
    assert NAME_WORDS.resolve("", "camelCase") == ""


def test_the_acronym_dictionary_is_configurable_and_prefers_the_longest_match():
    words = NameWords(("ID", "IDE"))

    assert words.split("IDEPlugin") == ["ide", "plugin"]
    assert NameWords(()).split("IPv6Address") == ["i", "pv", "6", "address"]


def test_characters_that_are_not_letters_or_digits_separate_words():
    words = NameWords()

    assert words.split("Page<Visit>") == ["page", "visit"]
    assert words.split("Map<String, Int32>") == ["map", "string", "int", "32"]
    assert words.resolve("Page<Visit>", "PascalCase") == "PageVisit"

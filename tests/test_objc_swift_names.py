import pytest
from objc_output import objc_output

from polyglue.semantic_error import SemanticError

SOURCE = """
record Order { count: int32; }
enum Mode { Idle = 0, Busy = 1 }
@objc.name("CrateProtocol") interface Shelf { size(): int32; }
interface AuditProtocol { check(): int32; }
interface Store { read(order: Order): Mode; }
"""


def headers(root, swift_names: str | None) -> str:
    flags = f"\n    swift_names: {swift_names}" if swift_names is not None else ""
    files = objc_output(root, SOURCE, f"targets:\n  objc:\n    prefix: DEM\n    naming:\n      interfaces: {{suffix: Protocol}}\n      records: {{prefix: Model}}{flags}\n")
    return "\n".join(text for name, text in sorted(files.items()) if name.endswith(".h"))


def test_swift_names_drop_only_the_affixes_objective_c_naming_added(tmp_path):
    text = headers(tmp_path / "default", None)

    assert "NS_SWIFT_NAME(Store)\n@protocol DEMStoreProtocol" in text and "NS_SWIFT_NAME(Order)\n@interface DEMModelOrder" in text and "} NS_SWIFT_NAME(Mode);" in text
    assert "NS_SWIFT_NAME(CrateProtocol)\n@protocol DEMCrateProtocol" in text and "NS_SWIFT_NAME(AuditProtocol)\n@protocol DEMAuditProtocolProtocol" in text


def test_keeping_the_prefix_or_the_suffix_keeps_it_on_the_swift_name(tmp_path):
    prefix = headers(tmp_path / "prefix", "{remove_prefix: false}")
    suffix = headers(tmp_path / "suffix", "{remove_suffix: false}")

    # A type whose Swift name is its Objective-C name needs no attribute.
    assert "NS_SWIFT_NAME(DEMStore)\n@protocol DEMStoreProtocol" in prefix and "\n@interface DEMModelOrder" in prefix and "NS_SWIFT_NAME(DEMMode" not in prefix
    assert "NS_SWIFT_NAME(StoreProtocol)\n@protocol DEMStoreProtocol" in suffix and "NS_SWIFT_NAME(Order)" in suffix


def test_disabling_swift_names_writes_no_attribute(tmp_path):
    disabled = headers(tmp_path, "{enabled: false}")

    assert "NS_SWIFT" not in disabled and "@protocol DEMStoreProtocol" in disabled


def test_swift_name_flags_must_be_booleans(tmp_path):
    with pytest.raises(SemanticError, match="targets.objc.swift_names.enabled must be true or false"):
        headers(tmp_path, "{enabled: yes please}")

    with pytest.raises(SemanticError, match="targets.objc.cancellable must be true or false"):
        objc_output(tmp_path / "cancellable", "record A { id: int32; }", "targets:\n  objc: {cancellable: 1}\n")


# The importer finds a name of single words by itself. It drops a word that repeats a type and splits at a preposition, so any other name is written out.
def test_only_a_name_that_the_importer_would_change_has_an_attribute(tmp_path):
    source = """
    record Item { id: int32; }
    record Box { itemList: list<Item>; }
    variant MyChoice { OtherItem: Item; Choice: int32; Plain; }
    interface Cart +cpp {
        static cart(): Cart;
        find(item: Item, near: string): Item;
        addItem(item: Item): void;
        count(): int32;
        put(item: Item, nextItem: Item): void;
        async loadItem(id: int32): Item;
        @objc.selector("readWith:error:") read(id: int32): void;
    }
    """
    files = objc_output(tmp_path, source)
    cart = files["demo-cart.h"]

    assert "+ (nullable DemoCart *)cartWithError:(NSError **)error NS_SWIFT_NAME(cart());" in cart
    assert "- (nullable DemoItem *)find:(DemoItem *)item near:(NSString *)near error:(NSError **)error;" in cart
    assert "error:(NSError **)error NS_SWIFT_NAME(addItem(_:));" in cart and "NS_SWIFT_NAME(count(result:));" in cart and "NS_SWIFT_NAME(put(_:nextItem:));" in cart
    assert "NS_SWIFT_NAME(loadItem(_:completion:)) NS_SWIFT_ASYNC_NAME(loadItem(_:));" in cart and "- (BOOL)readWith:(int32_t)id" in cart and "NS_SWIFT_NAME(read(_:));" in cart
    assert "NS_SWIFT_NAME(init(itemList:));" in files["demo-box.h"]
    assert "+ (instancetype)otherItem:(DemoItem *)value NS_SWIFT_NAME(otherItem(_:));\n+ (instancetype)choice:(int32_t)value NS_SWIFT_NAME(choice(_:));\n+ (instancetype)plain;" in files["demo-my-choice.h"]

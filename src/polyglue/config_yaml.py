import re
from hashlib import sha256
from pathlib import Path

import yaml
from yaml.events import CollectionEndEvent, CollectionStartEvent
from yaml.nodes import MappingNode, Node, ScalarNode, SequenceNode
from yaml.reader import ReaderError

from polyglue.config_document import ConfigDocument, ConfigValue
from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

MAX_BYTES = 256 * 1024
MAX_DEPTH = 32
MAX_EXPANDED_NODES = 16_384
STRING_TAG = "tag:yaml.org,2002:str"
SCALARS = {"tag:yaml.org,2002:bool": {"true": True, "false": False}, "tag:yaml.org,2002:null": {"null": None, "~": None, "": None}}
INTEGER = re.compile(r"-?(?:0|[1-9][0-9]{0,17})")
SURROGATE = re.compile("[\ud800-\udfff]")


def read_config_yaml(path: Path) -> ConfigDocument:
    try:
        with path.open("rb") as stream:
            raw = stream.read(MAX_BYTES + 1)
    except OSError as error:
        raise config_error(path, "CONFIG_READ", "Cannot read the configuration file") from error

    if len(raw) > MAX_BYTES:
        raise config_error(path, "CONFIG_LIMIT", "Configuration exceeds the byte limit")

    try:
        text = raw.decode("utf-8", errors="strict")
        depth = 0

        for event in yaml.parse(text, Loader=yaml.SafeLoader):
            if isinstance(event, CollectionStartEvent):
                depth += 1
                if depth > MAX_DEPTH:
                    raise config_error(path, "CONFIG_LIMIT", "Configuration exceeds the nesting limit", event.start_mark)
            elif isinstance(event, CollectionEndEvent):
                depth -= 1

        document = yaml.compose(text, Loader=yaml.SafeLoader)
    except UnicodeError as error:
        raise config_error(path, "CONFIG_ENCODING", "Configuration must be valid UTF-8") from error
    except ReaderError as error:
        raise config_error(path, "CONFIG_ENCODING", "Configuration contains an invalid YAML character") from error
    except yaml.MarkedYAMLError as error:
        raise config_error(path, "CONFIG_SYNTAX", error.problem, error.problem_mark) from error
    except SemanticError:
        raise
    except (OverflowError, ValueError) as error:
        # The YAML reader converts escapes and the version of a directive without a check of its own.
        raise config_error(path, "CONFIG_SYNTAX", "Configuration contains an escape or a directive with a number out of range") from error

    # Every setting is optional, so a file without any is an empty mapping.
    if document is None:
        return ConfigDocument(path, {}, {}, sha256(raw).hexdigest())

    active: set[Node] = set()
    locations: dict[str, SourceSpan] = {}
    remaining = MAX_EXPANDED_NODES

    def decode(node: Node, depth: int, key: str) -> ConfigValue:
        nonlocal remaining
        remaining -= 1

        if remaining < 0 or depth > MAX_DEPTH:
            raise config_error(path, "CONFIG_LIMIT", "Configuration exceeds the expanded node or nesting limit", node.start_mark)

        if node in active:
            raise config_error(path, "CONFIG_SYNTAX", "Configuration aliases form a cycle", node.start_mark)

        if isinstance(node, ScalarNode) and node.tag == STRING_TAG:
            if SURROGATE.search(node.value):
                raise config_error(path, "CONFIG_ENCODING", "A string contains half of a surrogate pair. Write the character itself or its \\U escape", node.start_mark)

            return node.value

        # Only YAML 1.2 core spellings are typed, so yes, on, 0x10 and 1_000 never become booleans or integers by accident.
        if isinstance(node, ScalarNode) and node.tag in SCALARS:
            if node.value not in SCALARS[node.tag]:
                raise config_error(path, "CONFIG_SYNTAX", f"Use true, false or null instead of {node.value!r}, or quote the string", node.start_mark)

            return SCALARS[node.tag][node.value]

        if isinstance(node, ScalarNode) and node.tag == "tag:yaml.org,2002:int":
            if not INTEGER.fullmatch(node.value):
                raise config_error(path, "CONFIG_SYNTAX", f"Integers use at most 18 plain decimal digits: {node.value[:40]}", node.start_mark)

            return int(node.value)

        active.add(node)

        if isinstance(node, SequenceNode) and node.tag == "tag:yaml.org,2002:seq":
            sequence = []

            for index, item in enumerate(node.value):
                child = f"{key}.{index}"
                locations.setdefault(child, span(path, item.start_mark, item.end_mark))
                sequence.append(decode(item, depth + 1, child))

            active.remove(node)
            return sequence

        if isinstance(node, MappingNode) and node.tag == "tag:yaml.org,2002:map":
            mapping = {}

            for key_node, value_node in node.value:
                name = decode(key_node, depth + 1, key)

                if not isinstance(name, str):
                    raise config_error(path, "CONFIG_SYNTAX", "Configuration keys must be strings", key_node.start_mark)
                if name in mapping:
                    raise config_error(path, "CONFIG_DUPLICATE_KEY", f"Duplicate configuration key: {name}", key_node.start_mark)

                child = f"{key}.{name}" if key else name
                locations.setdefault(child, span(path, key_node.start_mark, key_node.end_mark))
                mapping[name] = decode(value_node, depth + 1, child)

            active.remove(node)
            return mapping

        raise config_error(path, "CONFIG_SYNTAX", f"Unsupported YAML value type: {node.tag}", node.start_mark)

    value = decode(document, 1, "")
    return ConfigDocument(path, value, locations, sha256(raw).hexdigest())


def span(path: Path, start: yaml.Mark, end: yaml.Mark) -> SourceSpan:
    return SourceSpan(path.as_posix(), start.line + 1, start.column + 1, end.line + 1, end.column + 1, start.index, end.index)


def config_error(path: Path, code: str, message: str, mark: yaml.Mark | None = None) -> SemanticError:
    line, column, offset = (1, 1, 0) if mark is None else (mark.line + 1, mark.column + 1, mark.index)
    span = SourceSpan(path.as_posix(), line, column, line, column, offset, offset)
    return SemanticError(code, message, span)

import re
from pathlib import Path

import yaml
from yaml.events import CollectionEndEvent, CollectionStartEvent
from yaml.nodes import MappingNode, Node, ScalarNode, SequenceNode
from yaml.reader import ReaderError

from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan

type ConfigValue = str | bool | int | None | list[ConfigValue] | dict[str, ConfigValue]

_MAX_BYTES = 256 * 1024
_MAX_DEPTH = 32
_MAX_EXPANDED_NODES = 16_384
_STRING_TAG = "tag:yaml.org,2002:str"
_SCALARS = {"tag:yaml.org,2002:bool": {"true": True, "false": False}, "tag:yaml.org,2002:null": {"null": None, "~": None, "": None}}
_INTEGER = re.compile(r"-?(?:0|[1-9][0-9]*)")


def read_config_yaml(path: Path) -> ConfigValue:
    try:
        with path.open("rb") as stream:
            raw = stream.read(_MAX_BYTES + 1)
    except OSError as error:
        raise config_error(path, "Cannot read the configuration file") from error

    if len(raw) > _MAX_BYTES:
        raise config_error(path, "Configuration exceeds the byte limit")

    try:
        text = raw.decode("utf-8", errors="strict")
        depth = 0

        for event in yaml.parse(text, Loader=yaml.SafeLoader):
            if isinstance(event, CollectionStartEvent):
                depth += 1
                if depth > _MAX_DEPTH:
                    raise config_error(path, "Configuration exceeds the nesting limit", event.start_mark)
            elif isinstance(event, CollectionEndEvent):
                depth -= 1

        document = yaml.compose(text, Loader=yaml.SafeLoader)
    except UnicodeError as error:
        raise config_error(path, "Configuration must be valid UTF-8") from error
    except ReaderError as error:
        raise config_error(path, "Configuration contains an invalid YAML character") from error
    except yaml.MarkedYAMLError as error:
        raise config_error(path, error.problem, error.problem_mark) from error

    if document is None:
        raise config_error(path, "Configuration is empty")

    active: set[Node] = set()
    remaining = _MAX_EXPANDED_NODES

    def decode(node: Node, depth: int) -> ConfigValue:
        nonlocal remaining
        remaining -= 1

        if remaining < 0 or depth > _MAX_DEPTH:
            raise config_error(path, "Configuration exceeds the expanded node or nesting limit", node.start_mark)

        if node in active:
            raise config_error(path, "Configuration aliases form a cycle", node.start_mark)

        if isinstance(node, ScalarNode) and node.tag == _STRING_TAG:
            return node.value

        # Only YAML 1.2 core spellings are typed, so yes, on, 0x10 and 1_000 never become booleans or integers by accident.
        if isinstance(node, ScalarNode) and node.tag in _SCALARS:
            if node.value not in _SCALARS[node.tag]:
                raise config_error(path, f"Use true, false or null instead of {node.value!r}, or quote the string", node.start_mark)

            return _SCALARS[node.tag][node.value]

        if isinstance(node, ScalarNode) and node.tag == "tag:yaml.org,2002:int":
            if not _INTEGER.fullmatch(node.value):
                raise config_error(path, f"Integers use plain decimal digits: {node.value}", node.start_mark)

            return int(node.value)

        active.add(node)

        if isinstance(node, SequenceNode) and node.tag == "tag:yaml.org,2002:seq":
            sequence = [decode(item, depth + 1) for item in node.value]
            active.remove(node)
            return sequence

        if isinstance(node, MappingNode) and node.tag == "tag:yaml.org,2002:map":
            mapping = {}

            for key_node, value_node in node.value:
                key = decode(key_node, depth + 1)

                if not isinstance(key, str):
                    raise config_error(path, "Configuration keys must be strings", key_node.start_mark)
                if key in mapping:
                    raise config_error(path, f"Duplicate configuration key: {key}", key_node.start_mark)

                mapping[key] = decode(value_node, depth + 1)

            active.remove(node)
            return mapping

        raise config_error(path, f"Unsupported YAML value type: {node.tag}", node.start_mark)

    return decode(document, 1)


def config_error(path: Path, message: str, mark: yaml.Mark | None = None) -> SemanticError:
    line, column, offset = (1, 1, 0) if mark is None else (mark.line + 1, mark.column + 1, mark.index)
    span = SourceSpan(path.as_posix(), line, column, line, column, offset, offset)
    return SemanticError("SOURCE_CONFIG", message, span)

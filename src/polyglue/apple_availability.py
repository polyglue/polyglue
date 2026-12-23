import json

from polyglue.semantic_error import SemanticError
from polyglue.syntax_metadata import SyntaxMetadata


# The versions an @platform.apple annotation declares, by platform. Other targets ignore the annotation.
def apple_availability(metadata: SyntaxMetadata) -> dict[str, str]:
    annotation = next((item for item in metadata.annotations if item.name == ("platform", "apple")), None)
    return {} if annotation is None else {argument.name: json.loads(argument.value.token) for argument in annotation.arguments}


# A declaration is never available more widely than what it needs. A platform it omits takes the needed version, and a lower version than the needed one fails.
def narrowed_availability(container: dict[str, str], metadata: SyntaxMetadata, needs: str) -> dict[str, str]:
    declared = apple_availability(metadata)
    annotation = next((item for item in metadata.annotations if item.name == ("platform", "apple")), None)

    for platform, version in declared.items():
        if platform in container and version_key(version) < version_key(container[platform]):
            assert annotation is not None
            raise SemanticError("PLATFORM_AVAILABILITY", f"@platform.apple {platform} {version} is wider than {needs}, which need {platform} {container[platform]}", annotation.span)

    return widest_requirement(container, declared)


# Two requirements together need the higher version on every platform either names.
def widest_requirement(first: dict[str, str], second: dict[str, str]) -> dict[str, str]:
    return first | {platform: version for platform, version in second.items() if platform not in first or version_key(version) > version_key(first[platform])}


# A missing component counts as zero, so 26 and 26.0 are one version.
def version_key(version: str) -> tuple[int, ...]:
    major, minor, patch = (*(int(part) for part in version.split(".")), 0, 0)[:3]
    return major, minor, patch

from dataclasses import dataclass

from polyglue.config_document import ConfigValue


# One configuration key as the schema publishes it. A path segment in angle brackets stands for any matching key, such as <target> or <alias>.
@dataclass(frozen=True, slots=True)
class ConfigSetting:
    path: str
    scope: str
    type: str
    allowed: str
    default: ConfigValue
    rule: str
    nullable: bool
    merge: str

    def document(self) -> dict[str, ConfigValue]:
        return {"path": self.path, "scope": self.scope, "type": self.type, "allowed": self.allowed, "default": self.default, "rule": self.rule, "nullable": self.nullable, "merge": self.merge}

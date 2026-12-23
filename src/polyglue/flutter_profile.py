from dataclasses import dataclass

from jinja2 import Environment

from polyglue.native_plan import NativePlan


# A Flutter plugin exports the API of the Dart package of the same module and depends on the one support plugin of the app, which bundles the app binary and compiles the JVM sources of the app.
@dataclass(frozen=True, slots=True)
class FlutterProfile:
    package: str
    dart_package: str
    dart: str
    support: str
    owns_support: bool
    version: str | None
    # The folders of the JVM sources the support plugin compiles on Android, relative to its build script, and the lowest API level they run on.
    sources: tuple[str, ...]
    min_sdk: int

    def render(self, environment: Environment, plan: NativePlan) -> dict[str, bytes]:
        names = {"flutter/pubspec.yaml": "flutter/pubspec.yaml.jinja", f"flutter/lib/{self.package}.dart": "flutter/barrel.dart.jinja"}
        return {name: environment.get_template(template).render(profile=self, plan=plan).encode("utf-8") for name, template in names.items()}

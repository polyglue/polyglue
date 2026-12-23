from polyglue.compiler import Compiler

SOURCE = 'callback Progress(done: int64, total: int64): bool; callback Label(value: string): string; interface Watcher { observe(size: int64, progress: Progress): int64; hold(@ownership("retained") progress: Progress): void; } interface Meter +cpp { static create(): Meter; run(size: int64, progress: Progress): int64; once(@ownership("one-shot") label: Label, text: string): string; }'


def module(tmp_path, source: str) -> Compiler:
    (tmp_path / "meter.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: meter}\nsources: [meter.idl]\ntargets:\n  kotlin: {package: app.meter}\n", encoding="utf-8")
    return Compiler.from_file(tmp_path / "module.yaml")


def test_kotlin_callbacks_are_function_types_that_cross_with_their_lifetime(tmp_path):
    output = tmp_path / "out"
    module(tmp_path, SOURCE).generate("kotlin", output)
    directory = output / "kotlin/app/meter"
    progress = (directory / "Progress.kt").read_text(encoding="utf-8")
    callback = (directory / "ProgressBinding.kt").read_text(encoding="utf-8")
    watcher = (directory / "WatcherBinding.kt").read_text(encoding="utf-8")
    meter = (directory / "MeterBinding.kt").read_text(encoding="utf-8")
    glue = (output / "meter-kotlin.cpp").read_text(encoding="utf-8")

    assert "public typealias Progress = (`done`: kotlin.Long, `total`: kotlin.Long) -> kotlin.Boolean" in progress
    assert "val value = provider(input[0].toLong(), input[1].toLong())" in callback
    assert "internal class PolyGlueProxy(private val storedOwner: polyglue.support.PolyGlueProvider) : Progress, polyglue.support.PolyGlueReference {" in callback
    assert "provider.`observe`(input[0].toLong(), ProgressBinding.lease(input, 1))" in watcher
    assert "provider.`hold`(ProgressBinding.retain(input, 0))" in watcher
    assert "ProgressBinding.lend(`progress`, polyglueExchange).copyInto(polyglueInput, 1)" in meter
    assert "LabelBinding.lend(`label`, polyglueExchange).copyInto(polyglueInput, 0)" in meter
    assert not (directory / "ProgressRegistry.kt").exists()
    assert "Java_app_meter_ProgressBinding_nativeBind" in glue and "Java_app_meter_ProgressBinding_nativeInvoke" in glue
    assert "Java_app_meter_ProgressBinding_nativeSet" not in glue and "Java_app_meter_ProgressBinding_nativeGet" not in glue


def test_jvm_implementations_transfer_the_callbacks_they_return_and_callers_adopt_them(tmp_path):
    source = "callback Label(value: string): string; interface Tagger +kotlin +java +cpp { tagger(prefix: string): Label; }"
    kotlin = tmp_path / "kotlin"
    java = tmp_path / "java"
    compiler = module(tmp_path, source)
    compiler.generate("kotlin", kotlin)
    compiler.generate("java", java)
    kotlin_binding = (kotlin / "kotlin/app/meter/TaggerBinding.kt").read_text(encoding="utf-8")
    java_binding = next(java.rglob("TaggerBinding.java")).read_text(encoding="utf-8")

    # The glue releases a result token after submit, so a returned callback is transferred rather than lent through the call's exchange.
    assert "LabelBinding.transfer(value).copyInto(output, 0)" in kotlin_binding
    assert "return LabelBinding.adopt(polyglueResult, 0)" in kotlin_binding
    assert "LabelBinding.transfer(polyglueValue), polyglueOutput, 0);" in java_binding
    assert "return LabelBinding.adopt(polyglueResult, 0);" in java_binding


def test_implementations_read_an_optional_callback_with_the_lifetime_of_its_parameter(tmp_path):
    source = 'callback Label(value: string): string; interface Namer +kotlin +java +swift { name(label: optional<Label>): string; follow(@ownership("retained") label: optional<Label>): void; }'
    compiler = module(tmp_path, source)
    compiler.generate("kotlin", tmp_path / "kotlin")
    compiler.generate("java", tmp_path / "java")
    compiler.generate("swift", tmp_path / "swift")
    kotlin = (tmp_path / "kotlin/kotlin/app/meter/NamerBinding.kt").read_text(encoding="utf-8")
    java = next((tmp_path / "java").rglob("NamerBinding.java")).read_text(encoding="utf-8")
    swift = next((tmp_path / "swift").rglob("meter.swift")).read_text(encoding="utf-8")

    # A scoped optional callback is leased for the call, and a retained one is retained, so the implementation may keep it.
    assert "1L -> LabelBinding.lease(input, 0 + 1)" in kotlin
    assert "1L -> LabelBinding.retain(input, 0 + 1)" in kotlin
    assert "polyglue.support.Values.decodeBoolean(polyglueInput[0]) ? LabelBinding.lease(polyglueInput, 0 + 1) : null" in java
    assert "polyglue.support.Values.decodeBoolean(polyglueInput[0]) ? LabelBinding.retain(polyglueInput, 0 + 1) : null" in java
    assert "func follow(label: (@Sendable (Swift.String) throws -> Swift.String)?) throws" in swift
    assert "try polyglueRetained(" in swift

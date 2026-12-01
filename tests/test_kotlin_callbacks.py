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
    glue = (output / "polyglue-kotlin.cpp").read_text(encoding="utf-8")

    assert "public typealias Progress = (`done`: kotlin.Long, `total`: kotlin.Long) -> kotlin.Boolean" in progress
    assert "val value = provider(input[0].toLong(), input[1].toLong())" in callback
    assert "internal class Proxy(internal val owner: polyglue.support.PolyGlueProvider) : Progress, java.lang.AutoCloseable {" in callback
    assert "provider.`observe`(input[0].toLong(), ProgressBinding.lease(input, 1))" in watcher
    assert "provider.`hold`(ProgressBinding.retain(input, 0))" in watcher
    assert "ProgressBinding.lend(`progress`, polyglueExchange.lent).copyInto(polyglueInput, 1)" in meter
    assert "LabelBinding.lend(`label`, polyglueExchange.lent).copyInto(polyglueInput, 0)" in meter
    assert not (directory / "ProgressRegistry.kt").exists()
    assert "Java_app_meter_ProgressBinding_nativeBind" in glue and "Java_app_meter_ProgressBinding_nativeInvoke" in glue
    assert "Java_app_meter_ProgressBinding_nativeSet" not in glue and "Java_app_meter_ProgressBinding_nativeGet" not in glue

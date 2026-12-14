import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError


def module(tmp_path, source: str) -> Compiler:
    (tmp_path / "zoo.idl").write_text(source, encoding="utf-8")
    (tmp_path / "module.yaml").write_text("module: {name: zoo}\nsources: [zoo.idl]\ntargets:\n  kotlin: {package: app.zoo}\n", encoding="utf-8")
    return Compiler.from_file(tmp_path / "module.yaml")


def test_kotlin_names_each_generic_instance_and_aliases_its_specialization(tmp_path):
    source = "record Visit { name: string; } record Page<T> { items: list<T>; total: int32 = 0; } specialize Page<Visit> as VisitPage; interface Shelter +cpp { static create(): Shelter; visits(): VisitPage; tally(names: Page<string>): int32; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    directory = output / "kotlin/app/zoo"

    assert "public data class PageVisit(" in (directory / "PageVisit.kt").read_text(encoding="utf-8")
    assert "public class PageString(" in (directory / "PageString.kt").read_text(encoding="utf-8")
    assert "public typealias VisitPage = PageVisit" in (directory / "VisitPage.kt").read_text(encoding="utf-8")
    assert "fun `tally`(`names`: PageString): kotlin.Int" in (directory / "Shelter.kt").read_text(encoding="utf-8")


def test_kotlin_lends_declared_tokens_and_leases_them_to_implementations(tmp_path):
    source = "interface Watch { stopped(cancellation: CancellationToken): bool; } interface Clinic +cpp { checkup(name: string, cancellation: CancellationToken): string; async treat(name: string, cancellation: CancellationToken): string; ask(watch: Watch, cancellation: CancellationToken): bool; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    directory = output / "kotlin/app/zoo"
    clinic = (directory / "ClinicBinding.kt").read_text(encoding="utf-8")
    watch = (directory / "WatchBinding.kt").read_text(encoding="utf-8")

    assert "suspend fun `treat`(`name`: kotlin.String, `cancellation`: polyglue.support.CancellationToken): kotlin.String" in (directory / "Clinic.kt").read_text(encoding="utf-8")
    assert "`cancellation`.borrow().copyInto(polyglueInput, 1)" in clinic
    assert clinic.count("polyglueExchange.held.add(`cancellation`)") == 3
    assert "provider.`stopped`(polyglue.support.CancellationToken.lease(input, 0))" in watch


def test_kotlin_async_calls_observe_both_the_declared_token_and_the_coroutine(tmp_path):
    source = "interface Clinic +cpp { async treat(name: string, cancellation: CancellationToken): string; async rest(name: string): string; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    clinic = (output / "kotlin/app/zoo/ClinicBinding.kt").read_text(encoding="utf-8")
    consumer = (output / "support/kotlin-async/AsyncConsumer.kt").read_text(encoding="utf-8")

    assert "polyglue.support.AsyncConsumer.await(context, `cancellation`, {" in clinic
    assert "polyglue.support.AsyncConsumer.await(context, null, {" in clinic
    assert "nativeLink(declared.borrow(), source, observer)" in consumer
    assert "CancellationException" not in consumer


def test_kotlin_rejects_async_implementations_that_take_a_token(tmp_path):
    with pytest.raises(SemanticError, match="Kotlin cannot implement the async operations of Clinic that take a CancellationToken"):
        module(tmp_path, "interface Clinic { async treat(cancellation: CancellationToken): int32; }").generate("kotlin", tmp_path / "out")


def test_kotlin_collects_streams_as_flows(tmp_path):
    source = "record Visit { name: string; minutes: int32; } interface Shelter +cpp { static create(): Shelter; walks(count: int32): Stream<Visit>; refusals(): Stream<int32>; async later(): Stream<int32>; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    directory = output / "kotlin/app/zoo"
    streams = (directory / "_polyglue-streams.kt").read_text(encoding="utf-8")
    glue = (output / "zoo-kotlin.cpp").read_text(encoding="utf-8")

    assert "fun `walks`(`count`: kotlin.Int): kotlinx.coroutines.flow.Flow<Visit>" in (directory / "Shelter.kt").read_text(encoding="utf-8")
    assert "return PolyGlueStreams.flow0(polyglueResult.copyOfRange(0, 0 + 4))" in (directory / "ShelterBinding.kt").read_text(encoding="utf-8")
    assert "internal fun flow0(source: kotlin.LongArray): kotlinx.coroutines.flow.Flow<Visit> = polyglue.support.StreamFlow.flow(source) { subscription ->" in streams
    assert "if (status == 0 && event[0] == 1) polyglueReadVisit(words, 0, bytes) else null" in streams
    assert "Java_app_zoo_PolyGlueStreams_nativeTake1" in glue and "zoo_stream_int32_event_clear" in glue
    assert "polyglue_stream_release(nativeResult);" in glue
    assert "suspend fun `later`(): kotlinx.coroutines.flow.Flow<kotlin.Int>" in (directory / "Shelter.kt").read_text(encoding="utf-8")


# A reference item is retained before its event is cleared, so the flow adopts its own reference, and a Kotlin item is lent for the offer.
def test_kotlin_streams_carry_interface_references(tmp_path):
    source = "interface Probe { name(): string; } interface Sensor +cpp { static create(): Sensor; probes(): Stream<Probe>; } interface Feed +kotlin { probes(): Stream<Probe>; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    streams = (output / "kotlin/app/zoo/_polyglue-streams.kt").read_text(encoding="utf-8")
    glue = (output / "zoo-kotlin.cpp").read_text(encoding="utf-8")

    assert "ProbeBinding.read(words, 0, polyglue.support.PolyGlueExchange.caller())" in streams
    assert "ProbeBinding.write(item, polyglueExchange).copyInto(words, 0)" in streams and "polyglueExchange.release()" in streams
    assert "polyglue_provider_retain(taken.value, &retained)" in glue


# A Kotlin implementation returns a Flow, which a pump offers to a new native stream one item at a time.
def test_kotlin_implementations_produce_streams_from_flows(tmp_path):
    source = "record Visit { name: string; minutes: int32; } interface Walker +kotlin { visits(count: int32): Stream<Visit>; }"
    output = tmp_path / "out"
    module(tmp_path, source).generate("kotlin", output)
    directory = output / "kotlin/app/zoo"
    streams = (directory / "_polyglue-streams.kt").read_text(encoding="utf-8")
    glue = (output / "zoo-kotlin.cpp").read_text(encoding="utf-8")

    assert "polyglue.support.StreamProducer.produce(value, PolyGlueStreams::offer0).copyInto(output, 0)" in (directory / "WalkerBinding.kt").read_text(encoding="utf-8")
    assert "internal fun offer0(producer: kotlin.LongArray, item: Visit): kotlin.Int {" in streams and "return nativeOffer0(producer, words, bytes)" in streams
    assert "Java_app_zoo_PolyGlueStreams_nativeOffer0" in glue and "return polyglue::jni::Values::statusWord(zoo_stream_visit_offer(token, value));" in glue


@pytest.mark.parametrize(("source", "message"), [("interface Sensor +kotlin { async later(): Stream<int32>; }", "Kotlin cannot implement Sensor.later, because returning a stream from an async operation in Kotlin is not implemented")])
def test_kotlin_rejects_streams_it_cannot_collect(tmp_path, source, message):
    with pytest.raises(SemanticError, match=message):
        module(tmp_path, source).generate("kotlin", tmp_path / "out")

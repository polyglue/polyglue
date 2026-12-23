from pathlib import Path

import pytest

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

EXAMPLES = Path(__file__).resolve().parents[1] / "examples/wasm"


def generate(config: Path, output: Path) -> tuple[str, str, str]:
    Compiler.from_file(config).generate("wasm", output)
    stem = next(output.glob("*-wasm.cpp")).name.removesuffix("-wasm.cpp")
    return tuple((output / name).read_text(encoding="utf-8") for name in (f"{stem}.mjs", f"{stem}.d.mts", f"{stem}-wasm.cpp"))


def module(tmp_path: Path, name: str, source: str, settings: str, dependencies: str = "") -> Path:
    folder = tmp_path / name
    folder.mkdir()
    (folder / f"{name}.idl").write_text(source, encoding="utf-8")
    config = folder / "module.yaml"
    config.write_text(f"module:\n  name: {name}\nsources: [{name}.idl]\n{dependencies}targets:\n  wasm: {settings}\n", encoding="utf-8")
    return config


def test_wasm_async_operations_answer_with_promises_and_settle_native_completions(tmp_path):
    js, types, cpp = generate(EXAMPLES / "tasks/module.yaml", tmp_path / "bundle")

    # A JavaScript caller starts the operation and takes the result after the readiness signal.
    assert 'return bridge.invokeAsync(retained, "_polyglue_wasm_start_tasks_post_office_twice", "_polyglue_wasm_take_tasks_post_office_twice", 1, 1, false, false, (input, inputValues) => {' in js
    assert "}, (output, outputValues) => outputValues.readText(0), []);" in js
    assert "twice(value: bigint): globalThis.Promise<bigint>;" in types
    assert "refuse(): globalThis.Promise<void>;" in types
    assert "deliver(parcel: Parcel): globalThis.Promise<string>;" in types
    assert 'extern "C" EMSCRIPTEN_KEEPALIVE polyglue_status polyglue_wasm_start_tasks_post_office_twice(std::uint32_t owner, std::uint32_t arguments, std::uint32_t inputHandle, std::uint32_t pending, std::uint32_t key) {' in cpp
    assert "return started == ::polyglue::Status::Ok ? polyglue::wasm::AsyncWatch::start(operation, pending, key) : started;" in cpp
    assert "return polyglue_private_tasks_post_office_twice_deliver(token, materialize, &delivery, details);" in cpp
    assert "#include <polyglue/wasm-async.hpp>" in cpp

    # The delivery that lends the result's text is released before JavaScript reads it, so the take copies the lent bytes into the values JavaScript owns.
    deliver = cpp.split("polyglue_wasm_take_tasks_courier_deliver(", 1)[1].split("return polyglue_private_tasks_courier_deliver_deliver(", 1)[0]
    assert deliver.index("outputValues->borrow(0, value)") < deliver.index("const auto owned = outputValues->ownBorrowed();") < deliver.index("polyglue::wasm::Values::write(target->result, output);")
    twice = cpp.split("polyglue_wasm_take_tasks_post_office_twice(", 1)[1].split("return polyglue_private_tasks_post_office_twice_deliver(", 1)[0]
    assert "ownBorrowed" not in twice

    # A promise has no cancel method, so a call-only interface also gets a cancellable start, while an interface JavaScript implements keeps only its declared methods.
    assert 'return bridge.invokeCancellable(retained, "_polyglue_wasm_start_tasks_post_office_twice", "_polyglue_wasm_take_tasks_post_office_twice", 1, 1, false, false, (input, inputValues) => {' in js
    assert "startTwice(value: bigint): PolyGlueAsyncCall<bigint>;" in types
    assert "startDeliver" not in types

    # An async start hands the provider no error details, because its failure travels through the completion, but it still names the operation.
    assert 'return provider->call(0, input, output, inputValues.get(), nullptr, nullptr, "tasks.Courier.deliver");' in cpp
    assert 'return provider->call(1, input, output, nullptr, nullptr, nullptr, "tasks.Courier.check");' in cpp

    # A JavaScript implementation receives its completion and execution after the argument words and settles them through finish.
    assert 'bridge.serve(input.subarray(2, 10), "_polyglue_wasm_finish_tasks_courier_deliver", 1, true, () => provider.deliver(polyglueReadParcel(input, 0, inputValues)), (value, output, outputValues) => {' in js
    assert "std::memcpy(input.data() + 2, &completion, sizeof(completion));" in cpp
    assert "std::memcpy(input.data() + 6, &execution, sizeof(execution));" in cpp
    assert 'extern "C" EMSCRIPTEN_KEEPALIVE void polyglue_wasm_finish_tasks_courier_deliver(std::uint32_t tokens, std::uint32_t outcome, std::uint32_t result, std::uint32_t outputHandle, polyglue_error_details* details) {' in cpp
    assert "(void)tasks_courier_deliver_complete(completion, value);" in cpp
    assert "(void)tasks_courier_check_complete(completion);" in cpp
    assert "(void)polyglue_async_completion_release(completion, nullptr);" in cpp
    assert "polyglue_wasm_finish_tasks_post_office" not in cpp


def test_wasm_async_operations_lend_and_hand_over_interface_references(tmp_path):
    source = "interface Label +js +cpp { text(): string; }\ninterface Store +js +cpp { async wrap(label: Label): Label; pick(): Label; }\ninterface Shelf +cpp { pick(): Label; }\n"
    js, types, cpp = generate(module(tmp_path, "labels", source, "{}"), tmp_path / "bundle")

    assert "}, (output, outputValues) => polyglueReadLabel(polyglueExchange, output, 0), polyglueExchange.lent);" in js
    assert "polyglueWriteLabel(polyglueExchange, value)" in js
    assert "(void)polyglue_private_labels_store_wrap_complete_owned(completion, value);" in cpp

    # An implementation returns its own object, which needs no release, while only PolyGlue returns the reference of an interface JavaScript cannot implement.
    assert "wrap(label: Label): globalThis.Promise<Label & { release?(): void }>;" in types
    assert "pick(): Label & { release?(): void };" in types
    assert "pick(): Label & { release(): void };" in types


def test_wasm_callbacks_are_functions_with_their_declared_lifetimes(tmp_path):
    js, types, cpp = generate(EXAMPLES / "tasks/module.yaml", tmp_path / "bundle")

    assert "export type Progress = (done: number, total: number) => boolean;" in types
    assert "export type Label = (value: string) => string;" in types
    assert "input.set(polyglueLendProgress(polyglueExchange.bridge, polyglueArg2, polyglueExchange.lent), 1);" in js
    assert "function polyglueCallableProgress(bridge, token) {" in js
    assert "provider.watch(polyglueReceiveProgress(polyglueExchange, input, 0, false))" in js
    assert "provider.hold(polyglueReceiveProgress(polyglueExchange, input, 0, true))" in js
    assert 'suffix: "tasks_progress"' not in js
    assert "polyglue_wasm_lend_tasks_progress(" in cpp
    assert "polyglue_wasm_service_set_tasks_progress" not in cpp
    assert "polyglue_wasm_service_get_tasks_progress" not in cpp


def test_wasm_modules_import_the_helpers_of_their_dependencies(tmp_path):
    domain = module(tmp_path, "domain", "record User { id: uint64; name: string; }\nenum Role { Admin = 1, Member = 2, }\nvariant Badge { Plain; Named: string; }\ninterface Clock +cpp +js { now(): int64; check(): Result<int32, Role>; }\n", "{include_prefix: app/domain}")
    accounts = module(
        tmp_path,
        "accounts",
        "import domain.{User, Role, Badge, Clock};\nrecord Account { owner: User; role: Role; badge: Badge; }\ninterface Accounts +cpp { save(account: Account): Role; stamp(clock: Clock): int64; }\n",
        "{include_prefix: app/accounts, module: '@app/accounts'}",
        "dependencies:\n  domain: {path: ../domain/module.yaml}\n",
    )
    domain_js, _, _ = generate(domain, tmp_path / "domain-bundle")
    js, types, cpp = generate(accounts, tmp_path / "accounts-bundle")

    # The default specifier is the module name in kebab-case. The dependency exports only its declarations, and each one carries its private codec, which the importing module binds under the codec's own names.
    assert 'import { Badge, Clock, Role, User } from "domain";' in js
    bindings = [
        "polyglueInstancesUser = User[polyglueCodecKey].instances",
        "polyglueProxyClock = Clock[polyglueCodecKey].proxy",
        "polyglueReadBadge = Badge[polyglueCodecKey].read",
        "polyglueReadClock = Clock[polyglueCodecKey].read",
        "polyglueReadUser = User[polyglueCodecKey].read",
        "polyglueRequireBadge = Badge[polyglueCodecKey].require",
        "polyglueRequireRole = Role[polyglueCodecKey].require",
    ]
    bindings += ["polyglueWriteBadge = Badge[polyglueCodecKey].write", "polyglueWriteClock = Clock[polyglueCodecKey].write", "polyglueWriteUser = User[polyglueCodecKey].write", "polyglueDependencyContract1 = Badge[polyglueCodecKey].contract"]
    assert "".join(f"const {binding};\n" for binding in bindings) in js
    assert "export { polyglue" not in domain_js
    assert "    [polyglueCodecKey]: globalThis.Object.freeze({ contract: polyglueContract, read: polyglueReadBadge, write: polyglueWriteBadge, require: polyglueRequireBadge })," in domain_js
    assert "    static [polyglueCodecKey] = globalThis.Object.freeze({ contract: polyglueContract, read: polyglueReadUser, write: polyglueWriteUser, instances: polyglueInstancesUser });" in domain_js
    assert "    static [polyglueCodecKey] = globalThis.Object.freeze({ contract: polyglueContract, proxy: polyglueProxyClock, read: polyglueReadClock, write: polyglueWriteClock });" in domain_js
    assert "    [polyglueCodecKey]: globalThis.Object.freeze({ contract: polyglueContract, require: polyglueRequireRole })," in domain_js
    assert "    bridge.checkContract(polyglueDependencyContract1);" in js
    assert 'entry: "_polyglue_wasm_check_contract_accounts"' in js
    assert 'const bridge = polyglueRuntime("accounts");' in js
    assert 'import type { Badge, Clock, Role, User } from "domain";' in types

    # The importing glue includes its own published header and carries the codecs of the dependency's values.
    assert "#include <app/accounts/accounts.h>" in cpp
    assert "polyglue_wasm_check_contract_accounts(std::uint64_t first" in cpp
    assert "readDomainUser(" in cpp
    assert "readAccountsAccount(" in cpp
    assert "readDomainResult" in cpp


def test_wasm_imports_need_the_dependency_include_prefix_and_a_portable_specifier(tmp_path):
    domain = module(tmp_path, "domain", "record User { id: uint64; }\n", "{}")
    accounts = module(tmp_path, "accounts", "import domain.User;\ninterface Accounts { find(id: uint64): User; }\n", "{}", "dependencies:\n  domain: {path: ../domain/module.yaml}\n")

    with pytest.raises(SemanticError, match="Set targets.wasm.include_prefix in module domain") as raised:
        Compiler.from_file(accounts).validate("wasm")

    assert raised.value.code == "NATIVE_IMPORT"
    assert domain.is_file()

    for index, specifier in enumerate(("/abs/path.mjs", "./", "C:x", "../a b")):
        case = tmp_path / f"case{index}"
        case.mkdir()
        config = module(case, "solo", "record Point { x: int32; }\n", f"{{module: '{specifier}'}}")

        with pytest.raises(SemanticError, match="targets.wasm.module"):
            Compiler.from_file(config).validate("wasm")

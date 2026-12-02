# Security review of untrusted inputs

This page lists every input PolyGlue treats as untrusted, what protects it and the negative test that proves the protection. It covers the generator and the runtime boundary between languages. The generator reads no archives: its inputs are IDL files, YAML files, custom templates, existing output bundles and the support files it ships.

PolyGlue trusts three things on purpose: the developer's templates, the toolchains that build the generated code, and native code linked into the process. The handle checks at the language boundary catch mistakes and stale handles. They are not a sandbox against hostile native code.

## IDL files

| Risk | Protection | Negative test |
| --- | --- | --- |
| A huge file or many files exhaust memory | Each file and the whole invocation have byte limits, counted in UTF-8 before parsing | `test_byte_limits_count_utf8_and_unique_files`, `test_utf8_byte_limit`, `test_cumulative_budget_across_modules_and_conflicting_owners` |
| Deep nesting overflows the parser | Nesting is checked before recursive descent | `test_nesting_limit_and_unmatched_delimiter`, `test_invalid_syntax_and_nesting_are_not_swallowed` |
| Invalid UTF-8 | The file is rejected, never repaired | `test_invalid_utf8` |
| Too many declarations | The resolved graph has a declaration limit | `test_declaration_limit`, `test_limits_are_enforced_across_selected_modules` |
| Generic expansion grows without bound | Specialization count and depth limits, checked before signatures resolve | `test_unbounded_expansion_stops_at_the_depth_limit`, `test_rejects_exponential_specialization_expansion_before_resolving_signatures`, `test_specialization_limits_report_the_expansion_chain` |
| Long reference or literal chains recurse | Constant chains, nested literals and deep types are processed iteratively | `test_long_constant_chain_is_iterative`, `test_nested_collection_validation_is_iterative`, `test_deep_reference_types_are_compared_iteratively` |
| Huge integer tokens | Integer tokens are bounded and checked against their type | `test_integer_bounds_and_oversized_tokens` |
| A symlinked source is read twice | Sources are deduplicated by their resolved path | `test_symlink_aliases_are_deduplicated_and_excluded` |

IDL never runs code. Names become identifiers only after validation, and no name or path reaches a shell.

## YAML files

| Risk | Protection | Negative test |
| --- | --- | --- |
| Tags that build objects, such as `!!python/object` | Only plain scalars, lists and mappings are accepted | `test_rejects_unsafe_malformed_or_unbounded_yaml` |
| Alias bombs and alias cycles | Expanded nodes and nesting are counted while reading | `test_limits_exponential_alias_expansion`, `test_rejects_unsafe_malformed_or_unbounded_yaml` |
| Ambiguous values such as `yes` or `0x10` | Booleans, integers and null use one spelling | `test_rejects_unsafe_malformed_or_unbounded_yaml`, `test_reads_yaml_1_2_booleans_integers_and_null` |
| Duplicate keys | Rejected | `test_rejects_unsafe_malformed_or_unbounded_yaml` |
| A manifest loosens another manifest's limits | Each limit takes the smallest declared value | `test_compiler_limits_tighten_across_every_manifest_and_report_the_module_chain` |
| Limits written as floats, booleans or strings | Only positive integers are accepted | `test_compiler_limits_accept_only_positive_integers` |
| Too many module manifests | The number of manifests is limited | `test_limits_number_of_distinct_manifests` |
| `targets.<target>.output` leaves the module folder | Only plain relative folder names are accepted | `test_rejects_invalid_or_unsupported_source_manifest` |
| An include prefix leaves the header folder | Only plain relative names are accepted | `test_include_prefix_rejects_unsafe_paths` |
| A template path leaves the module folder through `..` or a symlink | Template paths must resolve inside the module folder, and a directory template must stay inside its directory | `test_invalid_template_settings_fail_before_any_output`, `test_a_directory_template_cannot_escape_through_a_symlink`, `test_a_traversing_include_is_not_found` |

## Generated output

The generator writes a complete bundle in a staging folder beside the output and then renames it into place. It never writes through an existing path, so a symlink or hard link inside an old bundle cannot redirect a write.

| Risk | Protection | Negative test |
| --- | --- | --- |
| A generated file name leaves the bundle | Every generated path is checked before anything is written: plain names only, no `..`, no absolute path, no reserved Windows name, no case-insensitive duplicate | `test_a_generated_path_outside_the_bundle_is_rejected_before_writing` |
| The output folder or its parent is a symlink | The output must resolve to itself under an existing real parent | `test_output_rejects_symlinks_missing_parents_and_nested_bundles` |
| An owned file or folder inside the bundle is a symlink | Rejected, and the target outside is left alone | `test_output_rejects_symlinks_missing_parents_and_nested_bundles` |
| A hard link inside the bundle points at an outside file | The new bundle replaces the old one by rename, so the outside file keeps its content | `test_regeneration_never_writes_through_a_hard_linked_owned_file` |
| The lock file is a symlink | Rejected | `test_output_rejects_symlinks_missing_parents_and_nested_bundles` |
| A planted backup folder or backup symlink | The backup must be a real folder with a matching ownership manifest, or generation stops | `test_a_planted_backup_symlink_is_rejected_without_following_it`, `test_a_planted_backup_without_a_manifest_is_never_discarded` |
| The output is someone else's folder | A folder without a matching PolyGlue manifest is never replaced | `test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced` |
| A bundle is nested inside another bundle | Rejected | `test_output_rejects_symlinks_missing_parents_and_nested_bundles` |
| Two generators run at once | A non-blocking lock, so the second one fails without changes | `test_concurrent_generation_does_not_mutate_while_locked` |
| An interrupted publication | The previous bundle is kept and recovered on the next run | `test_recovers_complete_previous_bundle_after_failed_publication` |

### Manifest tampering

| Risk | Protection | Negative test |
| --- | --- | --- |
| A manifest that is not JSON, too large or deeply nested | Read with a size cap and rejected | `test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced`, `test_a_deeply_nested_manifest_is_rejected_without_replacing_the_bundle` |
| A manifest from another module, target or format | Rejected | `test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced` |
| A manifest listing `../escape`, reserved names, duplicates or bad hashes | Rejected | `test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced` |
| A file in the bundle that the manifest does not list | Rejected, so user files are never removed | `test_unowned_files_wrong_plan_and_invalid_manifests_are_never_replaced` |
| An owned file the user edited | Rejected unless `--overwrite-owned` is given | `test_owned_generation_reuses_bytes_regenerates_missing_and_protects_edits` |
| Installed support files that differ from the generator release | Rejected | `test_rejects_incomplete_or_changed_installed_support` |

The manifest is the ownership record of its folder. Anyone who can edit it can already edit the files it lists, so a forged entry for an existing file lets the next generation replace that file. This is by design and needs write access to the output folder.

## ABI mismatch at the language boundary

Every language reaches the shared C core, so the core's checks protect every host. Each call that enters an implementation passes the contract fingerprint and the size of the method table the caller expects.

| Risk | Protection | Negative test |
| --- | --- | --- |
| A descriptor from another ABI version | `POLYGLUE_INCOMPATIBLE_ABI` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c` |
| A missing or malformed descriptor | `POLYGLUE_INVALID_DESCRIPTOR` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/array-buffer.c`, `tests/native/list-buffer.c`, `tests/native/value-buffer.c` |
| A caller built from another contract | `POLYGLUE_INCOMPATIBLE_CONTRACT` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/service-slots.c` |
| A caller expecting a wider method table | `POLYGLUE_INCOMPATIBLE_ABI` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/service-slots.c` |
| A stale or foreign handle | `POLYGLUE_STALE_HANDLE`, `POLYGLUE_INVALID_ORIGIN` or `POLYGLUE_WRONG_HANDLE_KIND` | `tests/native/context-reference.c`, `tests/native/provider-lifetime.c`, `tests/native/attachment-lifecycle.cpp` |
| A WASM module from another bridge version, without the JavaScript host or without linear memory | `PolyGlueStatus.IncompatibleAbi` from `PolyGlue.load` | `examples/wasm/bridge-rejections.mjs` in the WASM workflow |
| A missing app binary, a second load from another location or a call before the load | `MissingBinary` naming the file, `InvalidState` and `NotReady` from JavaScript and Dart Web, and `missingBinary` recorded once per isolate in Dart | `examples/wasm/bridge-rejections.mjs`, `examples/wasm/modules/modules-check.mjs`, `examples/dart/web/app/web/main.dart`, `examples/dart/binary_check.dart` |
| A WASM module compiled from another contract | `PolyGlueStatus.IncompatibleContract` | `examples/wasm/bridge-rejections.mjs` |
| A WASM module attached twice | `PolyGlueStatus.InvalidOrigin` | `examples/wasm/bridge-rejections.mjs` |
| A Dart app binary of the same name built for another ABI | `PolyGlueStatus.incompatibleAbi` on every call | `examples/dart/binary_check.dart` in the Dart workflow |
| The JavaScript and C++ halves of the WASM bridge disagree on their version | The check fails before it runs | `examples/wasm/bridge-rejections.mjs` |

C++, Swift, Objective-C and Kotlin compile against the C header shipped in the same bundle, so their ABI version is fixed at build time, and the contract and table checks above apply to every call they make.

## Open item

The Dart bridge rejects a native library from another ABI version or token size with `PolyGlueStatus.incompatibleAbi` in `support/dart/runtime/dart_bridge.dart`. No negative test loads such a library yet, because that needs a deliberately mismatched native build in the Dart workflow.

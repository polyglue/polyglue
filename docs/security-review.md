# 🔒 Security Review of Untrusted Inputs

This page lists every input PolyGlue treats as untrusted, what protects it and the negative test that proves the protection. It covers the generator and the runtime boundary between languages. The generator reads no archives: its inputs are IDL files, YAML files, custom templates, the output of an earlier run and the support files it ships.

PolyGlue trusts three things on purpose: the developer's templates, the toolchains that build the generated code, and native code linked into the process. The handle checks at the language boundary catch mistakes and stale handles. They are not a sandbox against hostile native code.

## 🔒 IDL Files

| Risk | Protection | Negative test |
| --- | --- | --- |
| A huge file or many files exhaust memory | Each file and the whole invocation have byte limits, counted in UTF-8 before parsing | `test_byte_limits_count_utf8_and_unique_files`, `test_utf8_byte_limit`, `test_cumulative_budget_across_modules_and_conflicting_owners` |
| Deep nesting overflows the parser | Nesting is checked before recursive descent | `test_nesting_limit_and_unmatched_delimiter`, `test_invalid_syntax_and_nesting_are_not_swallowed` |
| Invalid UTF-8 | The file is rejected, never repaired | `test_invalid_utf8` |
| Too many declarations | The resolved graph has a declaration limit | `test_declaration_limit`, `test_limits_are_enforced_across_selected_modules` |
| Generic expansion grows without bound | Specialization count and depth limits, checked before signatures resolve | `test_unbounded_expansion_stops_at_the_depth_limit`, `test_rejects_exponential_specialization_expansion_before_resolving_signatures`, `test_specialization_limits_report_the_expansion_chain` |
| Long reference or literal chains recurse | Constant chains, nested literals and deep types are processed iteratively | `test_long_constant_chain_is_iterative`, `test_nested_collection_validation_is_iterative`, `test_deep_types_and_map_literals_are_normalized_without_recursive_conversion` |
| Huge integer tokens | Integer tokens are bounded and checked against their type | `test_integer_bounds_and_oversized_tokens` |
| A symlinked source is read twice | Sources are deduplicated by their resolved path | `test_symlink_aliases_are_deduplicated_and_excluded` |

IDL never runs code. Names become identifiers only after validation, and no name or path reaches a shell.

## 🔒 YAML Files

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
| `project.output` or `project.support` leaves the project folder, or the support folder lies inside generated code | Rejected before anything is written | `test_an_output_outside_the_project_folder_is_refused`, `test_the_place_of_the_support_is_checked` |
| A template path leaves the module folder through `..` or a symlink | Template paths must resolve inside the module folder, and a directory template must stay inside its directory | `test_invalid_template_settings_fail_before_any_output`, `test_a_directory_template_cannot_escape_through_a_symlink`, `test_a_traversing_include_is_not_found` |

## 🛠️ Generated Output

The generator renders every module and checks every path before the first file changes. It writes each file beside its place and then renames it into place, so a hard link inside the output cannot redirect a write. A failed write puts the old files back.

| Risk | Protection | Negative test |
| --- | --- | --- |
| A generated file name leaves the output folder | Every generated path is checked before anything is written: plain names only, no `..`, no absolute path, no reserved Windows name, no case-insensitive duplicate | `test_a_generated_path_outside_the_bundle_is_rejected_before_writing` |
| The output folder, a folder or file in it, or the manifest is a symlink | Rejected, and the target outside is left alone | `test_a_symlink_never_leads_the_output_elsewhere`, `test_an_explicit_output_rejects_symlinks_and_a_folder_without_a_name` |
| A hard link in the output points at an outside file | The new file replaces the link by rename, so the outside file keeps its content | `test_regeneration_never_writes_through_a_hard_linked_owned_file` |
| The lock file is a symlink | Rejected | `test_an_explicit_output_rejects_symlinks_and_a_folder_without_a_name`, `test_a_symlink_never_leads_the_support_elsewhere` |
| A file of the app has the name of a generated file | The run stops with `OUTPUT_UNOWNED`, also with `--overwrite-owned` | `test_a_file_of_the_app_is_never_replaced_and_never_stops_a_run_elsewhere`, `test_overwriting_owned_files_never_replaces_a_file_of_the_app` |
| The user edited a generated file | The run stops unless `--overwrite-owned` is given, also when the IDL no longer produces the file | `test_an_edited_file_changes_or_leaves_only_with_authorization` |
| Two generators run at once | A non-blocking lock, so the second one fails without changes | `test_concurrent_generation_does_not_mutate_while_locked`, `test_two_runs_at_once_do_not_mix` |
| One broken module | No file of any module changes | `test_a_failure_in_one_module_leaves_the_whole_project_as_it_was` |
| A write fails halfway | Every file that already changed gets its old content back | `test_a_failed_write_puts_every_file_back` |
| The process dies while it writes | The manifest already names the new files, so the next run owns them and finishes | `test_a_run_that_died_while_writing_is_finished_by_the_next_one` |

### 🧰 The Support Folder

`polyglue support` replaces a whole folder, so it checks that the folder is its own.

| Risk | Protection | Negative test |
| --- | --- | --- |
| The support folder is someone else's folder | A folder without a PolyGlue support manifest is never replaced | `test_a_folder_polyglue_did_not_write_stays_as_it_is` |
| The support folder is a symlink | Rejected | `test_a_symlink_never_leads_the_support_elsewhere` |
| A planted backup folder or backup symlink | The backup must be a folder PolyGlue wrote, or the command stops | `test_a_planted_backup_symlink_is_rejected_without_following_it`, `test_a_planted_backup_without_a_manifest_is_never_discarded` |
| The exchange of the folders fails | The old folder returns | `test_a_failed_exchange_puts_the_old_folder_back` |
| Installed support files that differ from the generator release | Rejected | `test_rejects_incomplete_or_changed_installed_support` |

### 🚨 Manifest Tampering

| Risk | Protection | Negative test |
| --- | --- | --- |
| A manifest that is not JSON, too large or deeply nested | Read with a size cap and rejected | `test_a_damaged_manifest_is_never_trusted`, `test_an_invalid_inventory_in_the_manifest_authorizes_nothing`, `test_a_deeply_nested_manifest_is_rejected_without_replacing_the_bundle` |
| A manifest of another format | Rejected | `test_a_damaged_manifest_is_never_trusted` |
| A manifest listing `../escape`, reserved names, duplicates or bad hashes | Rejected, also with `--overwrite-owned` | `test_a_damaged_manifest_is_never_trusted`, `test_an_invalid_inventory_in_the_manifest_authorizes_nothing` |
| A manifest that names an output folder outside the project | Nothing is deleted there | `test_a_manifest_never_deletes_files_outside_the_project` |

The manifest is the ownership record of the project. Anyone who can edit it can already edit the files it lists, so a forged entry for an existing file lets the next generation replace or delete that file. This is by design and needs write access to the project.

## 🚨 ABI Mismatch at the Language Boundary

Every language reaches the shared C core, so the core's checks protect every host. Each call that enters an implementation passes the contract fingerprint and the size of the method table the caller expects.

| Risk | Protection | Negative test |
| --- | --- | --- |
| A descriptor from another ABI version | `POLYGLUE_INCOMPATIBLE_ABI` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c` |
| A missing or malformed descriptor | `POLYGLUE_INVALID_DESCRIPTOR` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/typed-values.cpp` |
| A caller built from another contract | `POLYGLUE_INCOMPATIBLE_CONTRACT` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/service-slots.c` |
| A caller expecting a wider method table | `POLYGLUE_INCOMPATIBLE_ABI` | `tests/native/provider-lifetime.c`, `tests/native/provider-views.c`, `tests/native/service-slots.c` |
| A stale or foreign handle | `POLYGLUE_STALE_HANDLE`, `POLYGLUE_INVALID_ORIGIN` or `POLYGLUE_WRONG_HANDLE_KIND` | `tests/native/context-reference.c`, `tests/native/provider-lifetime.c`, `tests/native/attachment-lifecycle.cpp` |
| A WASM module built with another version of the support, or without `HEAPU8` | `PolyGlueStatus.IncompatibleAbi` from `PolyGlue.load` | `tests/wasm/support-check.mjs` in the WASM workflow |
| A missing app binary, a second load from another location or a call before the load | `MissingBinary` naming the file, `InvalidState` and `NotReady` from JavaScript and Dart Web, and `missingBinary` recorded once per isolate in Dart | `tests/wasm/support-check.mjs`, `examples/dart/web/app/web/main.dart`, `examples/dart/binary_check.dart` |
| A WASM module compiled from another contract | `PolyGlueStatus.IncompatibleContract` | `tests/wasm/support-check.mjs` |
| A malformed value from a WASM module, such as text that is not UTF-8 or a count past the end | `PolyGlueStatus.InvalidDescriptor` | `tests/wasm/support-check.mjs` |
| A Dart app binary of the same name built for another ABI | `PolyGlueStatus.incompatibleAbi` on every call | `examples/dart/binary_check.dart` in the Dart workflow |

C++, Swift, Objective-C, Kotlin, Java and Python compile their native code against the generated headers of the same project, so their ABI version is fixed at build time, and the contract and table checks above apply to every call they make. C# and Python open the app binary at run time, so their first call compares the contract of every generated module with the binary and fails with `IncompatibleContract` when they differ.

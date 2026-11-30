# Conformance inventory and evidence

The conformance harness defines which cross-language results PolyGlue must prove and checks the evidence that CI jobs record. It never reads generator output or backend capability claims.

## Inventory

`conformance/profile.json` lists the platforms with their runtime evidence kind and hosts, the excluded ordered pairs with their technical reasons, and the case categories from [section 17.4](../PROJECT.md#174-conformance-inventory-and-evidence). Each category names its usages and the cases of each type.

`conformance/inventory.json` is derived from the profile and checked in. It lists every case ID, such as `scalars.int64.minimum`, with its usages, and every feasible ordered pair of distinct hosts on each platform. A required result is one case, one usage and one pair.

~~~bash
uv run --locked python tools/conformance.py inventory
uv run --locked python tools/conformance.py inventory --check
~~~

The Python tests fail when the checked-in inventory differs from the profile.

## Evidence

A job writes a JSON list of results. Each result names `case`, `usage`, `consumer`, `provider`, `platform`, `runtime`, `stage`, `disposition`, `revision`, `fixture`, `abi_profile` and `log`, and an unsupported result also gives a `reason`. Stages are `planned`, `implemented`, `compiled` and `executed`. Dispositions are `passed`, `failed`, `blocked` and `unsupported`.

~~~bash
uv run --locked python tools/conformance.py verify --revision "$GITHUB_SHA" results/*.json
~~~

Verification fails on a missing, duplicate, skipped, failed or blocked result. It also fails on a case or pair that is not in the inventory, evidence from another revision, a runtime that does not match the platform, a passed result that was not executed, or an unsupported result without a reason. It prints a count for each stage and disposition.

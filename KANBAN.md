# Project Kanban

<!-- KANBAN:BOARD:START -->

| TODO (8 tasks) | DOING (0 tasks) | BLOCKED (1 task) | REVIEW (0 tasks) | TESTING (0 tasks) | DONE (2 tasks, 30 days) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **[KB-001 · Bootstrap locked Python tooling and CI](#kb-001)**<br>🔴 critical · `build` · 5/10 | — | **[KB-010 · Authorize and prepare optional paid cloud batches](#kb-010)**<br>🟠 high · `build` · 4/10 | — | — | **[KB-011 · Predeclare source symbols](#kb-011)**<br>🔴 critical · `feature` · 4/10 |
| **[KB-002 · Complete compiler and IDL semantics](#kb-002)**<br>🔴 critical · `feature` · 9/10 | — | — | — | — | **[KB-009 · Normalize typed module headers and imports](#kb-009)**<br>🔴 critical · `feature` · 3/10 |
| **[KB-003 · Complete configuration and source generation](#kb-003)**<br>🔴 critical · `feature` · 9/10 | — | — | — | — | — |
| **[KB-004 · Implement shared native runtime and ABI](#kb-004)**<br>🔴 critical · `feature` · 10/10 | — | — | — | — | — |
| **[KB-005 · Implement all language and platform backends](#kb-005)**<br>🔴 critical · `feature` · 10/10 | — | — | — | — | — |
| **[KB-008 · Complete CI matrix and ten final reviews](#kb-008)**<br>🔴 critical · `test` · 10/10 | — | — | — | — | — |
| **[KB-006 · Complete build and package orchestration](#kb-006)**<br>🟠 high · `feature` · 9/10 | — | — | — | — | — |
| **[KB-007 · Complete optional deployment](#kb-007)**<br>🟡 medium · `feature` · 7/10 | — | — | — | — | — |

<!-- KANBAN:BOARD:END -->

## Cards

<!-- KANBAN:CARDS:START -->

### KB-001

- **Title:** Bootstrap locked Python tooling and CI
- **Status:** todo
- **Type:** build
- **Priority:** critical
- **Complexity:** 5

#### Description

PROJECT.md 22.1 and 19: establish uv package resources, stable locked dependencies, Ruff and actual independent generator CI.

#### Acceptance criteria

- [ ] Installed CLI and wheel/sdist checks, exact statement and branch coverage, verified runner results.

#### Attachments

- None

### KB-002

- **Title:** Complete compiler and IDL semantics
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 9

#### Description

PROJECT.md 22.2: finish typed AST, imports, declarations, resolution, diagnostics and canonical IR.

#### Acceptance criteria

- [ ] Resolve valid modules and reject invalid contracts with precise source diagnostics.

#### Attachments

- None

### KB-003

- **Title:** Complete configuration and source generation
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 9

#### Description

PROJECT.md 22.3–22.5: module/library graph, defaults, types, templates and transactional outputs.

#### Acceptance criteria

- [ ] Deterministic generation, validated ownership, all required mappings and override tests.

#### Attachments

- None

### KB-004

- **Title:** Implement shared native runtime and ABI
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 10

#### Description

PROJECT.md 22.6: C11 ABI, C++20 support, lifecycle, buffers, async and registry.

#### Acceptance criteria

- [ ] Native execution, ownership and concurrency regressions, sanitizer evidence.

#### Attachments

- None

### KB-005

- **Title:** Implement all language and platform backends
- **Status:** todo
- **Type:** feature
- **Priority:** critical
- **Complexity:** 10

#### Description

PROJECT.md 22.7 and 22.9: bidirectional adapters and real application fixtures.

#### Acceptance criteria

- [ ] Every required target compiles and executes on the actual host, with device evidence separated.

#### Attachments

- None

### KB-006

- **Title:** Complete build and package orchestration
- **Status:** todo
- **Type:** feature
- **Priority:** high
- **Complexity:** 9

#### Description

PROJECT.md 22.8: P1 native build and packaging.

#### Acceptance criteria

- [ ] Verified native artifacts and independent installed-consumer tests.

#### Attachments

- None

### KB-007

- **Title:** Complete optional deployment
- **Status:** todo
- **Type:** feature
- **Priority:** medium
- **Complexity:** 7

#### Description

PROJECT.md 20.10 and 22.10: P2 deploy with exact manifest and conditional writes.

#### Acceptance criteria

- [ ] Network-free tests and explicit authorization for real cloud delivery.

#### Attachments

- None

### KB-008

- **Title:** Complete CI matrix and ten final reviews
- **Status:** todo
- **Type:** test
- **Priority:** critical
- **Complexity:** 10

#### Description

PROJECT.md 18, 19, 21 and 22: independent acceptance inventory, full matrix and final reviews.

#### Acceptance criteria

- [ ] Every mandatory gate passes on exact candidate SHA; ten complete reviews with fixes and retests.

#### Attachments

- None

### KB-009

- **Title:** Normalize typed module headers and imports
- **Status:** done
- **Type:** feature
- **Priority:** critical
- **Complexity:** 3
- **Finished:** 2026-11-28

#### Description

PROJECT.md 4.3 and 4.8: flatten import paths and preserve immutable logical import data and source spans.

#### Acceptance criteria

- [x] All four import forms, module annotation handling, source positions and long flat paths are verified.

#### Verification

Local Linux, Python 3.13.5 and Lark 1.3.1: 23 pytest cases passed; 75/75 statements and 24/24 branches covered. GitHub Actions and other hosts are not verified. This is a partial compiler slice, not section 22.2 completion.

#### Attachments

- None

### KB-010

- **Title:** Authorize and prepare optional paid cloud batches
- **Status:** blocked
- **Type:** build
- **Priority:** high
- **Complexity:** 4
- **Blocked from:** todo
- **Blocker:** No approved paid budget or verified cloud provider access; local controller lacks AWS, Azure and Google Cloud CLIs.
- **Unblock action:** Use free local/GitHub-hosted checks first; obtain owner approval and verified access only if a paid batch is required.

#### Description

Use Cloud Batch after local and GitHub-hosted capacity is insufficient.

#### Acceptance criteria

- [ ] Owner-approved hard monthly budget, provider access checks and a reviewed cost/cleanup plan.

#### Attachments

- None

### KB-011

- **Title:** Predeclare source symbols
- **Status:** done
- **Type:** feature
- **Priority:** critical
- **Complexity:** 4
- **Finished:** 2026-11-28

#### Description

PROJECT.md 4.7.1, 4.8 and 22.2: extract typed declaration headers for all grammar declaration kinds and build a case-sensitive source symbol table before resolving imports or types.

#### Acceptance criteria

- [x] Preserve declaration name, kind, visibility and source span, including async callbacks and specialization aliases.
- [x] Detect duplicate logical identities across files with both source locations; enforce a positive declaration limit and deterministic ordering.

#### Verification

Local Linux, Python 3.13.5 and Lark 1.3.1: all 29 pytest cases passed, 148/148 statements and 36/36 branches covered. This is source predeclaration only; full AST bodies, prebuilt symbols, import resolution and semantic validation remain pending under KB-002. No GitHub Actions execution or other platform verification is claimed.

#### Attachments

- None

<!-- KANBAN:CARDS:END -->

## Working agreements

### Scope and flow

- **Scope:** PolyGlue implementation and acceptance under PROJECT.md section 22.
- **Start boundary:** First actual entry into doing.
- **Finish boundary:** Accepted outcome and applicable verification recorded before done.
- **Active WIP limit:** 1, an initial single-worker policy. Agree shared-team capacity explicitly.
- **WIP membership:** Started, unfinished cards in doing, review and testing, plus started blocked cards. Archived cards never count.
- **Service expectation:** Not established. No measured forecast is available.
- **Time convention:** UTC unless the project agrees another explicit timezone.
- **Version control:** Versioned at the owner's explicit request.
- **Updates:** The board changes right after every change of work on a card, before the report and the next task, with the record and its cell in the same edit. A worker who is not the agreed board writer reports the change to that writer at once.
- **Sensitive data:** None. No credentials, keys, tokens, passwords, connection strings, IP addresses, internal or private host names, signed or expiring URLs, personal or customer data, e-mail addresses, account ids or private absolute paths. Name things by role or variable name. The name or handle of a card's owner, contact or decision maker is allowed.

### Board rules

- **Layout:** The title `# Project Kanban` and the board open the file. Active card records follow in numeric ID order, then these agreements, then the archive as the last section.
- **Next ID:** KB-012. A new card takes the larger of the highest retained ID plus one and this value. Advance it with every new card and never reuse or renumber an ID, even after the archive is cleared.
- **Records:** Card records are the source of truth. Update the board and records together through direct Markdown edits.
- **Cells:** One card per cell with its linked ID and title, priority, type and complexity. Unused cells hold `—`.
- **Column counts:** Each column header shows its number of cards on the board, such as `TODO (3 tasks)`, `TODO (1 task)` or `TODO (0 tasks)`. DONE also shows the window, such as `DONE (12 tasks, 30 days)`, or only the count with `Done window: all`. Archived cards are not counted. Every edit that changes a column updates its count in the same edit.
- **Card links:** Each card heading is `### KB-nnn` alone, followed by its `Title` field. Links use the lowercase ID, such as `#kb-001`, so a title change breaks no link. No HTML anchors.
- **Terms:** Types use common work-item words such as feature, bug, fix or hotfix. Common status and priority words map to the six statuses and four priorities. Canceled or duplicate work is a withdrawal, not done. A word never blocks an edit.
- **Column order:** TODO, DOING, BLOCKED, REVIEW and TESTING put the highest priority on top: critical → high → medium → low, then numeric ID ascending.
- **DONE order:** Most recently finished on top: Finished date descending, then numeric ID descending. `unknown` dates go at the bottom.
- **Unblock:** A blocked card returns to the column in its Blocked from field, and its blocked fields are removed.
- **Moves:** Only the affected columns change, with their header counts, plus done-window archiving. Cells below a departing card move up one row, and cells below an inserted card move down one row.
- **Done window:** 30 calendar days, shown in the DONE header. A card finished on 2026-10-25 stays through 2026-11-24. The first edit on or after 2026-11-25 archives it. Check the window on every edit. An older done card gets `Archived` with the date, loses its cell and moves to the end of the archive. A shorter window archives more cards at once. A longer one does not restore archived cards.
- **Finished:** Required on every done card, with the actual completion date or `unknown`. A completion reported or observed today uses today's date, unless the person gives an earlier actual date. Unknown dates keep the card on the board, at the bottom of DONE.
- **Priority change:** Move the cell to its new priority position within its column. A done card keeps its place.
- **Reopen:** Remove Finished and any Archived field, move an archived record back to Cards, record why and place the cell by its new column's rule.
- **Priority labels:** 🔴 critical, 🟠 high, 🟡 medium, 🟢 low.
- **Archive:** Archived records live only below `## Archive`, each added at the end when archived. Deleting everything below that heading clears old work, and the next edit restores the marker. Delete archived records only on request.
- **Withdrawal:** A canceled, duplicate or replaced card keeps its last status, gets Archived with the date, a `Closed as` value and the reason, and moves to the archive.
- **Restore:** Only on request. Remove Archived, and `Closed as` for a withdrawn card, move the record back to Cards in ID order and place the cell by its column's rule. A done card still outside the window stays archived.

## Archive

<!-- KANBAN:ARCHIVE -->

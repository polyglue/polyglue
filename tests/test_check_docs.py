import importlib.util
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location("check_docs", ROOT / "tools" / "check-docs.py")
assert SPEC is not None and SPEC.loader is not None
docs = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(docs)


def write(root: Path, name: str, text: str) -> Path:
    path = root / name
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")
    return path


def messages(root: Path) -> list[str]:
    checker = docs.DocsChecker(root)
    return [finding.render(root) for finding in checker.check(checker.markdown_paths())]


def test_links_and_anchors_resolve_against_files_and_github_heading_slugs(tmp_path):
    write(tmp_path, "guide.md", "# Getting `started` with C++\n\n## Step 1: install\n\n## Step 1: install\n\nSee [this](#getting-started-with-c) and [again](#step-1-install-1).\n")
    write(tmp_path, "README.md", "[Guide](guide.md#step-1-install) [site](https://example.com) [mail](mailto:a@b.c) [image](missing.png) [bad](guide.md#nowhere) `[code](absent.md)`\n")

    assert messages(tmp_path) == ["README.md:1: Link target missing.png does not exist", "README.md:1: Link anchor #nowhere is not a heading in guide.md"]


def test_full_links_to_the_repository_resolve_against_its_files(tmp_path):
    address = "https://github.com/polyglue/polyglue/blob/main"
    write(tmp_path, "docs/guide.md", "# Guide\n")
    write(tmp_path, "docs/index.md", f"[Guide]({address}/docs/guide.md#guide) [bad]({address}/docs/guide.md#nowhere)\n[gone]({address}/guide.md)\n")

    assert messages(tmp_path) == ["docs/index.md:1: Link anchor #nowhere is not a heading in docs/guide.md", f"docs/index.md:2: Link target {address}/guide.md does not exist"]


def test_fences_need_a_label_and_a_closing_line(tmp_path):
    write(tmp_path, "a.md", "```\nplain\n```\n\n````markdown\n```\n[inside](absent.md)\n```\n````\n")
    write(tmp_path, "b.md", "```bash\necho open\n")

    assert messages(tmp_path) == ["a.md:1: Code fence has no language label", "b.md:1: Code fence is never closed"]


def test_documented_polyglue_commands_must_parse(tmp_path):
    text = "```bash\npolyglue generate --config m.yaml --target cpp\nuv run --locked polyglue validate --json\n$ polyglue --version\npolyglue generate --unknown\npolyglue launch\npolyglue generate \\\n  --config m.yaml\npolyglue generate --config 'open\n```\n\n```text\npolyglue anything goes here\n```\n"
    write(tmp_path, "c.md", text)

    assert messages(tmp_path) == ["c.md:5: Documented command is not accepted by the polyglue CLI: polyglue generate --unknown", "c.md:6: Documented command is not accepted by the polyglue CLI: polyglue launch", "c.md:9: Documented command is not accepted by the polyglue CLI: polyglue generate --config 'open"]


def test_ignored_folders_are_not_checked_and_main_reports_the_count(tmp_path, monkeypatch, capsys):
    write(tmp_path, "build/out.md", "```\n```\n")
    write(tmp_path, "ok.md", "# Fine\n")
    monkeypatch.setattr(sys, "argv", ["check-docs.py", "--root", str(tmp_path)])

    assert docs.main() == 0
    assert capsys.readouterr().out == "Checked 1 Markdown files: 0 findings\n"

    write(tmp_path, "bad.md", "[x](gone.md)\n")

    assert docs.main() == 1
    assert capsys.readouterr().out == "bad.md:1: Link target gone.md does not exist\nChecked 2 Markdown files: 1 findings\n"

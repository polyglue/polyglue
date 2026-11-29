.PHONY: sync lint format test dist

sync:
	uv sync --locked

lint:
	uv run --locked ruff check .
	uv run --locked ruff format --check .

format:
	uv run --locked ruff format .

test:
	uv run --locked pytest
	uv run --locked python tools/check-coverage.py

dist:
	uv build --no-sources

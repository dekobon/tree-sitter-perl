# Selecting validation checks

Run commands from the repository root. For changes, run `python3 scripts/validate.py`
and `git diff --check` as required by [CONTRIBUTING.md](../CONTRIBUTING.md).
The validator checks release metadata, identity and changelog consistency.
Select additional checks below for each affected area. Report unavailable prerequisites and untested platforms.

## Parser and consumers

Use `npm ci` to install locked dependencies when needed. See [Development](../README.md#development)
for generation, corpus, examples, scanner compilation, binding and WASM commands.

- Grammar: regenerate, review generated changes and run corpus and example tests.
- Scanner: run the C scanner test, corpus, examples and locked Rust tests for incremental parsing.
  For changes affecting dash-key performance, include `npm run test:scaling`.
- Trees, fields and queries: inspect `src/node-types.json` and query captures. In a clean virtual
  environment run `python -m pip install '.[core]'` and `python bindings/python/tests/test_binding.py`.
- Binding: rebuild and test the affected consumer. For Node types run `npm run test:types`.
  For shared native changes check all affected bindings and report remaining CI coverage.

## Release tooling

Install the test dependency with `python3 -m pip install -r scripts/requirements-test.txt`
in a virtual environment. Run `python3 -m unittest discover -s scripts` and `bash test/release-recovery.sh`.
For a candidate, follow the [release guide](cutting-a-release.md) for versioned checks and required evidence.

## Documentation and agent instructions

Check changed links and run the Markdown and spelling checks in the
[quality job](../.github/workflows/build.yml). For agent changes install the test dependency above,
run `python3 -m unittest discover -s scripts -p test_agent_instructions.py` and try the
[routing examples](agent-delegation.md#evaluate-the-workflow). Documentation alone needs no parser rebuild.

# Contributing

Start with the [README](README.md#development). Use the locked CLI and add a
minimal corpus or binding example before fixing a bug. For ambiguous Perl,
include the closest valid alternative. For scanner changes test serialization,
partial edits and full parses. Verify query captures against the installed
Python package. Avoid broad formatting changes in generated diffs.

Run `python3 scripts/validate.py`, `git diff --check` and the relevant
binding checks. See [validation by change type](docs/validation.md).
When generated files drift, CI uploads a `parser.patch` for
review. Regenerate locally before committing. Keep fork package identities
out of the generated grammar symbol and Tree-sitter scope.

Use signed commits and a GitHub noreply email. Reference upstream issues
with their full URLs. Include the regression case, validation commands and
any untested platforms in the pull request. Update [the changelog](CHANGELOG.md)
for user-facing changes. See the [release guide](docs/cutting-a-release.md)
for version changes. Changes should be easy to contribute back upstream.

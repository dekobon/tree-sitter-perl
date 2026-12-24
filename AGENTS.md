# Working on tree-sitter-perl

- Follow [CONTRIBUTING.md](CONTRIBUTING.md) and preserve upstream attribution.
- Edit `grammar.js` and `src/scanner.c` directly. Regenerate `src/parser.c`,
  JSON descriptors and runtime headers with the locked CLI. Do not run
  `tree-sitter init --update` in the working tree; it replaces custom bindings.
- Keep native wrappers, six bindings, editor queries and release checks in sync.
  Read [the migration guide](docs/migration.md) before changing public names.
- For parser fixes follow [the regression workflow](.claude/skills/fix-issue/SKILL.md).
  For release reviews use [the artifact checklist](.claude/skills/review-release/SKILL.md).
- Sign commits with the configured noreply identity. Tagging, pushing and
  publication require explicit maintainer approval.

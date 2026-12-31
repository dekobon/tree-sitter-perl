# Working on tree-sitter-perl

- Follow [CONTRIBUTING.md](CONTRIBUTING.md) and preserve upstream attribution.
- Edit `grammar.js` and `src/scanner.c` directly. Regenerate `src/parser.c`,
  JSON descriptors and runtime headers with the locked CLI. Do not run
  `tree-sitter init --update` in the working tree; it replaces custom bindings.
- Sign commits with the configured noreply identity. Tagging, pushing and
  publication require explicit maintainer approval.

## Select the workflow

Load the relevant skill once by ID or read its linked file if skill loading is unavailable.

| Task | Guidance |
|---|---|
| Parser defect or incremental failure | [perl-parser-fix](.claude/skills/perl-parser-fix/SKILL.md) |
| Release readiness or artifact review | [perl-release-review](.claude/skills/perl-release-review/SKILL.md) |
| Public name, tree or package change | Read the [migration guide](docs/migration.md); check affected consumers and queries. |
| Bindings, documentation or agent changes | Use the [validation guide](docs/validation.md) for the affected files. |

Report evidence, commands run, failures and skipped checks. Keep native wrappers,
the six bindings, editor queries and release checks consistent with any public changes.

## Delegation

Handle small tasks directly. For independent work or review, follow the
[delegation guide](docs/agent-delegation.md). Never dispatch `mythos-review`,
`security` or `argon-review`, including through shared skills. Give Fable one
bounded question with explicit files and a stopping condition. Assign each file
to one writer, keep reviewers read-only and check progress at each stage.
The primary agent owns integration, verification and the final decision.

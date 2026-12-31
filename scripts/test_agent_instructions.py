"""Check the repository's shared instructions and discoverable project skills."""

import json
import re
import unittest
from pathlib import Path

import yaml

ROOT = Path(__file__).resolve().parents[1]
SKILLS = ROOT / ".claude/skills"
AGENTS = ROOT / "AGENTS.md"


class AgentInstructionsTests(unittest.TestCase):
    def test_excluded_agents(self):
        config = json.loads((ROOT / ".opencode/opencode.json").read_text())
        instructions = AGENTS.read_text()
        excluded = ("mythos-review", "security", "argon-review")
        for agent in excluded:
            self.assertIn(f"`{agent}`", instructions)
        # OpenCode uses the last matching rule. Keep explicit exclusions last
        # so a broader project permission cannot silently override them.
        self.assertCountEqual(
            config["permissions"][-len(excluded) :],
            [
                {"action": "subagent", "resource": agent, "effect": "deny"}
                for agent in excluded
            ],
        )

    def test_claude_import(self):
        self.assertIn("@AGENTS.md", (ROOT / "CLAUDE.md").read_text().splitlines())

    def test_skill_metadata_and_routing(self):
        routes = AGENTS.read_text()
        names = set()
        for directory in SKILLS.iterdir():
            # Renaming a skill can leave an empty directory in an existing checkout.
            if not directory.is_dir() or not any(directory.iterdir()):
                continue
            with self.subTest(skill=directory.name):
                path = directory / "SKILL.md"
                self.assertTrue(path.is_file(), f"Missing {path}")
                text = path.read_text()
                self.assertTrue(text.startswith("---\n"))
                header, separator, body = text[4:].partition("\n---\n")
                self.assertTrue(separator and body.strip(), "missing delimiter or body")
                metadata = yaml.safe_load(header)
                self.assertIsInstance(metadata, dict)
                name = metadata.get("name")
                self.assertEqual(name, directory.name)
                self.assertRegex(name, r"^[a-z0-9]+(-[a-z0-9]+)*$")
                self.assertNotIn(name, names)
                names.add(name)
                description = metadata.get("description")
                self.assertIsInstance(description, str)
                self.assertTrue(description.strip())
                self.assertIn(f"[{name}]({path.relative_to(ROOT).as_posix()})", routes)
        self.assertTrue(names)

    def test_local_references(self):
        documents = [
            AGENTS,
            ROOT / "docs/agent-delegation.md",
            ROOT / "docs/validation.md",
        ]
        for path in [*documents, *SKILLS.glob("*/SKILL.md")]:
            text = path.read_text()
            for link in re.findall(r"\]\(([^)#]+)", text):
                if "://" not in link:
                    with self.subTest(document=path.name, link=link):
                        self.assertTrue((path.parent / link).exists(), link)
            for script in re.findall(
                r"(?<![\w/])((?:scripts|test)/[\w.-]+\.(?:py|sh))\b", text
            ):
                with self.subTest(document=path.name, script=script):
                    self.assertTrue((ROOT / script).is_file(), script)

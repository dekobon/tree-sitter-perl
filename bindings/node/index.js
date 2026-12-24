import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";
import load from "node-gyp-build";

const root = fileURLToPath(new URL("../..", import.meta.url));

const standalone = typeof process.versions.bun === "string" && Bun.isStandaloneExecutable;
// Bun needs static references to embed both resources in a standalone executable.
const binding = standalone
  ? require(`../../prebuilds/${process.platform}-${process.arch}/tree-sitter-perl.node`)
  : load(root);
binding.nodeTypeInfo = standalone
  ? require("../../src/node-types.json")
  : createRequire(import.meta.url)("../../src/node-types.json");

const queries = [
  ["HIGHLIGHTS_QUERY", `${root}/queries/highlights.scm`],
  ["INJECTIONS_QUERY", `${root}/queries/injections.scm`],
  ["LOCALS_QUERY", `${root}/queries/locals.scm`],
  ["TAGS_QUERY", `${root}/queries/tags.scm`],
  ["FOLDS_QUERY", `${root}/queries/folds.scm`],
  ["INDENTS_QUERY", `${root}/queries/indents.scm`],
];

for (const [prop, path] of queries) {
  Object.defineProperty(binding, prop, {
    configurable: true,
    enumerable: true,
    get() {
      delete binding[prop];
      try {
        binding[prop] = readFileSync(path, "utf8");
      } catch { }
      return binding[prop];
    }
  });
}

export default binding;

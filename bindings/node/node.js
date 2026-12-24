import { readFileSync } from "node:fs";
import { createRequire } from "node:module";
import load from "node-gyp-build";

export function loadBinding(root) {
  const binding = load(root);
  binding.nodeTypeInfo = createRequire(import.meta.url)("../../src/node-types.json");
  return binding;
}

export const readQuery = (name, root) => readFileSync(`${root}/queries/${name}.scm`, "utf8");

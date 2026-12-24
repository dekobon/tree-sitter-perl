import load from "node-gyp-build";
// Explicit imports let Bun include these resources in `bun build --compile`.
import highlights from "../../queries/highlights.scm" with { type: "text" };
import injections from "../../queries/injections.scm" with { type: "text" };
import locals from "../../queries/locals.scm" with { type: "text" };
import tags from "../../queries/tags.scm" with { type: "text" };
import folds from "../../queries/folds.scm" with { type: "text" };
import indents from "../../queries/indents.scm" with { type: "text" };

const queries = { highlights, injections, locals, tags, folds, indents };
export const readQuery = name => queries[name];

function embeddedBinding() {
  const failures = [];
  if (process.platform === "linux") {
    try {
      return require(`../../prebuilds/linux-${process.arch}/tree-sitter-perl.glibc.node`);
    } catch (error) {
      // Local prebuildify builds do not necessarily carry a libc tag.
      failures.push(error);
    }
  }
  try {
    return require(`../../prebuilds/${process.platform}-${process.arch}/tree-sitter-perl.node`);
  } catch (error) {
    failures.push(error);
    throw new AggregateError(failures, "No compatible embedded Perl grammar prebuild", { cause: error });
  }
}

export function loadBinding(root) {
  const binding = Bun.isStandaloneExecutable ? embeddedBinding() : load(root);
  binding.nodeTypeInfo = require("../../src/node-types.json");
  return binding;
}

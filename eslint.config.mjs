import js from "@eslint/js";

const globals = names => Object.fromEntries(names.split(" ").map(name => [name, "readonly"]));

export default [
  js.configs.recommended,
  {
    files: ["grammar.js"],
    languageOptions: {
      globals: globals("alias choice field grammar optional prec repeat repeat1 seq token"),
    },
    rules: {
      "no-unused-vars": ["error", { argsIgnorePattern: "^\\$$" }],
      // Tree-sitter consumes the regex source, not JavaScript's compiled regex.
      "no-useless-escape": "off",
    },
  },
  {
    files: ["bindings/node/*.js", "test/wasm.mjs", "test/dash-key-scaling.mjs"],
    languageOptions: { globals: globals("Bun console process require URL") },
  },
];

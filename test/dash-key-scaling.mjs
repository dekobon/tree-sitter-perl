import Parser from "tree-sitter";
import language from "../bindings/node/index.js";

const parser = new Parser();
parser.setLanguage(language);

// Quadrupling input should cost roughly 4x. Quadratic parsing approaches 16x.
const sizes = [100, 200, 400];
const maxGrowth = 9;
const cases = [
  ...["-and", "-not", "-or", "-foo", "-text", "name", "'-and'"].map(key => ({
    name: key, source: size => `${key} => `.repeat(size), dash: key.startsWith("-"),
  })),
  { name: "mixed", source: size => "-and => -text => ".repeat(size / 2), dash: true },
  { name: "logical and", source: size => "$a and ".repeat(size), logical: true },
];

function measure(source) {
  for (let i = 0; i < 2; i++) parser.parse(source);
  const times = [];
  let tree;
  for (let i = 0; i < 7; i++) {
    const start = process.hrtime.bigint();
    tree = parser.parse(source);
    times.push(Number(process.hrtime.bigint() - start));
  }
  times.sort((a, b) => a - b);
  return { nanos: times[Math.floor(times.length / 2)], tree };
}

const failures = new Set();
function checkTree(root, source, testCase, size, malformed, label) {
  if (root.startIndex !== 0 || root.endIndex !== source.length) {
    failures.add(`${label}: incomplete tree`);
  }
  if (root.hasError !== malformed) failures.add(`${label}: unexpected hasError=${root.hasError}`);
  const expectedCommas = testCase.logical ? 0 : size;
  const commas = root.descendantsOfType("fat_comma").length;
  if (commas !== expectedCommas) failures.add(`${label}: found ${commas} fat commas, expected ${expectedCommas}`);
  const keys = root.descendantsOfType("dash_bareword").length;
  const expectedKeys = testCase.dash ? size : 0;
  if (keys !== expectedKeys) failures.add(`${label}: found ${keys} dash keys, expected ${expectedKeys}`);
  if (malformed) {
    const errors = root.descendantsOfType("ERROR");
    const expected = testCase.logical ? "and )" : ")";
    if (errors.length !== 1 || errors[0].text !== expected || errors[0].endIndex !== source.length - 1) {
      failures.add(`${label}: expected one error confined to the final ${JSON.stringify(expected)}`);
    }
  }
}

for (const testCase of cases) {
  for (const malformed of [false, true]) {
    const label = `${testCase.name}, ${malformed ? "malformed" : "valid"}`;
    for (let attempt = 1; attempt <= 2; attempt++) {
      const times = sizes.map(size => {
        const source = "$x = " + testCase.source(size) + (malformed ? ");" : "1;");
        const { nanos, tree } = measure(source);
        checkTree(tree.rootNode, source, testCase, size, malformed, `${label}, ${size}`);
        return nanos;
      });
      const growth = times[2] / times[0];
      console.log(`${label}: ${times.map(n => (n / 1e6).toFixed(3)).join(" / ")} ms; 400/100 = ${growth.toFixed(2)}x`);
      if (growth <= maxGrowth) break;
      if (attempt === 2) failures.add(`${label}: growth exceeded ${maxGrowth}x twice`);
    }
  }
}

if (failures.size) {
  console.error([...failures].join("\n"));
  process.exitCode = 1;
}

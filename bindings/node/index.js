import { loadBinding, readQuery } from "#platform";
import { fileURLToPath } from "node:url";

const root = fileURLToPath(new URL("../..", import.meta.url));

const binding = loadBinding(root);

for (const name of ["highlights", "injections", "locals", "tags", "folds", "indents"]) {
  const prop = `${name.toUpperCase()}_QUERY`;
  Object.defineProperty(binding, prop, {
    configurable: true,
    enumerable: true,
    get() {
      return binding[prop] = readQuery(name, root);
    },
    set(value) {
      Object.defineProperty(binding, prop, { value, writable: true });
    }
  });
}

export default binding;

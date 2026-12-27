type BaseNode = {
  type: string;
  named: boolean;
};

type ChildNode = {
  multiple: boolean;
  required: boolean;
  types: BaseNode[];
};

type NodeInfo = BaseNode & {
  subtypes?: BaseNode[];
  fields?: { [name: string]: ChildNode };
  children?: ChildNode;
  extra?: boolean;
  root?: boolean;
};

/**
 * The tree-sitter language object for this grammar.
 *
 * @see {@linkcode https://tree-sitter.github.io/node-tree-sitter/interfaces/Parser.Language.html Parser.Language}
 *
 * @example
 * import Parser from "tree-sitter";
 * import Perl from "@dekobon/tree-sitter-perl";
 *
 * const parser = new Parser();
 * parser.setLanguage(Perl);
 */
declare const binding: {
  /**
   * The inner language object.
   * @private
   */
  language: unknown;

  /**
   * The content of the `node-types.json` file for this grammar.
   *
   * @see {@linkplain https://tree-sitter.github.io/tree-sitter/using-parsers/6-static-node-types Static Node Types}
   */
  // Keep the peer's Language contract for setLanguage and Query. Its 0.25
  // metadata type differs from the JSON, so expose the generated shape first.
  nodeTypeInfo: NodeInfo[] & import("tree-sitter").Language["nodeTypeInfo"];

  /** The syntax highlighting query for this grammar. */
  HIGHLIGHTS_QUERY?: string;

  /** The language injection query for this grammar. */
  INJECTIONS_QUERY?: string;

  /** The local variable query for this grammar. */
  LOCALS_QUERY?: string;

  /** The symbol tagging query for this grammar. */
  TAGS_QUERY?: string;
  FOLDS_QUERY?: string;
  INDENTS_QUERY?: string;
};

export default binding;

// Tree-sitter 0.27.3 inverts classes ending at U+10FFFF and excludes NUL
// from the result. Bound these ranges one code point earlier so the lexer
// uses its EOF flag and keeps embedded NULs. Use the regex parser's \x00.
/* eslint-disable no-control-regex */
const COMMENT_TEXT = /[\x00-\x09\x0b-\u{10fffe}]*/u;
const BACKTICK_TEXT = /[\x00-\x5f\x61-\u{10fffe}]+/u; // except `
const REGEX_ESCAPED_CHAR = /[\x00-\x09\x0b-\u{10fffe}]/u; // except LF
const REGEX_CLASS_CHAR = /[\x00-\x09\x0b-\x5b\x5e-\u{10fffe}]/u; // except LF, \, ]
const REGEX_CHAR = /[\x00-\x09\x0b-\x2e\x30-\x5a\x5d-\u{10fffe}]/u; // except LF, /, [, \
const SUBSCRIPT_TEXT = /[\x00-\x21\x23\x25-\x5b\x5d-\u{10fffe}]+/u; // except ", $, \
const SUBSCRIPT_ESCAPE = /\\[\x00-\x21\x23\x25-\u{10fffe}]/u; // except " and $
/* eslint-enable no-control-regex */

// Consume blanks before `#` separately inside and outside character classes.
// Otherwise a competing division parse can reuse a `#` token that includes
// those blanks as a comment opener, moving the comment's start (#42).
const REGEX_BLANK = /[ \t\v\f\r\uFEFF\u2060\u200B\u00A0]/;

// Higher values bind more tightly.
const PRECEDENCE = {
  // A TERM has the highest precedence in Perl.
  // They include variables, quote and quote-like operators, any expression in parentheses,
  // and any function whose arguments are parenthesized
  TERM: 100,
  ARROW_OPERATOR: 99,
  COMMENTS: 98, // comments over anything. Except in strings or regex.


  // begin of operators
  AUTO_INCREMENT_DECREMENT: 81,
  EXPONENTIATION: 80,
  SYMBOLIC_UNARY: 79,
  BINDING_OPERATORS: 78,
  BODMAS_1: 77,
  BODMAS_2: 76,
  SHIFT_OPERATORS: 75,
  NAMED_UNARY: 74,
  ISA_OPERATOR: 73,
  RELATIONAL_OPERATORS: 72,
  EQUALITY_OPERATORS: 71,
  BITWISE_AND: 70,
  BITWISE_OR_XOR: 69,
  LOGICAL_AND: 68,
  LOGICAL_ORS: 67,
  RANGE_OPERATOR: 66,
  TERNARY_OPERATOR: 65,
  ASSIGNMENT_OPERATORS: 64,
  COMMA_OPERATORS: 63,
  UNARY_NOT: 62,
  UNARY_AND: 61,
  OR_XOR: 60,
  // end of operators

  ESCAPE_SEQ: 10,

  LOWEST: 1
};

/// <reference types="tree-sitter-cli/dsl" />
// @ts-check
const modifierNames = ['if', 'unless', 'while', 'until', 'for', 'when'];

export default grammar({
  name: 'perl',

  inline: $ => [
    $.semi_colon,
  ],

  conflicts: $ => [

    [$._auto_increment_decrement],
    [$._auto_increment_decrement, $._incremented_call],
    
    [$._range_exp],
    [$._class_instance_exp],

    [$.package_name],
    [$._package_name_tail],
    [$.package_name, $.call_expression_with_bareword],
    [$.hash_ref],
    [$.array],
    [$.hash_ref, $.block],
    [$.parenthesized_argument, $.array],
    [$.function_prototype, $.array],
    [$.array_access_variable, $.array_ref],
    [$._variables, $.array_dereference],
    [$._variables, $.hash_dereference],
    [$.hash_ref, $.array_dereference],
    [$.hash_ref, $.hash_dereference],
    [$.function_definition_without_sub, $.call_expression_with_bareword],
    [$._expression, $.call_expression_with_spaced_args],
    [$._given_head, $.switch_word],
    [$._when_head, $.switch_word],
  ],

  externals: $ => [
    $._scalar_variable_external,
    $._braced_element_name,
    $._start_delimiter,
    $._end_delimiter,
    $._string_content,
    $._string_single_quoted_content,
    $._string_single_q_quoted_content,
    $._string_qq_quoted_content,
    $._string_double_quoted_content,
    $._start_delimiter_qw,
    $._element_in_qw,
    $._end_delimiter_qw,
    $._start_delimiter_regex,
    $._start_delimiter_slash,
    $._regex_pattern, // supports interpolation
    $._end_delimiter_regex,
    $._start_delimiter_search_replace,
    $._search_replace_content,
    $._separator_delimiter_search_replace,
    $._end_delimiter_search_replace,
    $._start_delimiter_transliteration,
    $._transliteration_content,
    $._separator_delimiter_transliteration,
    $._end_delimiter_transliteration,
    // heredocs
    $._imaginary_heredoc_start,
    $.heredoc_start_identifier,
    $._heredoc_content,
    $.heredoc_end_identifier,
    // end of heredocs
    $._pod_content,
    $.data_not_for_compiler,
    $._automatic_semicolon,
    // words that Perl quotes: and => 1, not => 1, -foo => 1 and $h{-foo}
    $._keyword_before_comma,
    $._keyword_in_subscript,
    $._dash_bareword_before_comma,
    $._dash_bareword_in_subscript,
    $._qq_delimiter_variable,
    $._trailing_dot_float,
    $._interpolated_index,
    $._interpolated_key,
    // the same subscripts in a string delimited by ", where \" is a quote
    $._interpolated_index_in_quotes,
    $._interpolated_key_in_quotes,
    // `method` or `func` that starts a named declaration: method foo { ... }
    $._declarator_keyword,
    // `sub` that starts a line and a named declaration after an expression
    $._sub_after_expression,
    // Keep the empty statement in `map {; ... }` distinct from a statement
    // terminator so recovery cannot insert a block at an ordinary semicolon.
    $._leading_semicolon,
    $._before_comma_and_sub,
    // `given` or `when` before `(`, or `default` before `{`, where a
    // statement can start: given ($x) { ... }, when (1) { ... }, default { ... }
    $._given_keyword,
    $._when_keyword,
    $._default_keyword,
    // nothing, after the list that follows `given` or `when`
    $._switch_list_end,
    // The zero-argument builtin followed by an arithmetic operator.
    $._time_before_arithmetic,
    $._named_unary_before_sign,
  ],
  
  extras: $ => [
    $.comments,
    /[\s\uFEFF\u2060\u200B\u00A0]/,
  ],

  precedences: $ => [

  ],

  word: $ => $.identifier,

  rules: {
    source_file: $ => repeat(choice(
      $._statement,
      $._statement_before_sub,
      alias($._file_single_line, $.single_line_statement),
    )),

    _statement: $ => prec(PRECEDENCE.LOWEST, choice(
      $.package_statement,

      $.use_no_statement,
      $.use_no_if_statement,
      $.bareword_import,
      $.use_no_subs_statement,
      $.use_no_feature_statement,
      $.use_no_version,

      $.use_constant_statement,

      $.use_parent_statement,

      $._expression_statement,
      seq($.return_expression, $.semi_colon),

      $._declaration,

      $._compound_statement,

      $.standalone_block,

      $.ellipsis_statement,
      $.special_block,

      $.heredoc_body_statement,

      $.pod_statement,

      $.label,

      // custom grammar
      $.call_expression_with_sub, // for Method::Signatures::Simple syntaxes
    )),

    // pseudocode
    // ------------
    // have start identifier as external. then parse till end of line
    // then \n, then start hereodc body.
    heredoc_initializer: $ => prec(PRECEDENCE.TERM, seq(
      $._heredoc_operator,
      $.heredoc_start_identifier,
    )),

    _heredoc_operator: $ => '<<',

    // Prefer a completed heredoc over a competing left shift, as in print <<EOF.
    heredoc_body_statement: $ => prec.dynamic(1, prec(PRECEDENCE.TERM, seq(
      $._imaginary_heredoc_start, // just to track between initializer and body start
      repeat(choice(
        $.interpolation,
        $.escape_sequence,
        $._heredoc_content,
      )),
      $.heredoc_end_identifier
    ))),

    pod_statement: $ => prec(PRECEDENCE.COMMENTS, seq(
      /=[\w]+/,
      $._pod_content,
    )),

    special_literal: $ => prec(PRECEDENCE.LOWEST, choice(
      '__FILE__',
      '__LINE__',
      '__PACKAGE__',
      '__SUB__',
      seq(
        choice(
          '__END__',
          '__DATA__',
        ),
        choice(
          $.data_not_for_compiler,
          $.pod_statement,
        ),
      ),
    )),

    use_parent_statement: $ => seq(
      'use',
      'parent',
      optional(seq($.no_require, ',')),
      choice(
        commaSeparated($, $._string),
        $.word_list_qw,
      ),
      $.semi_colon,
    ),

    use_constant_statement: $ => seq(
      'use',
      'constant',
      choice(
        seq(
          field('constant', choice($.identifier, $._string)), $._comma_operator, field('value', $._expression_list)
        ),
        field('value', $.hash_ref),
      ),
      $.semi_colon,
    ),

    special_block: $ => seq(
      optional('sub'), // but this is often frowned upon
      choice(
        'BEGIN', 'UNITCHECK', 'CHECK', 'INIT', 'END',
      ),
      field('body', $.block),
    ),

    package_statement: $ => seq(
      'package',
      $.package_name,
      optional(field('version', choice($.version, alias($.integer, $.version)))),
      choice(
        $.semi_colon,
        field('body', $.block)
      )
    ),

    ellipsis_statement: $ => prec.left(seq(
      '...',
      optional($.semi_colon), // TODO: is it optional?
    )),

    use_no_version: $ => seq(
      choice(
        field('use', 'use'),
        field('no', 'no'),
      ),
      field('version', choice($.version, alias($.integer, $.version))),
      $.semi_colon,
    ),
    
    use_no_feature_statement: $ => seq(
      choice(
        field('use', 'use'),
        field('no', 'no'),
      ),
      'feature',
      optional(choice($._list, $._string)),
      $.semi_colon,
    ),

    // Once `time + 1` and `abs -$x` end before a comma, the surrounding
    // construct must be able to consume the rest of the list. Prefer an
    // existing single expression, and leave ambiguous bare calls alone.
    _expression_list: $ => choice(
      $._expression,
      prec.dynamic(-1, seq(
        choice($._expression_without_l_value, alias($.unary_call, $.call_expression_with_spaced_args)),
        repeat1(seq($._list_separator, $._expression)),
      )),
    ),

    _expression_or_return_expression: $ => choice(
      $._expression,
      // A bare name after a comma can take the modifier as an argument.
      // Require a complete operand there, as in `time + 1, f() if $ok`.
      prec.dynamic(-1, seq(
        $._expression,
        repeat1(seq($._list_separator, choice($._expression_without_l_value, getCallResults($)))),
      )),
      $.return_expression,
    ),

    // aka _statement_modifiers_expression
    single_line_statement: $ => prec.left(seq(
      $._expression_or_return_expression,
      $._statement_modifiers,
    )),

    _statement_modifiers: $ => choice(
      $.if_simple_statement,
      $.unless_simple_statement,
      $.while_simple_statement,
      $.until_simple_statement,
      $.for_simple_statement,
      $.when_simple_statement,
    ),

    _compound_statement: $ => choice(
      // conditional statements
      $.if_statement,
      $.unless_statement,
      $.given_statement,
      $.when_statement,
      $.default_statement,

      // loops
      $.while_statement,
      $.until_statement,
      $.for_statement_1,
      $.for_statement_2,
    ),

    // A statement that is a comma list gives way to another reading of the
    // same text. A bare name before `+`, `-`, `*`, `&` or `[` is an
    // operand or the name of a call with arguments, and an argument in
    // parentheses before a binary operator ends a call or starts an operand.
    // With a comma after either, both readings parse.
    // `has [qw(a b)] => (is => 'rw');` and `my %h = map +($_ => 1), @list;`
    // are then calls. Without the precedence the readings tie, and the text
    // around the statement decided which one was kept.
    //
    // The statement before a named sub and the list of `return` carry the
    // same precedence. A list inside parentheses, brackets or the arguments
    // of a call carries none, and the readings still tie there. That
    // includes the list of a statement modifier, which shares its rule with
    // the arguments of a call, and of a `return` after an operator, which is
    // read as a call.
    _expression_statement: $ => seq(
      commaSeparated($, $._expression, true, -1),
      $.semi_colon,
    ),

    // A named sub cannot continue an expression. When the semicolon is
    // missing, or the expression is a call whose block an ambiguous
    // declaration left behind, the scanner claims a `sub` that starts a line
    // and the declaration stays a statement of its own:
    //   foo { 1 }
    //   sub bar { 2 }
    // Only between the statements of a file: inside a block the error is
    // what closes a block whose braces a syntax error miscounted.
    _statement_before_sub: $ => seq(
      choice(
        commaSeparated($, $._expression, true, -1),
        $.return_expression,
        alias($._package_before_sub, $.package_statement),
        alias($._single_line_before_sub, $.single_line_statement),
      ),
      choice(
        alias($._function_definition_after_expression, $.function_definition),
        // End the list before the comma. Expecting a declaration here keeps
        // recovery from inserting a new expression to consume the comma.
        seq($._before_comma_and_sub, $.function_definition),
      ),
    ),

    // At file scope a modifier can end in either a semicolon or the next
    // named sub. Inline the condition here: extra reductions during error
    // recovery can exhaust Tree-sitter's stack versions before it tries a
    // missing arrow in `1 if $$h{a}{b};`. Keep the block rules unchanged.
    _single_line_before_sub: $ => fileSingleLine($, '_before_sub'),
    _file_single_line: $ => fileSingleLine($, '_terminated'),
    ...fileModifiers('_terminated', true),
    ...fileModifiers('_before_sub', false),

    _package_before_sub: $ => seq(
      'package',
      $.package_name,
      optional(field('version', choice($.version, alias($.integer, $.version)))),
    ),

    _function_definition_after_expression: $ => prec.left(seq(
      alias($._sub_after_expression, 'sub'),
      field('name', $.identifier),
      optional($._function_options),
      choice(
        $.semi_colon,
        field('body', $.block),
      ),
    )),

    use_no_statement: $ => seq(
      choice(
        field('use', 'use'),
        field('no', 'no'),
      ),
      field('package_name', choice($.package_name, $.module_name)),
      optional(choice($.version, alias($.integer, $.version))),
      optional(choice($._list, $._string)),
      $.semi_colon,
    ),

    use_no_if_statement: $ => prec.right(seq(
      choice(
        field('use', 'use'),
        field('no', 'no'),
      ),
      'if',
      choice(
        $.parenthesized_argument,
        $._expression,
        $.block,
      ),
      prec.left(PRECEDENCE.COMMA_OPERATORS,
        seq(
          $._comma_operator,
          field('package_name', choice($.package_name, $.module_name, $._string)), // TODO: should this be optional?
          optional($.version),
          optional(
            prec.right(seq(
              $._comma_operator,
              choice($._list, $._string),
            ),
          )),
        ),
      ),
      $.semi_colon,
    )),

    // Module->import( LIST );
    bareword_import: $ => prec(PRECEDENCE.ARROW_OPERATOR, seq(
      field('module', $.identifier),
      '->',
      'import',
      $._list,
      $.semi_colon,
    )),

    use_no_subs_statement: $ => seq(
      choice(
        field('use', 'use'),
        field('no', 'no'),
      ),
      'subs',
      $._list,
      $.semi_colon,
    ),

    require_statement: $ => prec.right(PRECEDENCE.NAMED_UNARY, seq(
      'require',
      optional(choice(
        field('package_name', prec.dynamic(1, $.package_name)),
        field('expression', $._expression),
      )),
    )),

    if_simple_statement: $ => prec.left(seq(
      $._if_simple,
      $.semi_colon,
    )),
    _if_simple: $ => prec.left(seq(
      'if',
      field('condition', $._argument_choice),
    )),
    unless_simple_statement: $ => prec.left(seq(
      'unless',
      field('condition', $._argument_choice),
      $.semi_colon,
    )),
    while_simple_statement: $ => prec.left(seq(
      'while',
      field('condition', $._argument_choice),
      $.semi_colon,
    )),
    until_simple_statement: $ => prec.left(seq(
      'until',
      field('condition', $._argument_choice),
      $.semi_colon,
    )),
    for_simple_statement: $ => prec.left(seq(
      choice('for', 'foreach'),
      field('list', $._argument_choice),
      $.semi_colon,
    )),
    when_simple_statement: $ => prec.left(seq(
      'when',
      field('condition', $._argument_choice),
      $.semi_colon,
    )),

    // TODO: should be a boolean expression and not the current one?
    if_statement: $ => prec.left(seq(
      'if',
      field('condition', $.array),
      field('consequence', $.block),
      repeat(field('alternative', $.elsif_clause)),
      optional(field('alternative', $.else_clause)),
    )),

    unless_statement: $ => prec.left(seq(
      'unless',
      field('condition', $.array),
      field('consequence', $.block),
      repeat(field('alternative', $.elsif_clause)),
      optional(field('alternative', $.else_clause)),
    )),

    elsif_clause: $ => seq(
      'elsif',
      field('condition', $.array),
      field('alternative_if_consequence', $.block),
    ),

    else_clause: $ => seq(
      'else',
      field('alternative', $.block),
    ),

    // The switch feature. Where a statement can start the scanner claims
    // `given` and `when` before `(`, and `default` before `{`. Whether a
    // block follows the `)` tells `when ($x) { ... }` from the call
    // `when($x);`, and only the parser can match the parentheses, so it reads
    // on both ways from the word: as `_given_head` or `_when_head`, and as the
    // name of a call in `switch_word`. `_switch_list_end` has no width and
    // follows the list in both. With the same token after it, the list has the
    // same states in both and is parsed once, and when an edit brings an old
    // tree back, both readings reuse the same parts of it. After the marker a
    // `{` continues the statement and anything else the call. `default(1)`,
    // `default => 1` and `$h{default}` keep the word as an identifier. Perl
    // accepts `when` and `default` in any block and reports one outside a
    // topicalizer only when it runs, so neither is tied to an enclosing `given`.
    given_statement: $ => seq(
      $._given_head,
      field('value', $.array),
      $._switch_list_end,
      field('body', $.block),
    ),

    when_statement: $ => seq(
      $._when_head,
      field('condition', $.array),
      $._switch_list_end,
      field('body', $.block),
    ),

    // These two stand before `switch_word`, and the statements carry no
    // dynamic precedence. Arguments that read two ways, as in
    // `when($x * SIZE - 1, 2);`, then come out as in a call under any other
    // name, unless a comment follows the `)`, and a heredoc keeps a body that
    // holds lines of these forms. After `switch_word` the other reading of
    // such arguments would be kept.
    _given_head: $ => alias($._given_keyword, 'given'),
    _when_head: $ => alias($._when_keyword, 'when'),

    // `given` or `when` as the name of a sub: `when($x);`, `given ($x) or die;`.
    // Always aliased to call_expression_with_bareword, and visible for the
    // reason given at `declarator`. Only call_expression_with_args_with_brackets
    // takes it, so no call reads the block of a statement as a subscript of
    // the list, as `foo (1) {a}` is read.
    switch_word: $ => field('function_name', alias(choice($._given_keyword, $._when_keyword), $.identifier)),

    default_statement: $ => seq(
      alias($._default_keyword, 'default'),
      field('body', $.block),
    ),

    while_statement: $ => seq(
      optional($.label),
      'while',
      field('condition', $.array),
      field('body', $.block),
      optional(field('flow', $.continue)),
    ),

    continue: $ => seq(
      'continue',
      field('body', $.block),
    ),

    until_statement: $ => seq(
      optional($.label),
      'until',
      field('condition', $.array),
      field('body', $.block),
      optional(field('flow', $.continue)),
    ),

    // the C - style for loop
    for_statement_1: $ => seq(
      optional($.label),
      choice('for', 'foreach'),
      $._for_parenthesize,
      field('body', $.block),
    ),

    for_statement_2: $ => seq(
      optional($.label),
      choice('for', 'foreach'),
      optional(choice(
        seq(optional($.scope), $.scalar_variable),
        seq('\\', optional($.scope), $.hash_variable), // \my %hash
      )),
      $.array,      
      field('body', $.block),
      optional(field('flow', $.continue)),
    ),

    _for_parenthesize: $ => seq(
      '(',
      optional(field('initializer', $._for_clause)),
      $.semi_colon,
      optional(field('condition', $._for_clause)),
      $.semi_colon,
      optional(field('incrementor', $._for_clause)),
      ')',
    ),

    // Share the separator with `for (LIST)` until a semicolon distinguishes
    // a C-style loop. Each clause keeps its own field across commas.
    _for_clause: $ => seq($._expression, repeat(seq($._list_separator, $._expression))),

    _declaration: $ => choice(
      $.function_definition,
      // moving variable_declaration to expression
    ),

    variable_declaration: $ => prec.left(PRECEDENCE.TERM, seq(
      $.scope,
      // multi declaration
      // or single declaration without brackets
      choice(
        // $.multi_var_declaration,
        $.array, // TODO: it should be $.multi_var_declaration
        $._variable_dec,
      ),
      // optional($._initializer),
    )),

    multi_var_declaration: $ => with_brackets(commaSeparated($, $._variable_dec)),

    _variable_dec: $ => field('variable_name', choice($._variables, $._access_variables)),

    // _initializer: $ => prec.right(PRECEDENCE.ASSIGNMENT_OPERATORS, seq(
    //   '=',
    //   field('value', $._expression),
    // )),
    
    scope: $ => prec.right(choice(
      'our',
      'state',
      'my',
      'local',
    )),

    _function_options: $ => prec.left(
      choice(
        seq(
          $.function_prototype,
          optional($.function_attribute),
        ),
        seq(
          optional($.function_prototype),
          $.function_attribute,
        ),
        seq(
          $.function_prototype,
          optional($._function_signature),
        ),
        seq(
          optional($.function_prototype),
          $._function_signature,
        ),
        seq(
          ':', 'prototype',
          $.function_prototype,
          $._function_signature,
        ),
      ),
    ),

    // why perl, why!
    function_definition: $ => prec.left(seq(
      optional($.scope),
      'sub',
      field('name', $.identifier),
      optional($._function_options),
      choice(
        $.semi_colon,
        field('body', $.block),
      ),
    )),

    function_definition_without_sub: $ => prec.left(PRECEDENCE.LOWEST, seq(
      field('name', $.identifier),
      optional($._function_options),
      // choice(
      //   $.semi_colon,
        field('body', $.block),
      // ),
    )),

    anonymous_function: $ => seq(
      'sub',
      optional(seq($._function_options, $.semi_colon)),
      field('body', $.block),
    ),

    block: $ => prec.left(PRECEDENCE.TERM, seq(
      '{',
      optional(alias($._leading_semicolon, ';')),
      repeat(choice($._statement, $.single_line_statement, $.loop_control_statement)),
      '}',
      optional($.semi_colon), // TODO: make semi_colon just appear anywhere
    )),

    _function_signature: $ => alias($.array, $.function_signature),

    function_prototype: $ => prec(PRECEDENCE.TERM, seq(
      '(',
      optional($.prototype),
      ')',
    )),
    prototype: $ => /[&$@%;*\[\]\\]+/, // (\[$@%;&*])
 
    // sub test2 : Path('/') Args(0) {}
    // colon and space are separators
    // basically they are :call_expressions()
    function_attribute: $ => seq(
      ':',
      repeat1(
        seq(
          $.identifier,
          optional($._function_signature),
        )
      )
    ),

    standalone_block: $ => prec.left(PRECEDENCE.TERM, seq(
      optional($.label),
      $.block,
      optional(field('flow', $.continue)),
      optional($.semi_colon),
    )),

    label: $ => prec(PRECEDENCE.COMMENTS, seq(
      field('label', $.identifier),
      ':',
    )),

    loop_control_statement: $ => seq(
      $.loop_control_keyword,
      optional(field('label', $.identifier)),
      choice(
        $._statement_modifiers,
        $.semi_colon
      ),
    ),

    return_expression: $ => prec.left(seq(
      'return',
      optional(commaSeparated($, $._expression, true, -1)),
    )),

    // _expression_without_array: $ => prec(PRECEDENCE.LOWEST, choice(
    // )),

    _expression_without_l_value: $ => prec(PRECEDENCE.LOWEST, choice(
      $._primitive_expression,
      $._string,
      $._variables,
      $._access_variables,
      // $.array_access_complex,
      // $.hash_access_complex,
      $.special_scalar_variable,
      $._dereference,
      $.length_expression,
      $.package_variable,
      alias($._keyword_before_comma, $.keywords_in_hash_key),
      alias($._dash_bareword_before_comma, $.dash_bareword),

      $.binary_expression,
      $.unary_expression,
      $.ternary_expression,
    )),

    // In `length +$a, $b` the sign starts the operand, but the comma ends
    // the call. Keep the same nodes and fields as other spaced calls.
    unary_name: $ => field('function_name', alias($._named_unary_before_sign, $.identifier)),
    unary_call: $ => prec.right(PRECEDENCE.NAMED_UNARY, seq(
      alias($.unary_name, $.call_expression_with_bareword),
      field('args', alias($._expression, $.arguments)),
    )),

    _expression_without_bareword: $ => prec(PRECEDENCE.LOWEST, choice(
      alias($.unary_call, $.call_expression_with_spaced_args),
      $.call_expression_with_args_with_brackets,
      $.call_expression_with_variable,
      $.call_expression_with_spaced_args,
      $.call_expression_recursive,
      $.method_invocation,

      // quote-like operators
      $.command_qx_quoted,
      $.backtick_quoted,
      $.pattern_matcher_m,
      $.regex_pattern_qr,
      $.substitution_pattern_s,
      $.transliteration_tr_or_y,
      $.heredoc_initializer,
      $.pattern_matcher,

      $._i_o_operator,

      $.special_literal,

      $.anonymous_function,


      // object oriented stuffs
      $.bless,

      $.variable_declaration,

      $.goto_expression,
      $.require_statement,

      $._expression_without_l_value,

    )),

    // Keep the usual call fields, but don't offer this name to the spaced
    // call rule: in `time * 2, 3` the star cannot introduce a typeglob.
    time_builtin: $ => field('function_name', alias($._time_before_arithmetic, $.identifier)),

    _expression: $ => prec(PRECEDENCE.LOWEST, choice(
      alias($.time_builtin, $.call_expression_with_bareword),
      $._expression_without_bareword,

      $.call_expression_with_bareword,
    )),

    // array_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   $.call_expression_with_bareword,
    //   $.block,
    //   commaSeparated($, $._expression),
    // )),

    // TODO: the output tree is wrong for this. fix it.
    package_variable: $ => seq(
      alias(seq(
        $._variables,
        token.immediate('::'),
        repeat(seq($.identifier, '::')),
      ), $.package_name),
      alias($.identifier, $.scalar_variable),
    ),

    // push_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   alias('push', $.push),
    //   with_or_without_brackets(commaSeparated($._expression)),
    // )),

    // grep_or_map_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   choice(
    //     alias('grep', $.grep),
    //     alias('map', $.map),
    //   ),
    //   choice(
    //     seq($.list_block, $._expression),
    //     with_or_without_brackets(commaSeparated($._expression)),
    //   ),
    // )),

    // join_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   choice(
    //     alias('join', $.join),
    //   ),
    //   with_or_without_brackets(commaSeparated($._expression)),
    // )),

    // reverse_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   alias('reverse', $.reverse),
    //   optional(with_or_without_brackets(commaSeparated($._expression))),
    // )),

    // sort_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   alias('sort', $.sort),
    //   choice(
    //     $._expression,
    //     seq($.list_block, $._expression),
    //     seq($.call_expression_with_args_without_brackets, $._expression),
    //   ),
    // )),

    // unpack_function: $ => prec.right(PRECEDENCE.TERM, seq(
    //   alias('unpack', $.alias),
    //   with_or_without_brackets(commaSeparated($._expression)),
    // )),

    // TODO: this needs more cases coverage
    // list_block: $ => seq(
    //   '{',
    //   repeat1(choice($._statement, $._expression_without_bareword)),
    //   '}'
    // ),

    bless: $ => prec.right(seq(
      'bless',
      with_or_without_brackets(
        seq(
          field('self', $._reference),
          optional(seq(
            ',',                            // comma separated
            field('class', $._expression),
          )),
        ),
      ),
    )),

    goto_expression: $ => prec.right(PRECEDENCE.ASSIGNMENT_OPERATORS, seq(
      'goto',
      choice(
        $.label,
        field('expression', $._expression),
        field('subroutine', $.call_expression_with_spaced_args),
      ),
    )),

    // begin of operators

    binary_expression: $ => choice(
      prec.left(PRECEDENCE.SHIFT_OPERATORS, prec.dynamic(-10, seq(
        field('variable', $.package_name),
        field('operator', choice('**', '=~', '!~', '*', '/', '%', 'x', '+', '-', '.', '<<', '>>')),
        field('variable', $._expression),
      ))),
      $._exponentiation,
      $._binding_expression,
      $._bodmas_1,
      $._bodmas_2,
      $._shift_expression,
      $._relational_expression,
      $._equality_expression,
      $._class_instance_exp,
      $._bitwise_and_exp,
      $._bitwise_or_xor_exp,
      $._logical_and_exp,
      $._logical_ors_exp,
      $._range_exp,
      $._assignment_exp,
      $._logical_verbal_or_xor,
    ),

    unary_expression: $ => choice(
      $._auto_increment_decrement,
      $._symbolic_unary,
      // TODO: named_unary_expression
      $._unary_not,
      $._unary_and,

      $.file_handle_operator,
    ),

    ternary_expression: $ => prec.right(PRECEDENCE.TERNARY_OPERATOR, seq(
      field('condition', $._expression),
      field('operator', '?'),
      field('true', $._expression),
      field('operator', ':'),
      field('false', $._expression),
    )),

    // no associativity
    // auto increment and auto decrement
    //
    // The operand can be the result of a call, as Perl allows for `pos` and
    // for lvalue subs: `pos($x)--`, `$o->count++`, `++$f->()`. A prefix
    // operator can precede a bare name. In postfix position require `&foo`
    // or a completed call, or `print ++$i` could read as `print++`.
    _auto_increment_decrement: $ => prec(PRECEDENCE.AUTO_INCREMENT_DECREMENT, choice(
      seq(
        field('variable', choice(
          $._expression_without_l_value,
          getCallResults($),
          alias($._ampersand_call, $.call_expression_with_bareword),
        )),
        field('operator', choice('++', '--')),
      ),
      seq(
        field('operator', choice('++', '--')),
        field('variable', choice(
          $._expression_without_l_value,
          getCallResults($),
          $.call_expression_with_bareword,
          $.call_expression_with_spaced_args,
        )),
      ),
    )),

    // It binds even more tightly than unary minus, so -2**4 is -(2**4), not (-2)**4
    _exponentiation: $ => prec.right(PRECEDENCE.EXPONENTIATION, seq(
      field('variable', $._expression),
      field('operator', '**'),
      field('variable', $._expression),
    )),

    _symbolic_unary: $ => prec.right(PRECEDENCE.SYMBOLIC_UNARY, choice(
      seq(
        field('operator', '!'),
        field('variable', $._expression),
      ),
      seq(
        field('operator', '~'),
        field('variable', $._expression),
      ),
      $.to_reference,
      seq(
        field('operator', '+'),
        field('variable', $._expression),
      ),
      seq(
        field('operator', '-'),
        field('variable', $._expression),
      ),
    )),

    _binding_expression: $ => prec.left(PRECEDENCE.BINDING_OPERATORS, choice(
      seq(
        field('variable', $._expression),
        field('operator', '=~'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '!~'),
        field('variable', $._expression),
      ),
    )),

    _bodmas_1: $ => prec.left(PRECEDENCE.BODMAS_1, choice(
      seq(
        field('variable', $._expression),
        field('operator', '*'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', /\//),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', /%/),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        choice(
          seq(
            field('operator', /x/),
            field('variable', $._expression),
          ),
          seq(
            field('operator_variable', /x[0-9]/),
          )
        )
      ),
    )),

    _bodmas_2: $ => prec.left(PRECEDENCE.BODMAS_2, choice(
      seq(
        field('variable', $._expression),
        field('operator', '+'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '-'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '.'),
        field('variable', $._expression),
      ),
    )),

    _shift_expression: $ => prec.left(PRECEDENCE.SHIFT_OPERATORS, choice(
      seq(
        field('variable', $._expression),
        field('operator', '<<'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '>>'),
        field('variable', $._expression),
      ),
    )),

    // Keep the repeat rules for compatibility. At equal precedence the parser
    // shifts into the right operand, preserving the existing right-nested tree
    // for chains such as $a > $b > $c. This describes syntax, not evaluation.
    // Each step needs its own precedence to stop before `?:`, `&&`, etc.
    _relational_expression: $ => prec.left(PRECEDENCE.RELATIONAL_OPERATORS, seq(
      field('variable', $._expression),
      repeat1(prec.right(PRECEDENCE.RELATIONAL_OPERATORS, seq(
        choice(
          '<',
          '>',
          '<=',
          '>=',
          'lt',
          'gt',
          'le',
          'ge',
        ),
        $._expression,
      )))
    )),

    // Only the first equality branch accepts chains.
    _equality_expression: $ => prec.left(PRECEDENCE.EQUALITY_OPERATORS, choice(
      seq(
        field('variable', $._expression),
        repeat1(prec.right(PRECEDENCE.EQUALITY_OPERATORS, seq(
          choice(
            '==',
            '!=',
            'eq',
            'ne',
          ),
          $._expression,
        )))
      ),
      seq(
        field('variable', $._expression),
        field('operator', '<=>'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', 'cmp'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '~~'),
        field('variable', $._expression),
      ),
    )),

    _class_instance_exp: $ => prec(PRECEDENCE.ISA_OPERATOR, seq(
      field('variable', $._expression),
      field('operator', 'isa'),
      field('variable', $._expression),
    )),

    _bitwise_and_exp: $ => prec.left(PRECEDENCE.BITWISE_AND, seq(
      field('variable', $._expression),
      field('operator', /&/),
      field('variable', $._expression),
    )),

    _bitwise_or_xor_exp: $ => prec.left(PRECEDENCE.BITWISE_OR_XOR, choice(
      seq(
        field('variable', $._expression),
        field('operator', '|'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '^'),
        field('variable', $._expression),
      ),
    )),

    _logical_and_exp: $ => prec.left(PRECEDENCE.LOGICAL_AND, seq(
      field('variable', $._expression),
      field('operator', '&&'),
      field('variable', $._expression),
    )),

    _logical_ors_exp: $ => prec.left(PRECEDENCE.LOGICAL_ORS, choice(
      seq(
        field('variable', $._expression),
        field('operator', '||'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '//'),
        field('variable', $._expression),
      ),
    )),

    _range_exp: $ => prec(PRECEDENCE.RANGE_OPERATOR, choice(
      seq(
        field('variable', $._expression),
        field('operator', '..'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', '...'),
        field('variable', $._expression),
      ),
    )),

    // **=    +=    *=    &=    &.=    <<=    &&=
    //    -=    /=    |=    |.=    >>=    ||=
    //    .=    %=    ^=    ^.=           //=
    //          x=
    _assignment_exp: $ => prec.right(PRECEDENCE.ASSIGNMENT_OPERATORS, choice(
      ...[
        '=',
        '**=',
        '+=',
        '*=',
        '&=',
        '&.=',
        '<<=',
        '&&=',
        '-=',
        '/=',      
        '|=',
        '|.=',
        '>>=',
        '||=',
        '.=',
        '%=',
        '^=',
        '^.=',
        '//=',
        'x=',
      ].map((operator) => 
        seq(
          field('variable', $._expression),
          field('operator', operator),
          field('variable', $._expression),
        ),
      )
    )),

    _unary_not: $ => prec.right(PRECEDENCE.UNARY_NOT, seq(
      field('operator', 'not'),
      field('variable', $._expression),
    )),

    // Keep a leading `and` for fragments, but prefer a left operand even
    // when its statement is a comma list (-1). Rewarding the binary form
    // instead would favor parsing lines inside heredoc bodies as code.
    _unary_and: $ => prec.left(PRECEDENCE.UNARY_AND, choice(
      seq(field('variable', $._expression), field('operator', 'and'), field('variable', $._expression)),
      prec.dynamic(-2, seq(field('operator', 'and'), field('variable', $._expression))),
    )),

    _logical_verbal_or_xor: $ => prec.left(PRECEDENCE.OR_XOR, choice(
      seq(
        field('variable', $._expression),
        field('operator', 'or'),
        field('variable', $._expression),
      ),
      seq(
        field('variable', $._expression),
        field('operator', 'xor'),
        field('variable', $._expression),
      )
    )),

    // file handle operators
    // ref - https://perldoc.perl.org/functions/-X
    file_handle_operator: $ => prec.left(PRECEDENCE.UNARY_NOT, seq(
      field('operator', /-[rwxoRWXOezsfdlpSbctugkTBMAC]/),
      field('variable', $._expression),
    )),

    // end of operators

    _i_o_operator: $ => choice(
      $.glob_expression,
      $.standard_input,
      $.file_handle,
      $.standard_input_to_identifier,
      $.standard_input_to_variable,
    ),
    glob_expression: $ => seq('<', token.immediate(/[^<>\s*?]*[*?][^<>\s]*/), token.immediate('>')),
    standard_input: $ => choice(
      /<>/,
      /<<>>/,
      /<STDIN>/,
      /\\\*STDIN/, // a reference to the STDIN
    ),
    file_handle: $ => /<FILEHANDLE>/,
    standard_input_to_identifier: $ => seq(
      '<',
      $.identifier,
      token.immediate('>'),
    ),
    standard_input_to_variable: $ => seq(
      '<',
      $.scalar_variable,
      token.immediate('>'),
    ),

    // begin of function calls

    // from https://perldoc.perl.org/perlsub#Prototypes
    // An & requires an anonymous subroutine, which, if passed as the first argument, may look like a bare block: It does not require the sub keyword or a subsequent comma.
    call_expression_with_spaced_args: $ => prec.left(PRECEDENCE.LOWEST, seq(
      $.call_expression_with_bareword,
      field('args', choice(
        seq(
          // map, grep
          choice(
            $.block,
            $.scalar_variable,
          ),
          $.arguments,
        ),

        choice($.block, $.arguments),
      )),
    )),

    // The scanner claims `method` and `func` only when a named declaration
    // follows, so the tree does not depend on the next statement and
    // `method(1)` stays an ordinary call.
    //
    // Always aliased to call_expression_with_bareword. The rule is visible
    // because call_expression_with_sub would inherit the field of a hidden
    // rule, and only on this path.
    declarator: $ => field('function_name', alias($._declarator_keyword, $.identifier)),

    call_expression_with_sub: $ => prec.left(PRECEDENCE.LOWEST, seq(
      choice(
        alias($.declarator, $.call_expression_with_bareword),
        $.call_expression_with_bareword,
      ),
      field('args', $.function_definition_without_sub),
    )),

    call_expression_with_args_with_brackets: $ => prec.left(PRECEDENCE.TERM, choice(
      seq($.call_expression_with_bareword, field('args', $.array)),
      // a sub named `given` or `when`: see given_statement
      seq(alias($.switch_word, $.call_expression_with_bareword), field('args', $.array), $._switch_list_end),
    )),

    // call_expression_with_args_without_brackets: $ => prec.left(PRECEDENCE.LOWEST, seq(
    //   $.call_expression_with_bareword,
    //   field('args', $.arguments),
    // )),

    call_expression_with_variable: $ => prec.left(PRECEDENCE.TERM, seq(
      choice(
        seq($._and_before_sub, with_or_without_curly_brackets($._variables)),
        seq($._and_before_sub, with_curly_brackets($._access_variables)),
        // $._access_variables,
      ),
      optional(field('args', $.array)),
    )),

    // call_expression_with_bareword: $ => prec.left(PRECEDENCE.LOWEST, seq(
    //   $._call_expression_common,
    // )),

    call_expression_with_bareword: $ => prec(PRECEDENCE.LOWEST, seq(
      optional($._and_before_sub),
      barewordName($),
    )),

    _ampersand_call: $ => prec(PRECEDENCE.TERM, seq(
      $._and_before_sub,
      barewordName($),
    )),

    _and_before_sub: $ => prec.left(PRECEDENCE.LOWEST, /&/),

    method_invocation: $ => prec.left(PRECEDENCE.ARROW_OPERATOR, choice(
      // Perl permits an implicit arrow after a subscript: $h{k}($y).
      // Keep the same array child as in $h{k}->($y).
      seq(field('object_return_value', $._access_variables), $.array),
      seq(
        choice(
          field('package_name', choice(
            $.identifier,
            $.package_name,
            $.string_single_quoted,
            alias('__PACKAGE__', $.special_literal),
          )),
          field('object', $.scalar_variable),
          field('string', $._interpolatable_string),
          field('object_return_value', getLValueRules($)),
          field('object_return_value', alias($._incremented_call, $.unary_expression)),
        ),
        $.arrow_operator,
        choice(
          seq(
            optional(seq($.super, token.immediate('::'))),
            field('function_name', $.identifier),
          ),
          $.special_scalar_variable,
          $.scalar_variable,
          $.scalar_dereference,
          $.array, // for passing it to the previous item in the chain
        ),
        optional(field('args', $.parenthesized_argument)),
      ),
    )),

    // Keep the postfix reading available for a following arrow without
    // admitting every unary expression as a receiver.
    _incremented_call: $ => prec.left(PRECEDENCE.AUTO_INCREMENT_DECREMENT, seq(
      field('variable', $.method_invocation),
      field('operator', choice('++', '--')),
    )),

    _argument_choice: $ => prec(PRECEDENCE.COMMA_OPERATORS, choice(
      $.parenthesized_argument,
      $.arguments,
    )),

    parenthesized_argument: $ => prec.left(PRECEDENCE.TERM, 
      with_brackets(optional($.arguments)),
    ),

    arguments: $ => prec.right(PRECEDENCE.COMMA_OPERATORS,
      commaSeparated($, $._expression, false),
    ),

    spaced_arguments: $ => prec.right(PRECEDENCE.LOWEST, seq(
      choice($.block, $._expression),
      $._expression,
    )),

    call_expression_recursive: $ => seq(
      '__SUB__',
      field('operator', '->'),
      $.array,
    ),

    // end of function calls

    _primitive_expression: $ => choice(
      // data-types
      $._scalar_type,
      
      $._boolean,

      $._array_type,
    ),

    _variables: $ => prec.left(PRECEDENCE.TERM, choice(
      $.scalar_variable,
      $.typeglob,
      $.special_scalar_variable,
      $.package_variable,
      $.array_variable,
      $.hash_variable,
    )),

    _access_variables: $ => choice(
      $.hash_access_variable_simple,
      $.hash_access_variable,
      $.array_access_variable,
    ),

    _scalar_type: $ => choice(
      $.string_single_quoted,
      $.string_q_quoted,
      // TODO: handle escape sequences
      $.string_double_quoted,
      $.string_qq_quoted,
      $._numeric_literals,
      $.version,
      $.array_ref,
      $.hash_ref,

      // remove here since its already declared
      // $.array_access_variable,
      // $.hash_access_variable,
    ),

    // the strings
    _string: $ => prec.left(PRECEDENCE.TERM, choice(
      $.string_single_quoted,
      $.string_q_quoted,
      $.string_double_quoted,
      $.string_qq_quoted,
      $.heredoc_initializer,
    )),

    _interpolatable_string: $ => choice(
      $.string_double_quoted,
      $.string_qq_quoted,
    ),

    _array_type: $ => choice(
      $.array,
      $.word_list_qw,
    ),

    _numeric_literals: $ => choice(
      $.integer,
      $.floating_point,
      $.scientific_notation,
      $.hexadecimal,
      $.octal,
    ),

    integer: $ => /\d+(_\d+)*/,
    floating_point: $ => choice($._trailing_dot_float, /(?:\d+(_\d+)*\.\d+(_\d+)*|\.\d+(_\d+)*)/),
    scientific_notation: $ => /(?:\d+(_\d+)*(?:\.(?:\d+(_\d+)*)?)?|\.\d+(_\d+)*)[eE][+-]?\d+(_\d+)*/,
    hexadecimal: $ => /0[xX]_?[0-9a-fA-F]+(_[0-9a-fA-F]+)*/,
    octal: $ => /0(?:[oO]_?[0-7]+(_[0-7]+)*|[0-7_]*[0-7]+)/,

    version: $ => choice(
      /v\d+(\.\d+)+(_\d+)*/,  // v5.24.1
      /\d+(\.\d+)+(_\d+)*/,   // 5.24.1, 5.024_001
    ),

    identifier: $ => /[a-zA-Z0-9_]+/,
    // bareword: $ => /[a-zA-Z0-9_$]+/,

    // any characters or just bareword(s) and variables
    identifier_2: $ => /[a-zA-Z0-9_$:\.@%\^]+/,

    // TODO: this should be operators. Check.
    loop_control_keyword: $ => prec(PRECEDENCE.ASSIGNMENT_OPERATORS, choice(
      'next',
      'last',
      'redo',
    )),

    package_name: $ => prec(PRECEDENCE.LOWEST, choice(
      $.identifier,
      seq(
        $.identifier,
        $._package_name_tail,
      ),
      // /[A-Z_a-z][0-9A-Z_a-z]*(?:::[0-9A-Z_a-z]+)*/,
      // /\$[0-9A-Z_a-z]*(?:::[0-9A-Z_a-z]+)*/, // TODO fix this
      // /\*[0-9A-Z_a-z]*(?:::[0-9A-Z_a-z]+)*/, // type glob stuff
      // TODO: put in other package name structures
    )),

    _package_name_tail: $ => prec(PRECEDENCE.LOWEST, seq(
      token.immediate('::'),
      $.identifier,
      optional($._package_name_tail),
    )),

    module_name: $ => choice(
      seq('\'', /.*pm/, '\''), 
      seq('\"', /.*pm/, '\"'), 
     ),

    semi_colon: $ => choice(';', $._automatic_semicolon),

    string_single_quoted: $ => prec(PRECEDENCE.TERM, seq(
      "'",
      repeat($._string_single_quoted_content),
      "'",
    )),

    string_q_quoted: $ => prec(PRECEDENCE.TERM, seq(
      'q',
      alias($._start_delimiter, $.start_delimiter),
      repeat($._string_single_q_quoted_content),
      alias($._end_delimiter, $.end_delimiter),
    )),

    string_double_quoted: $ => prec(PRECEDENCE.TERM, seq(
      '"',
      repeat(choice($.interpolation, $.escape_sequence, $._string_double_quoted_content)),
      '"',
    )),

    string_qq_quoted: $ => prec(PRECEDENCE.TERM, seq(
      'qq',
      alias($._start_delimiter, $.start_delimiter),
      repeat(choice($._string_qq_quoted_content, $.interpolation, $.escape_sequence)),
      alias($._end_delimiter, $.end_delimiter),
    )),

    command_qx_quoted: $ => prec(PRECEDENCE.TERM, seq(
      'qx',
      choice(
        $.string_single_quoted, // TODO: this is not working
        seq(
          alias($._start_delimiter, $.start_delimiter),
          repeat(choice($._string_qq_quoted_content, $.interpolation, $.escape_sequence)),
          alias($._end_delimiter, $.end_delimiter),
        ),
      ),
    )),

    // same as command_qx_quoted
    backtick_quoted: $ => prec(PRECEDENCE.TERM, seq(
      '`',
      repeat(choice($.interpolation, $.escape_sequence, token(BACKTICK_TEXT))),
      '`',
    )),

    word_list_qw: $ => prec(PRECEDENCE.TERM, seq(
      'qw',
      alias($._start_delimiter_qw, $.start_delimiter_qw),
      repeat(alias($._element_in_qw, $.list_item)),
      alias($._end_delimiter_qw, $.end_delimiter_qw),
    )),

    pattern_matcher_m: $ => prec(PRECEDENCE.TERM, seq(
      'm',
      // /'.*'/, // don't interpolate for a single quote. TODO: not working
      alias($._start_delimiter_regex, $.start_delimiter),
      optional(alias($._regex_pattern_body, $.regex_pattern_content)),
      alias($._end_delimiter_regex, $.end_delimiter),
      optional($.regex_option),
    )),

    pattern_matcher: $ => prec.right(PRECEDENCE.TERM, seq(
      // TODO: currently doesn't parse interpolation.
      '/',
      optional($.regex_pattern_content),
      '/',
      optional($.regex_option),
    )),

    regex_pattern_qr: $ => prec.left(PRECEDENCE.TERM, seq(
      'qr',
      // /'.*'/, // don't interpolate for a single quote. TODO: not working
      alias($._start_delimiter_regex, $.start_delimiter),
      optional(alias($._regex_pattern_body, $.regex_pattern_content)),
      alias($._end_delimiter_regex, $.end_delimiter),
      optional($.regex_option),
    )),

    substitution_pattern_s: $ => prec(PRECEDENCE.TERM, seq(
      's',
      alias($._start_delimiter_search_replace, $.start_delimiter),
      optional(alias($._search_replace_pattern_body, $.regex_pattern_content)),
      alias($._separator_delimiter_search_replace, $.separator_delimiter),
      repeat(choice($._search_replace_content, $.interpolation, $.escape_sequence)),
      alias($._end_delimiter_search_replace, $.end_delimiter),
      field('regex_option', optional($.regex_option_for_substitution)),
    )),

    // TODO: revisit this
    transliteration_tr_or_y: $ => prec(PRECEDENCE.TERM, seq(
      choice('tr', 'y'),
      alias($._start_delimiter_transliteration, $.start_delimiter),
      repeat($._transliteration_content),
      alias($._separator_delimiter_transliteration, $.separator_delimiter),
      repeat($._transliteration_content),
      alias($._end_delimiter_transliteration, $.end_delimiter),
      field('regex_option', optional($.regex_option_for_transliteration)),
    )),

    // Pattern side of m, qr and s: wrapped in regex_pattern_content so it highlights like a bare /./.
    _regex_pattern_body: $ => repeat1(choice($._regex_pattern, $.interpolation, $.escape_sequence)),
    _search_replace_pattern_body: $ => repeat1(choice($._search_replace_content, $.interpolation, $.escape_sequence)),

    // shamelessly copied from the tree-sitter-javascript
    regex_pattern_content: $ => prec.dynamic(PRECEDENCE.TERM, repeat1(
      choice(
        seq(
          '[',
          repeat(choice(
            seq('\\', REGEX_ESCAPED_CHAR),
            token(prec(1, REGEX_BLANK)),
            REGEX_CLASS_CHAR
          )),
          ']'
        ),              // square-bracket-delimited character class
        seq('\\', REGEX_ESCAPED_CHAR),
        token(prec(1, REGEX_BLANK)),
        REGEX_CHAR,
        seq(optional('\\'), '#')      // forcing #, so that it doesn't go into perl comments
      ),
    )),

    regex_option: $ => token.immediate(/[msixpodualng]+/),
    regex_option_for_substitution: $ => token.immediate(/[msixpodualngcer]+/),
    regex_option_for_transliteration: $ => token.immediate(/[cdsr]+/),

    // https://perldoc.perl.org/perlop#Quote-and-Quote-like-Operators
    escape_sequence: $ => prec(PRECEDENCE.ESCAPE_SEQ, seq(
      '\\',
      /[tnrfbae]/,
    )),

    // escape_character: $ => '\\[.]+',

    interpolation: $ => choice(
      alias($._qq_delimiter_variable, $.special_scalar_variable),
      // Keep qualified and special names distinct from expressions like ${$ref}.
      alias(/\$\{(?:[a-zA-Z_]\w*)?(?:(?:::|')[a-zA-Z_]\w*)+\}/, $.scalar_variable),
      alias(/\$\{(?:\^[A-Z_][A-Z_0-9]*|[0-9]+|[!"#$%&'()*+,.\/:;<=>?@\]\[\\_`|~-])\}/, $.special_scalar_variable),
      alias($._braced_array_element, $.array_access_in_interpolation),
      alias($._braced_hash_element, $.hash_access_in_interpolation),
      $._variables,
      $.scalar_dereference,
      $.hash_access_in_interpolation,
      $.array_access_in_interpolation,
      // $.function_call_in_interpolation,
    ),

    _braced_element: $ => choice(
      seq('$', '{', alias($._braced_element_name, $.scalar_variable)),
      alias(/\$\{\^[A-Z_][A-Z_0-9]*/, $.special_scalar_variable),
    ),
    _braced_array_element: $ => seq(
      $._braced_element,
      $._braced_index, repeat(choice($._braced_index, $._braced_key)), '}',
    ),
    _braced_hash_element: $ => seq(
      $._braced_element,
      $._braced_key, repeat(choice($._braced_index, $._braced_key)), '}',
    ),
    // In a double-quoted interpolation the inner quotes can be written as \".
    // The text outranks every token that matches the same characters, such as
    // the # of a comment, the * of a glob and the :: of a package name.
    _escaped_subscript_string: $ => seq(
      '\\"', repeat(choice(token(prec(1, SUBSCRIPT_TEXT)), SUBSCRIPT_ESCAPE, '\\$', $.interpolation)), '\\"',
    ),
    _quoted_subscript: $ => choice(
      alias($._escaped_subscript_string, $.string_double_quoted),
      alias($._subscript_concat, $.binary_expression),
    ),
    _subscript_concat: $ => prec.left(PRECEDENCE.BODMAS_2, choice(
      seq(field('variable', $._quoted_subscript), field('operator', '.'),
        field('variable', choice($._expression, $._quoted_subscript))),
      seq(field('variable', $._expression), field('operator', '.'), field('variable', $._quoted_subscript)),
    )),
    _braced_index: $ => seq(optional($.arrow_operator), '[', field('index', choice(
      $._expression_list, $._quoted_subscript,
    )), ']'),
    _braced_key: $ => seq(optional($.arrow_operator), '{', field('hash_key', $._quoted_hash_keys), '}'),

    // A closing brace in ${name} ends the interpolation even before [0].
    // Only a string delimited by " writes a quote as \"; in qq{} and in a
    // heredoc \"k" is a reference to a string.
    _string_index: $ => seq(choice(
      seq($._interpolated_index, field('index', $._expression_list)),
      seq($._interpolated_index_in_quotes, field('index', choice(
        $._expression_list, $._quoted_subscript,
      ))),
    ), ']'),
    _string_key: $ => seq(choice(
      seq($._interpolated_key, field('hash_key', $._hash_keys)),
      seq($._interpolated_key_in_quotes, field('hash_key', $._quoted_hash_keys)),
    ), '}'),
    hash_access_in_interpolation: $ => seq(
      alias($._unbraced_scalar, $.scalar_variable),
      $._string_key, repeat(choice($._string_index, $._string_key)),
    ),
    array_access_in_interpolation: $ => seq(
      alias($._unbraced_scalar, $.scalar_variable),
      $._string_index, repeat(choice($._string_index, $._string_key)),
    ),

    _boolean: $ => choice(
      $.true,
      $.false,
    ),
    true: $ => 'true',
    false: $ => 'false',

    special_scalar_variable: $ => prec.right(PRECEDENCE.TERM, seq(
      // An empty name would steal the sigil from ${...} dereferences.
      '$', choice(
        with_or_without_curly_brackets(/[!"#$%&'()*+,-./0123456789:;<=>?@\]\[\\^_`|~]/),
        /\{\^[A-Z_][A-Z_0-9]*\}/,
      ),
    )),

    _unbraced_scalar: $ => seq('$', $._scalar_variable_external),
    scalar_variable: $ => prec.left(PRECEDENCE.TERM, choice(
      $._unbraced_scalar,
      // Match the complete name or leave the contents to scalar_dereference.
      // Consuming only the identifier would hide the call in ${foo()}.
      /\$\{[\p{L}_][\p{L}\p{N}_]*\}/,
    )),

    typeglob: $ => prec(PRECEDENCE.TERM, seq(
      '*', with_or_without_curly_brackets($.identifier),
    )),

    array_access_variable: $ => prec.left(PRECEDENCE.TERM, seq(
      field('array_variable', choice(
        $._variables,
        $.length_expression,
        $.array_dereference,
        $.hash_dereference,
        $.array_ref,

        $._access_variables,
        // $.hash_access_complex,
        // $.array_access_complex,
        $.array, // TODO: is it replacement of above?

        $.call_expression_with_args_with_brackets,
        $.call_expression_with_variable,
        $.call_expression_with_bareword,
        with_curly_brackets($.call_expression_with_spaced_args),
        $.call_expression_recursive,
        $.method_invocation,

        $.anonymous_function,

        $.scalar_dereference,
      )),
      optional($.arrow_operator),
      '[',
      field('index', commaSeparated($, $._expression)),
      ']',
    )),

    array_access_complex: $ => prec.left(PRECEDENCE.TERM, seq(
      field('array_variable', $.array),
      repeat1(
        prec.right(PRECEDENCE.TERM, seq(
          optional($.arrow_operator),
          '[',
          field('index', commaSeparated($, $._expression)),
          ']',
        ))
      ),
    )),

    // A scalar argument distinguishes `$h{chr $k}` from the key `$h{chr}`.
    // Allowing arbitrary spaced arguments here also turns `$h{foo + 1}`
    // into a call and can make a heredoc body parse as code.
    _key_argument: $ => $.scalar_variable,
    key_call: $ => seq(
      $.call_expression_with_bareword,
      field('args', alias($._key_argument, $.arguments)),
    ),

    _hash_keys: $ => hashKeyList($, getHashKeyValues($)),
    _quoted_hash_keys: $ => hashKeyList($, choice(getHashKeyValues($), $._quoted_subscript)),

    hash_access_variable_simple: $ => prec.left(PRECEDENCE.TERM, seq(
      field('hash_variable', getHashKeySimpleLeft($)),
      '{',
      field('key', $._hash_keys),
      '}',
    )),

    hash_access_variable: $ => prec.left(PRECEDENCE.TERM, seq(
      field('hash_variable', getLValueRules($)),
      $.arrow_operator,
      '{',
      field('key', $._hash_keys),
      '}',
    )),

    hash_access_complex: $ => prec.left(PRECEDENCE.TERM, seq(
      field('hash_variable', $.array),
      repeat1(prec.right(
        seq(
          optional($.arrow_operator),
          '{',
          field('key', commaSeparated($, $._expression)),
          '}',
        )
      )),
    )),

    array_variable: $ => prec(PRECEDENCE.TERM, choice(
      /@[+-_!]/,                // special array variable
      /@\^[A-Z]/,               // %^H
      /@[a-zA-Z0-9_]+/
    )),

    hash_variable: $ => prec(PRECEDENCE.TERM, choice(
      /%[!+-]/,                 // special hash variables
      /%\^[A-Z]/,               // %^H
      /%[a-zA-Z0-9_]+/
    )),

    _list: $ => choice(
      $._array_type,
      $.array_variable,
    ),

    array: $ => prec.left(PRECEDENCE.TERM, with_brackets(
      optional(commaSeparated($, $._expression, false))
    )),

    array_ref: $ => prec.left(PRECEDENCE.TERM, seq(
      '[',
      optional(commaSeparated($, $._expression)),
      ']',
    )),

    hash_ref: $ => prec.left(PRECEDENCE.TERM, seq(
      optional('+'), // to make into a hash_ref rather than a block
      '{',
      optional(choice($.call_expression_with_spaced_args, commaSeparated($, $._expression))),
      '}'
    )),

    // refer - https://perldoc.perl.org/perlref
    _reference: $ => choice(
      $.array_ref,
      $.hash_ref,
      $.scalar_variable, // doubtful
      $.to_reference,
      $.anonymous_function,
    ),

    to_reference: $ => prec.right(PRECEDENCE.SYMBOLIC_UNARY, seq(
      field('operator', '\\'),
      field('variable', $._expression), // this is to make anything a reference
    )),

    _dereference: $ => prec.right(choice(
      $.scalar_dereference,
      $.array_dereference,
      $.hash_dereference,
    )),

    // ${\(1)}
    // lower precedence than a scalar variable?
    scalar_dereference: $ => prec.right(PRECEDENCE.TERM, seq(
      '$',
      choice(
        with_curly_brackets($._expression_list),
        with_or_without_curly_brackets($.scalar_dereference),
        with_or_without_curly_brackets($.scalar_variable),
      ),
    )),
    length_expression: $ => choice(
      prec.right(PRECEDENCE.TERM, seq('$#', choice(
        with_curly_brackets($._expression_list),
        with_or_without_curly_brackets($.identifier),
        $.scalar_variable,
        $.scalar_dereference,
      ))),
      prec.left(PRECEDENCE.ARROW_OPERATOR, seq(
        field('array_reference', getLValueRules($)), $.arrow_operator, $.array_last_index,
      )),
    ),

    array_last_index: $ => token('$#*'),

    array_dereference: $ => choice(
      prec.left(PRECEDENCE.ARROW_OPERATOR, seq(getLValueRules($), $.arrow_operator, '@*')),
      prec.right(PRECEDENCE.TERM, seq('@', choice(
        with_curly_brackets($._expression),
        with_or_without_curly_brackets($.array_dereference),
        with_or_without_curly_brackets($.scalar_variable),
        with_or_without_brackets($.special_scalar_variable),
        with_or_without_brackets($.hash_access_variable_simple),
        with_or_without_brackets($.hash_access_variable),
      ))),
    ),

    hash_dereference: $ => prec.left(PRECEDENCE.TERM ,seq(
      '%',
      choice(
        with_curly_brackets($._expression),
        with_or_without_curly_brackets($.hash_dereference),
        with_or_without_curly_brackets($.scalar_variable),
        with_or_without_brackets($.special_scalar_variable),
        with_or_without_brackets($.hash_access_variable_simple),
        with_or_without_brackets($.hash_access_variable),
      ),
    )),

    // cat => 'meow', meta => {}
    // key_value_pair: $ => prec.left(PRECEDENCE.COMMA_OPERATORS, seq(
    //   field('key', choice(
    //     alias($.identifier, $.bareword),
    //     alias($.keywords_in_hash_key, $.bareword),
    //     $.variable_declaration,
    //     $._expression,
    //   )),
    //   prec.right(seq(
    //     $.hash_arrow_operator,
    //     field('value', $._expression),
    //   )),
    // )),

    // Perl also quotes a word that follows a minus and blanks when the two
    // are the whole subscript: $h{- and}, $h{- sub}. Without the blanks the
    // scanner reads one dash_bareword. The scanner yields the keyword only
    // before the closing brace, so $h{- sub { 1 }}, $h{- for::bar()} and
    // @h{- require, 1} stay expressions.
    //
    // Always aliased to unary_expression, the shape of the same key before a
    // fat comma: - and => 1. The rule is visible because the subscript would
    // inherit the fields of a hidden rule.
    signed_keyword_key: $ => seq(
      field('operator', '-'),
      field('variable', alias($._keyword_in_subscript, $.keywords_in_hash_key)),
    ),

    keywords_in_hash_key: $ => prec.left(PRECEDENCE.TERM,
      choice(
        'sub',
        'state',
        'require',
        'and',
        'not',
      ),
    ),

    // these two are same, but different operators. Check https://perldoc.perl.org/perlobj#Method-Invocation
    arrow_operator: $ => prec.left(PRECEDENCE.ARROW_OPERATOR, '->'),
    method_arrow_operator: $ => prec.left(PRECEDENCE.ARROW_OPERATOR, '->'),

    _comma_operator: $ => prec(PRECEDENCE.COMMA_OPERATORS, choice($.normal_comma, $.fat_comma)),
    // Perl permits an empty element after a fat comma, even when the key
    // is an expression like - sub. The scanner only needs to see the =>.
    _list_separator: $ => prec.right(PRECEDENCE.COMMA_OPERATORS, choice(
      $.normal_comma, seq($.fat_comma, optional($._comma_operator)),
    )),
    normal_comma: $ => ',',
    fat_comma: $ => '=>',

    // some key words
    super: $ => 'SUPER',
    no_require: $ => '-norequire',

    _any_whitespace: $ => choice(
      ' ',
      '\n',
      '\t',
      '\r'
    ),

    // single line comment
    comments: $ => prec(PRECEDENCE.COMMENTS, seq(
      '#', COMMENT_TEXT
    )),

  }
});

/**
 * repeats the rule comma separated, like
 * rule, rule => rule, rule => rule
 * example: my (a, b);
 * using it in the above.
 * @param {*} rule 
 */
function commaItem($, rule, wrapBrackets) {
  const base = wrapBrackets ? with_or_without_brackets(rule) : rule;
  return rule.name === '_expression'
    ? choice(
        base,
        prec.right(PRECEDENCE.COMMA_OPERATORS, seq(
          repeat1(seq($.keywords_in_hash_key, $.fat_comma)),
          optional(with_or_without_brackets(rule)),
        )),
      )
    : base;
}

// With `listPrecedence`, a list of two or more items carries that dynamic
// precedence, and so does a single item with a separator after it. A single
// item alone carries none.
function commaSeparated($, rule, wrapFirst = true, listPrecedence = 0) {
  const separator = rule.name === '_expression' ? $._list_separator : $._comma_operator;
  const first = commaItem($, rule, wrapFirst);
  const next = prec.left(PRECEDENCE.COMMA_OPERATORS, seq(separator, prec(PRECEDENCE.COMMA_OPERATORS, commaItem($, rule, true))));
  if (listPrecedence === 0) {
    return prec.left(PRECEDENCE.COMMA_OPERATORS, seq(first, repeat(next), optional(separator)));
  }
  return prec.left(PRECEDENCE.COMMA_OPERATORS, choice(
    seq(first, optional(prec.dynamic(listPrecedence, separator))),
    prec.dynamic(listPrecedence, seq(first, repeat1(next), optional(separator))),
  ));
}

function hashKeyList($, key) {
  return prec.left(PRECEDENCE.COMMA_OPERATORS, seq(
    key,
    repeat(seq($._list_separator, key)),
    optional($._list_separator),
  ));
}

/**
 * Given a rule, returns back a rule with and without
 * brackets on them.
 * 
 * print ("hello"); vs print "hello"
 * 
 * @param {any} rule the rule
 * @returns choice of rules
 */
function with_or_without_brackets(rule) {
  return choice(
    rule,
    prec.left(PRECEDENCE.TERM, seq('(', rule, ')')),
  );
}

function with_brackets(rule) {
  return prec.left(PRECEDENCE.TERM, seq('(', rule, ')'));
}
// TODO: the above should be like this, test it
// function with_or_without_brackets(rule) {
//   return choice(
//     rule,
//     prec(PRECEDENCE.TERM, seq('(', rule, ')')),
//   );
// }

/**
 * Given a rule, returns back a rule with and without
 * curly brackets on them.
 * 
 * @$array vs @{$array}
 * 
 * @param {any} rule the rule
 * @returns choice of rules
 */
 function with_or_without_curly_brackets(rule) {
  return choice(
    rule,
    prec.left(PRECEDENCE.TERM, seq('{', rule, '}')),
  );
}

function with_curly_brackets(rule) {
  return prec.left(PRECEDENCE.TERM, seq('{', rule, '}'));
}

function fileSingleLine($, suffix) {
  return prec.left(seq(
    $._expression_or_return_expression,
    choice(...modifierNames.map(name => alias($[`_${name}${suffix}`], $[`${name}_simple_statement`]))),
  ));
}

function fileModifiers(suffix, terminated) {
  return Object.fromEntries(modifierNames.map(name => [`_${name}${suffix}`, $ => {
    const head = prec.left(seq(
      name === 'for' ? choice('for', 'foreach') : name,
      field(name === 'for' ? 'list' : 'condition', choice($.parenthesized_argument, $.arguments)),
    ));
    return terminated ? prec.left(seq(head, $.semi_colon)) : head;
  }]));
}

function barewordName($) {
  return seq(
    optional(seq(field('package_name', $.package_name), token.immediate('::'))),
    field('function_name', $.identifier),
  );
}

// Calls accepted on either side of `++` and `--`.
function getCallResults($) {
  return choice(
    $.call_expression_with_args_with_brackets,
    $.call_expression_with_variable,
    $.call_expression_recursive,
    $.method_invocation,
  );
}

function getLValueRules($) {
  return choice(
    $._variables,
    $.length_expression,

    $.array_ref,
    $.hash_ref,

    $._access_variables,
    // $.hash_access_complex,
    // $.array_access_complex,
    $.array, // TODO: is it replacement of above?

    $.call_expression_with_args_with_brackets,
    $.call_expression_with_variable,
    $.call_expression_with_bareword,
    with_curly_brackets($.call_expression_with_spaced_args),
    $.call_expression_recursive,
    $.method_invocation,

    $.anonymous_function,

    $.scalar_dereference,
  );
}

function getHashKeyValues($) {
  return choice(
    $.keywords_in_hash_key,
    alias($._keyword_in_subscript, $.keywords_in_hash_key),
    alias($._dash_bareword_in_subscript, $.dash_bareword),
    // The scanner claims a word before a fat comma in a subscript as well:
    // @h{sub => 1}, $h{-sep => ','}.
    alias($._keyword_before_comma, $.keywords_in_hash_key),
    alias($._dash_bareword_before_comma, $.dash_bareword),
    alias($.signed_keyword_key, $.unary_expression),
    $.unary_expression,
    $.array,
    $.word_list_qw,
    $.call_expression_with_args_with_brackets,
    alias($.key_call, $.call_expression_with_spaced_args),
    alias($.unary_call, $.call_expression_with_spaced_args),
    $._variables,
    $._string,
    $.binary_expression,
    $._numeric_literals,
    $._access_variables,
    $.method_invocation,
    $.scalar_dereference,
    $.identifier,
  );
}

function getHashKeySimpleLeft($) {
  return choice(
    $.array_variable,
    $.hash_variable,
    $.array,
    $._access_variables,
    $.scalar_variable,
    $.special_scalar_variable,
    $.hash_dereference,
    $.array_dereference,
    $.package_variable,
  );
}

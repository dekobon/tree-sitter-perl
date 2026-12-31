// cc -std=c11 -Isrc test/scanner.c -o test-scanner && ./test-scanner
#include <assert.h>
#include "../src/scanner.c"

typedef struct {
  TSLexer lexer;
  const unsigned char *current;
  const unsigned char *next;
  const unsigned char *end;
  const unsigned char *marked;
  bool lookahead_is_eof;
} Input;

static void next_char(TSLexer *lexer, bool skip) {
  (void)skip;
  Input *input = (Input *)lexer;
  input->current = input->next;
  if (input->next < input->end) {
    const unsigned char *p = input->next;
    size_t rem = (size_t)(input->end - p);
    uint32_t cp = 0xFFFD;
    size_t len = 1;
    if (p[0] < 0x80) {
      cp = p[0];
    } else if ((p[0] & 0xE0) == 0xC0 && rem >= 2 &&
               (p[1] & 0xC0) == 0x80 && p[0] >= 0xC2) {
      cp = ((uint32_t)(p[0] & 0x1F) << 6) | (uint32_t)(p[1] & 0x3F);
      len = 2;
    } else if ((p[0] & 0xF0) == 0xE0 && rem >= 3 &&
               (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
               !(p[0] == 0xE0 && p[1] < 0xA0) &&
               !(p[0] == 0xED && p[1] >= 0xA0)) {
      cp = ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) |
           (uint32_t)(p[2] & 0x3F);
      len = 3;
    } else if (p[0] >= 0xF0 && p[0] <= 0xF4 && rem >= 4 &&
               (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80 &&
               (p[3] & 0xC0) == 0x80 &&
               !(p[0] == 0xF0 && p[1] < 0x90) &&
               !(p[0] == 0xF4 && p[1] >= 0x90)) {
      cp = ((uint32_t)(p[0] & 0x07) << 18) | ((uint32_t)(p[1] & 0x3F) << 12) |
           ((uint32_t)(p[2] & 0x3F) << 6) | (uint32_t)(p[3] & 0x3F);
      len = 4;
    }
    input->next += len;
    lexer->lookahead = (int32_t)cp;
    input->lookahead_is_eof = false;
  } else {
    lexer->lookahead = 0;
    input->lookahead_is_eof = true;
  }
}

static void mark(TSLexer *lexer) {
  Input *input = (Input *)lexer;
  input->marked = input->current;
}

static bool eof(const TSLexer *lexer) {
  const Input *input = (const Input *)lexer;
  return input->lookahead_is_eof;
}

static Input input(const void *text, size_t length) {
  Input result = {
    .lexer = {.advance = next_char, .mark_end = mark, .eof = eof},
    .current = text,
    .next = text,
    .end = (const unsigned char *)text + length,
  };
  next_char(&result.lexer, false);
  return result;
}

static int token_bytes(Scanner *scanner, enum TokenType expected, const void *text, size_t length) {
  bool valid[EXTERNAL_TOKEN_COUNT] = {0};
  valid[expected] = true;
  Input lexer_input = input(text, length);
  return scan(scanner, &lexer_input.lexer, valid) ? lexer_input.lexer.result_symbol : -1;
}

static int token(Scanner *scanner, enum TokenType expected, const char *text) {
  return token_bytes(scanner, expected, text, strlen(text));
}

static void test_braced_elements(Scanner *scanner) {
  assert(token(scanner, BRACED_ELEMENT_NAME, "::map{key}") == BRACED_ELEMENT_NAME);
  assert(token(scanner, BRACED_ELEMENT_NAME, "pkg::list->[0]") == BRACED_ELEMENT_NAME);
  assert(token(scanner, BRACED_ELEMENT_NAME, "pkg::call()") == -1);
  assert(token(scanner, BRACED_ELEMENT_NAME, "obj->method()") == -1);
  assert(token(scanner, BRACED_ELEMENT_NAME, "1[0]") == -1);
}

static void test_scalar_digits(Scanner *scanner) {
  const char *unicode_utf8[] = {"\xD9\xA0", "\xF0\x9D\x9F\x98", "\xF0\xB9\x83\x83", "\xF4\x8F\xBF\xBF", NULL};
  for (unsigned i = 0; unicode_utf8[i]; i++) {
    Input lexer_input = input(unicode_utf8[i], strlen(unicode_utf8[i]));
    assert(!isSpecialVariableIdentifier(&lexer_input.lexer));
  }
  assert(token(scanner, SCALAR_VARIABLE_EXTERNAL, "0a") == SCALAR_VARIABLE_EXTERNAL);
  assert(token(scanner, SCALAR_VARIABLE_EXTERNAL, "99") == SCALAR_VARIABLE_EXTERNAL);
  assert(token(scanner, SCALAR_VARIABLE_EXTERNAL, "0") == -1);
  assert(token(scanner, SCALAR_VARIABLE_EXTERNAL, "9{") == -1);
  assert(token(scanner, SCALAR_VARIABLE_EXTERNAL, "") == -1);
}

// Scan one token and return the unread input, which starts at the lookahead.
static const char *scan_text(Scanner *scanner, enum TokenType expected, const char *text, int *symbol) {
  bool valid[EXTERNAL_TOKEN_COUNT] = {0};
  valid[expected] = true;
  Input lexer_input = input(text, strlen(text));
  *symbol = scan(scanner, &lexer_input.lexer, valid) ? (int)lexer_input.lexer.result_symbol : -1;
  return (const char *)lexer_input.current;
}

// `method` and `func` name a declaration only before `name {`, with an
// optional `(...)` and `:attr` in between.
static void test_declarator_keyword(Scanner *scanner) {
  const int decl = DECLARATOR_KEYWORD;
  assert(token(scanner, decl, "method foo { 1 }") == decl);
  assert(token(scanner, decl, "  func foo($x) {") == decl);
  assert(token(scanner, decl, "method m {") == decl);
  assert(token(scanner, decl, "method foo :lvalue {") == decl);
  assert(token(scanner, decl, "method foo ($x, $y = f(1)) :lvalue {") == decl);
  assert(token(scanner, decl, "method # c\n foo # c\n () # c\n {") == decl);
  assert(token(scanner, decl, "method foo($x = \")\") {") == decl);
  assert(token(scanner, decl, "method foo($x = '\\')', $y) {") == decl);
  assert(token(scanner, decl, "method foo($x, # c)\n $y) {") == decl);
  assert(token(scanner, decl, "method foo($#x) {") == decl);
  assert(token(scanner, decl, "method sort {") == decl);
  assert(token(scanner, decl, "method q {") == decl);
  assert(token(scanner, decl, "method subs {") == decl);
  // A comment may touch the `(` that opens the signature or a `,`, and any `#`
  // outside parentheses starts one. `$'` and `$"` are variables.
  assert(token(scanner, decl, "method foo(# it's (\n $x) {") == decl);
  assert(token(scanner, decl, "method foo($x,# a )\n $y) {") == decl);
  assert(token(scanner, decl, "method foo($x = $', $y = $\") {") == decl);
  assert(token(scanner, decl, "method foo($x = $#{$y}) {") == decl);
  assert(token(scanner, decl, "method foo(#) {\n1);") == -1);
  assert(token(scanner, decl, "method foo($x = q(#)) {") == decl);
  assert(token(scanner, decl, "method foo($x = qq{a{)}b}) {") == decl);
  assert(token(scanner, decl, "method foo($x = q {)}) {") == decl);
  assert(token(scanner, decl, "method foo($x = $h{ q }) {") == decl);
  assert(token(scanner, decl, "method foo($x = 1# )\n) {") == decl);
  assert(token(scanner, decl, "method foo(m!\\) {!);") == -1);
  assert(token(scanner, decl, "method foo(q!) {!);") == -1);
  assert(token(scanner, decl, "method foo :lvalue# {\n;") == -1);
  // Attributes must lead to a block, or the grammar cannot finish the rule.
  assert(token(scanner, decl, "method foo :lvalue ($x) {") == decl);
  assert(token(scanner, decl, "method foo : lvalue : method\n{") == decl);
  assert(token(scanner, decl, "method foo :Path('/a;b') Args(0) {") == decl);
  assert(token(scanner, decl, "method foo :lvalue;\nsub bar { 1 }") == -1);
  assert(token(scanner, decl, "method foo :lvalue") == -1);
  assert(token(scanner, decl, "method foo: bar();\nif ($x) {") == -1);
  // Blanks are the grammar's extras and names are ASCII in every locale.
  assert(token(scanner, decl, "\xC2\xA0method\xC2\xA0" "foo\xE2\x80\x8B{") == decl);
  assert(token(scanner, decl, "method m\xC2\xA0{") == decl);
  assert(token(scanner, decl, "method caf\xC3\xA9 {") == -1);
  assert(token(scanner, decl, "method foo\xE3\x80\x80{") == -1);
  assert(token(scanner, decl, "\xE3\x80\x80method foo {") == -1);
  assert(token(scanner, KEYWORD_BEFORE_COMMA, "\xC2\xA0" "and => 1") == KEYWORD_BEFORE_COMMA);
  // An unbalanced parenthesis in a string must not pair with a later one.
  assert(token(scanner, decl, "method warn(\"(\");\nif ($x =~ /\\)/) {") == -1);
  assert(token(scanner, decl, "func sub { 1 }") == -1);
  assert(token(scanner, decl, "func do { 1 }") == -1);
  assert(token(scanner, decl, "method if { 1 }") == -1);
  assert(token(scanner, decl, "func foreach($x) { 1 }") == -1);
  assert(token(scanner, decl, "func q{abc}") == -1);
  assert(token(scanner, decl, "func q {abc}") == decl);
  // A block cannot follow a quoted string, so parentheses that touch a quote
  // operator and lead to a block are a signature. `s`, `tr` and `y` take the
  // braces as their second part unless a blank comes first.
  assert(token(scanner, decl, "method m($x) { 1 }") == decl);
  assert(token(scanner, decl, "func m($x) {") == decl);
  assert(token(scanner, decl, "func qw(a b) {") == decl);
  assert(token(scanner, decl, "method m($x)# c\n{") == decl);
  assert(token(scanner, decl, "method y($x) { 1 }") == decl);
  assert(token(scanner, decl, "method s($x)\n{") == decl);
  assert(token(scanner, decl, "method tr($x) {") == decl);
  assert(token(scanner, decl, "method y($x){ 1 }") == -1);
  assert(token(scanner, decl, "func s(a){b}") == -1);
  assert(token(scanner, decl, "func tr(a){b}") == -1);
  assert(token(scanner, decl, "func m($x);") == -1);
  assert(token(scanner, decl, "func qq(a\\) {b});") == -1);
  assert(token(scanner, decl, "func q($\\) {b});") == -1);
  assert(token(scanner, decl, "method q($x = $\\) { 1 }") == decl);
  assert(token(scanner, decl, "func m(a\\) {b});") == -1);
  assert(token(scanner, decl, "func qr(a\\) {b});") == -1);
  assert(token(scanner, decl, "func qq(a\\\\\\) {b});") == -1);
  assert(token(scanner, decl, "method m($x = $\\) { 1 }") == decl);
  assert(token(scanner, decl, "method m($x = \\($a)) { 1 }") == decl);
  assert(token(scanner, decl, "func m($x), { 1 }") == -1);
  assert(token(scanner, decl, "func tr(a)(b);") == -1);
  assert(token(scanner, decl, "func m[$x] { 1 }") == -1);
  assert(token(scanner, decl, "func m:lvalue { 1 }") == -1);
  assert(token(scanner, decl, "func m{ 1 }") == -1);
  assert(token(scanner, decl, "method(1)") == -1);
  assert(token(scanner, decl, "method") == -1);
  assert(token(scanner, decl, "method foo") == -1);
  assert(token(scanner, decl, "method foo;") == -1);
  assert(token(scanner, decl, "method foo, { 1 }") == -1);
  assert(token(scanner, decl, "method foo($x);") == -1);
  assert(token(scanner, decl, "method foo($x") == -1);
  assert(token(scanner, decl, "method Foo::bar {") == -1);
  assert(token(scanner, decl, "method::foo {") == -1);
  assert(token(scanner, decl, "method => 1") == -1);
  assert(token(scanner, decl, "method $x {") == -1);
  assert(token(scanner, decl, "method 1 {") == -1);
  assert(token(scanner, decl, "methods foo {") == -1);
  assert(token(scanner, decl, "fun foo {") == -1);
  assert(token(scanner, decl, "sub foo {") == -1);
  // An embedded NUL is not the end of input and not part of a name.
  assert(token_bytes(scanner, decl, "method foo\0{", 12) == -1);
  assert(token_bytes(scanner, decl, "method foo(\0) {", 15) == decl);

  // The lookahead is bounded: the block must start within SIGNATURE_LOOKAHEAD
  // characters of the keyword, not counting the name.
  static char text[SIGNATURE_LOOKAHEAD + 32] = "func foo(";
  memset(text + 9, ' ', SIGNATURE_LOOKAHEAD);
  memcpy(text + 9 + SIGNATURE_LOOKAHEAD - 3, ") {", 4);
  assert(token(scanner, decl, text) == -1);
  memcpy(text + 9, "'\\n'", 4);
  assert(token(scanner, decl, text) == -1);
  memcpy(text + 9 + SIGNATURE_LOOKAHEAD - 4, ") {", 4);
  assert(token(scanner, decl, text) == decl);
  memset(text + 8, ' ', SIGNATURE_LOOKAHEAD);
  memcpy(text + 8 + SIGNATURE_LOOKAHEAD - 2, ":x{", 4);
  assert(token(scanner, decl, text) == -1);
  memcpy(text + 8 + SIGNATURE_LOOKAHEAD - 3, ":x{", 4);
  assert(token(scanner, decl, text) == decl);
  // Comments count too, in a signature and around it. To the parser the `#`
  // of `/\) #/` or `q #a#` is no comment, so a line can hold many candidates.
  static char comment[2 * SIGNATURE_LOOKAHEAD];
  const char *const starts[] = {"func foo(# ", "func a(/\\) #", "func q #", "func # ", NULL};
  for (unsigned i = 0; starts[i]; i++) {
    const size_t start = strlen(starts[i]);
    memset(comment, 'c', sizeof(comment) - 1);
    memcpy(comment, starts[i], start);
    int symbol = 0;
    const char *rest = scan_text(scanner, decl, comment, &symbol);
    assert(symbol == -1 && (size_t)(rest - comment) <= strlen("func foo") + SIGNATURE_LOOKAHEAD);
  }
  memcpy(comment, starts[0], strlen(starts[0]));
  memcpy(comment + SIGNATURE_LOOKAHEAD / 2, "\n) {", 5);
  assert(token(scanner, decl, comment) == decl);

  // The token does not displace an autoquoted keyword.
  const bool both[EXTERNAL_TOKEN_COUNT] = {[DECLARATOR_KEYWORD] = true, [KEYWORD_BEFORE_COMMA] = true};
  Input key = input("for => 1", 8);
  assert(scan(scanner, &key.lexer, both) && key.lexer.result_symbol == KEYWORD_BEFORE_COMMA);
  Input word = input("method foo {", 12);
  assert(scan(scanner, &word.lexer, both) && word.lexer.result_symbol == DECLARATOR_KEYWORD);
  // The token is the keyword alone, however far the lookahead read.
  assert(word.marked == word.end - strlen(" foo {") && word.current == word.end - 1);
}

// `given`, `when` and `default` start a statement of the switch feature only
// before their block, which follows a `(...)` for `given` and `when`.
// Where a statement can start the parser asks for the three switch words
// together.
static int switch_token(Scanner *scanner, const void *text, size_t length) {
  const bool valid[EXTERNAL_TOKEN_COUNT] = {
    [GIVEN_KEYWORD] = true, [WHEN_KEYWORD] = true, [DEFAULT_KEYWORD] = true,
  };
  Input lexer_input = input(text, length);
  return scan(scanner, &lexer_input.lexer, valid) ? lexer_input.lexer.result_symbol : -1;
}

static int switch_word(Scanner *scanner, const char *text) {
  return switch_token(scanner, text, strlen(text));
}

// `given` and `when` are claimed before `(`, and `default` before `{`. The
// parser tells a statement from a call, so both start with the same token.
static void test_switch_keywords(Scanner *scanner) {
  const int given = GIVEN_KEYWORD, when = WHEN_KEYWORD, fallback = DEFAULT_KEYWORD;
  assert(switch_word(scanner, "given ($x) {") == given);
  assert(switch_word(scanner, "  given($x){") == given);
  assert(switch_word(scanner, "given # c {\n (") == given);
  assert(switch_word(scanner, "when (1) { 1 }") == when);
  assert(switch_word(scanner, "default { 1 }") == fallback);
  assert(switch_word(scanner, "default{") == fallback);
  assert(switch_word(scanner, "default # c (\n {") == fallback);
  // The scanner reads no further than the `(`, so it also claims the name
  // of a call. The parser tells the call from the statement.
  assert(switch_word(scanner, "when(1);") == when);
  assert(switch_word(scanner, "when (") == when);
  // Without the `(` or the `{` the word is a name: a key, a label, a
  // package or part of a longer word.
  assert(switch_word(scanner, "given $x {") == -1);
  assert(switch_word(scanner, "given { 1 }") == -1);
  assert(switch_word(scanner, "given => (1)") == -1);
  assert(switch_word(scanner, "given: (1)") == -1);
  assert(switch_word(scanner, "given;") == -1);
  assert(switch_word(scanner, "given") == -1);
  assert(switch_word(scanner, "given::up($x) {") == -1);
  assert(switch_word(scanner, "givens ($x) {") == -1);
  assert(switch_word(scanner, "when $x;") == -1);
  assert(switch_word(scanner, "when 1 { 1 }") == -1);
  assert(switch_word(scanner, "when { 1 }") == -1);
  assert(switch_word(scanner, "whenever (1) {") == -1);
  assert(switch_word(scanner, "default(1) {") == -1);
  assert(switch_word(scanner, "default => { a => 1 }") == -1);
  assert(switch_word(scanner, "default: { 1 }") == -1);
  assert(switch_word(scanner, "default;") == -1);
  assert(switch_word(scanner, "default") == -1);
  assert(switch_word(scanner, "defaults {") == -1);
  assert(switch_word(scanner, "default::value {") == -1);
  // In an argument list the grammar accepts `given` and `when` as the name
  // of a call, and `default` not at all. Nothing is claimed there, so that
  // `foo when ($x);` keeps its modifier.
  assert(token(scanner, when, "when ($x);") == -1);
  assert(token(scanner, given, "given ($x) {") == -1);
  const bool argument[EXTERNAL_TOKEN_COUNT] = {[GIVEN_KEYWORD] = true, [WHEN_KEYWORD] = true};
  Input modifier = input("when ($x);", 10);
  assert(!scan(scanner, &modifier.lexer, argument));
  // Each word is claimed only as its own token.
  assert(token(scanner, fallback, "default {") == fallback);
  assert(token(scanner, fallback, "given ($x) {") == -1);
  assert(token(scanner, fallback, "when (1) {") == -1);
  // Blanks are the grammar's extras, and an embedded NUL is not one.
  assert(switch_word(scanner, "\xC2\xA0when\xC2\xA0\xE2\x80\x8B(1) {") == when);
  assert(switch_word(scanner, "default\xE3\x80\x80{") == -1);
  assert(switch_token(scanner, "default\0{", 9) == -1);
  assert(switch_token(scanner, "when\0(1)", 8) == -1);

  // The gap before the `(` or the `{` is bounded, and a comment spends the
  // budget as blanks do.
  static char text[SIGNATURE_LOOKAHEAD + 16] = "when";
  memset(text + 4, ' ', SIGNATURE_LOOKAHEAD);
  strcpy(text + 4 + SIGNATURE_LOOKAHEAD, "(1)");
  assert(switch_word(scanner, text) == when);
  memset(text + 4, ' ', SIGNATURE_LOOKAHEAD + 1);
  strcpy(text + 5 + SIGNATURE_LOOKAHEAD, "(1)");
  assert(switch_word(scanner, text) == -1);
  static char open[2 * SIGNATURE_LOOKAHEAD];
  const char *const starts[] = {"when # ", "given # ", "default # ", NULL};
  for (unsigned i = 0; starts[i]; i++) {
    memset(open, 'c', sizeof(open) - 1);
    memcpy(open, starts[i], strlen(starts[i]));
    const bool valid[EXTERNAL_TOKEN_COUNT] = {
      [GIVEN_KEYWORD] = true, [WHEN_KEYWORD] = true, [DEFAULT_KEYWORD] = true,
    };
    Input comment = input(open, strlen(open));
    assert(!scan(scanner, &comment.lexer, valid));
    assert((size_t)((const char *)comment.current - open) <= strlen("default") + SIGNATURE_LOOKAHEAD + 1);
  }

  // The tokens do not displace an autoquoted keyword or each other.
  const bool statement[EXTERNAL_TOKEN_COUNT] = {
    [GIVEN_KEYWORD] = true, [WHEN_KEYWORD] = true, [DEFAULT_KEYWORD] = true,
    [DECLARATOR_KEYWORD] = true, [KEYWORD_BEFORE_COMMA] = true,
  };
  Input key = input("for => 1", 8);
  assert(scan(scanner, &key.lexer, statement) && key.lexer.result_symbol == KEYWORD_BEFORE_COMMA);
  Input declared = input("method when { 1 }", 17);
  assert(scan(scanner, &declared.lexer, statement) && declared.lexer.result_symbol == DECLARATOR_KEYWORD);
  Input pair = input("default => 1", 12);
  assert(!scan(scanner, &pair.lexer, statement));
  Input arm = input("when (1) { 1 }", 14);
  assert(scan(scanner, &arm.lexer, statement) && arm.lexer.result_symbol == WHEN_KEYWORD);
  // The token is the keyword alone, and the lookahead stops at the `(`.
  assert(arm.marked == arm.end - strlen(" (1) { 1 }") && arm.current == arm.end - strlen("(1) { 1 }"));
  Input last = input("default {", 9);
  assert(scan(scanner, &last.lexer, statement) && last.lexer.result_symbol == DEFAULT_KEYWORD);
  assert(last.marked == last.end - strlen(" {"));
  // The marker after the list reads nothing, whatever follows the `)`, and
  // is not returned while the parser recovers from an error.
  const bool marker[EXTERNAL_TOKEN_COUNT] = {[SWITCH_LIST_END] = true};
  const char *const after[] = {" { 1 }", "{", ";", " or die;", "\n# c\n{", "", "\n=pod\n\n=cut\n{"};
  for (size_t i = 0; i < sizeof after / sizeof *after; i++) {
    Input rest = input(after[i], strlen(after[i]));
    assert(scan(scanner, &rest.lexer, marker) && rest.lexer.result_symbol == SWITCH_LIST_END);
    assert(rest.current == (const unsigned char *)after[i] && rest.marked == NULL);
  }
  bool recovery[EXTERNAL_TOKEN_COUNT];
  memset(recovery, true, sizeof recovery);
  Input broken = input(" { 1 }", 6);
  assert(!scan(scanner, &broken.lexer, recovery));
}

static void test_before_comma_and_sub(Scanner *scanner) {
  const int boundary = BEFORE_COMMA_AND_SUB;
  const char text[] = ", # comment\n  sub after { 2 }";
  Input comma = input(text, strlen(text));
  const bool valid[EXTERNAL_TOKEN_COUNT] = {[BEFORE_COMMA_AND_SUB] = true};
  assert(scan(scanner, &comma.lexer, valid) && comma.lexer.result_symbol == boundary);
  assert(comma.marked == (const unsigned char *)text);
  const char pair[] = "=> # comment\nsub after { 2 }";
  Input fat = input(pair, strlen(pair));
  assert(scan(scanner, &fat.lexer, valid) && fat.lexer.result_symbol == boundary);
  assert(fat.marked == (const unsigned char *)pair);
  assert(token(scanner, boundary, "=>\nsub { 2 }") == -1);
  assert(token(scanner, boundary, "=> sub f;") == -1);
  assert(token(scanner, boundary, "=\nsub f;") == -1);
  assert(token(scanner, boundary, "==\nsub f;") == -1);
  assert(token(scanner, boundary, "=~\nsub f;") == -1);
  assert(token(scanner, boundary, ",\r\nsub f;") == boundary);
  assert(token(scanner, boundary, ",\nsub f($x) {") == boundary);
  assert(token(scanner, boundary, ", sub f;") == -1);
  assert(token(scanner, boundary, ",\nsub { 1 }") == -1);
  assert(token(scanner, boundary, ",\nsub => 1") == -1);
  assert(token(scanner, boundary, ",\nsub BEGIN {") == -1);
  assert(token(scanner, boundary, ",\nsub A::b {") == -1);
  assert(token(scanner, boundary, ",\nsubmarine f;") == -1);
  assert(token(scanner, SUB_AFTER_EXPRESSION, text) == -1);
  char long_gap[SIGNATURE_LOOKAHEAD + 16];
  long_gap[0] = ',';
  memset(long_gap + 1, ' ', SIGNATURE_LOOKAHEAD);
  strcpy(long_gap + 1 + SIGNATURE_LOOKAHEAD, "\nsub f;");
  assert(token(scanner, boundary, long_gap) == -1);
}

// `sub` ends the expression before it only where a named declaration starts.
static void test_sub_after_expression(Scanner *scanner) {
  const int sub = SUB_AFTER_EXPRESSION;
  assert(token(scanner, sub, "\nsub after { 2 }") == sub);
  assert(token(scanner, sub, " # c\n  sub after($x) {") == -1);
  assert(token(scanner, sub, " \n\t sub after($x) {") == sub);
  assert(token(scanner, sub, "\nsub after;") == sub);
  assert(token(scanner, sub, "\nsub after :lvalue {") == sub);
  assert(token(scanner, sub, "\nsub # c\n after # c\n {") == sub);
  assert(token(scanner, sub, "\nsub m { 1 }") == sub);
  // On the line of the expression a named sub is a syntax error.
  assert(token(scanner, sub, "sub after { 2 }") == -1);
  assert(token(scanner, sub, " sub after { 2 }") == -1);
  assert(token(scanner, sub, "\nsub { 1 }") == -1);
  assert(token(scanner, sub, "\nsub ($x) { 1 }") == -1);
  assert(token(scanner, sub, "\nsub => 1") == -1);
  assert(token(scanner, sub, "\nsub after") == -1);
  assert(token(scanner, sub, "\nsub after, 1") == -1);
  assert(token(scanner, sub, "\nsub after => 1") == -1);
  assert(token(scanner, sub, "\nsub Foo::bar {") == -1);
  assert(token(scanner, sub, "\nsub Foo:: {") == -1);
  assert(token(scanner, sub, "\nsub 1 {") == -1);
  assert(token(scanner, sub, "\nsub BEGIN { 1 }") == -1);
  assert(token(scanner, sub, "\nsub UNITCHECK { 1 }") == -1);
  assert(token(scanner, sub, "\nsub END { 1 }") == -1);
  assert(token(scanner, sub, "\nsub ENDS { 1 }") == sub);
  assert(token(scanner, sub, "\nsub UNITCHECKS { 1 }") == sub);
  assert(token(scanner, sub, "\nsub $x {") == -1);
  assert(token(scanner, sub, "\nsubs after {") == -1);
  assert(token(scanner, sub, "\nmy sub after {") == -1);
  assert(token(scanner, sub, "\nsub caf\xC3\xA9 {") == -1);
  assert(token_bytes(scanner, sub, "\nsub after\0{", 12) == -1);

  // The token is `sub` alone and does not displace a quoted `sub`.
  const bool both[EXTERNAL_TOKEN_COUNT] = {[SUB_AFTER_EXPRESSION] = true, [KEYWORD_BEFORE_COMMA] = true,
                                           [KEYWORD_IN_SUBSCRIPT] = true};
  Input word = input("\nsub after {", 12);
  assert(scan(scanner, &word.lexer, both) && word.lexer.result_symbol == SUB_AFTER_EXPRESSION);
  assert(word.marked == word.end - strlen(" after {"));
  Input key = input("\nsub => 1", 9);
  assert(scan(scanner, &key.lexer, both) && key.lexer.result_symbol == KEYWORD_BEFORE_COMMA);
  Input subscript = input("\nsub }", 6);
  assert(scan(scanner, &subscript.lexer, both) && subscript.lexer.result_symbol == KEYWORD_IN_SUBSCRIPT);
  Input other = input("\nfor => 1", 9);
  assert(scan(scanner, &other.lexer, both) && other.lexer.result_symbol == KEYWORD_BEFORE_COMMA);

  // The gaps around the name share the bound of a signature.
  static char text[SIGNATURE_LOOKAHEAD + 32] = "\nsub";
  memset(text + 4, ' ', SIGNATURE_LOOKAHEAD);
  memcpy(text + 4 + SIGNATURE_LOOKAHEAD / 2, "after", 5);
  memcpy(text + 4 + SIGNATURE_LOOKAHEAD + 4, "{", 2);
  assert(token(scanner, sub, text) == -1);
  text[4 + SIGNATURE_LOOKAHEAD + 4] = ' ';
  memcpy(text + 4 + SIGNATURE_LOOKAHEAD - 4, "{", 2);
  assert(token(scanner, sub, text) == sub);
}

static void test_embedded_nul_and_eof(void) {
  Scanner scanner = {0}, restored = {0};
  const char quoted_label[] = "'EOF\0X'", terminator[] = "\nEOF\0X";
  assert(token_bytes(&scanner, HEREDOC_START_IDENTIFIER, quoted_label,
                     sizeof(quoted_label) - 1) == HEREDOC_START_IDENTIFIER);

  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
  unsigned size = serialize(&scanner, state);
  assert(size > SNAPSHOT_HEADER);
  deserialize(&restored, state, size);
  assert(restored.pending_size == scanner.pending_size);
  assert(memcmp(restored.pending, scanner.pending, scanner.pending_size) == 0);

  const unsigned char nul[] = {0};
  assert(token(&restored, IMAGINARY_HEREDOC_START, "\r") == -1);
  assert(token(&restored, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  assert(token_bytes(&restored, HEREDOC_CONTENT, nul, sizeof(nul)) == HEREDOC_CONTENT);
  const char bare_cr[] = "\nEOF\0X\r";
  assert(token_bytes(&restored, HEREDOC_CONTENT, bare_cr, sizeof(bare_cr) - 1) == HEREDOC_CONTENT);
  assert(token_bytes(&restored, HEREDOC_CONTENT, terminator,
                     sizeof(terminator) - 1) == HEREDOC_END_IDENTIFIER);

  deserialize(&scanner, NULL, 0);
  const enum TokenType delimited[] = {
    STRING_SINGLE_Q_QUOTED_CONTENT, STRING_QQ_QUOTED_CONTENT, ELEMENT_IN_QW,
    REGEX_PATTERN, SEARCH_REPLACE_CONTENT, TRANSLITERATION_CONTENT,
  };
  for (size_t i = 0; i < sizeof(delimited) / sizeof(delimited[0]); i++) {
    assert(token_bytes(&scanner, delimited[i], nul, sizeof(nul)) == -1);
    assert(token(&scanner, delimited[i], "") == -1);
  }
  assert(token_bytes(&scanner, STRING_SINGLE_QUOTED_CONTENT, nul,
                     sizeof(nul)) == STRING_SINGLE_QUOTED_CONTENT);

  // A literal NUL is not EOF. The automatic semicolon is emitted only at
  // the true end of the bounded input.
  assert(token_bytes(&scanner, AUTOMATIC_SEMICOLON, nul, sizeof(nul)) == -1);
  assert(token_bytes(&scanner, AUTOMATIC_SEMICOLON, "", 0) == AUTOMATIC_SEMICOLON);
}

static void round_trip(const Scanner *scanner, Scanner *restored) {
  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
  deserialize(restored, state, serialize(scanner, state));
  assert(restored->start_delimiter_char == scanner->start_delimiter_char);
  assert(restored->end_delimiter_char == scanner->end_delimiter_char);
  assert(restored->is_delimiter_enclosing == scanner->is_delimiter_enclosing);
  assert(restored->depth == scanner->depth);
  assert(restored->is_separator_delimiter_parsed == scanner->is_separator_delimiter_parsed);
  assert(restored->in_heredoc_body == scanner->in_heredoc_body);
  assert(restored->parent_size == scanner->parent_size);
  assert(restored->pending_size == scanner->pending_size);
  assert(memcmp(restored->pending, scanner->pending, scanner->pending_size) == 0);
}

// The opener of an adjacent subscript says whether " delimits its string,
// the only place where \" in the subscript is a quote.
static void test_interpolated_subscripts(void) {
  const struct {
    enum TokenType content;
    const char *delimiter, *text;
    enum TokenType opener;
  } cases[] = {
    {STRING_DOUBLE_QUOTED_CONTENT, NULL, "{k}", INTERPOLATED_KEY_IN_QUOTES},
    {STRING_DOUBLE_QUOTED_CONTENT, NULL, "->[0]", INTERPOLATED_INDEX_IN_QUOTES},
    {HEREDOC_CONTENT, NULL, "{k}", INTERPOLATED_KEY},
    {HEREDOC_CONTENT, NULL, "->[0]", INTERPOLATED_INDEX},
    {STRING_QQ_QUOTED_CONTENT, "\"", "[0]", INTERPOLATED_INDEX_IN_QUOTES},
    {STRING_QQ_QUOTED_CONTENT, "\"", "->{k}", INTERPOLATED_KEY_IN_QUOTES},
    {STRING_QQ_QUOTED_CONTENT, "{", "{k}", INTERPOLATED_KEY},
    {STRING_QQ_QUOTED_CONTENT, "!", "->[0]", INTERPOLATED_INDEX},
  };
  for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
    Scanner scanner = {0}, restored = {0};
    if (cases[i].delimiter) {
      assert(token(&scanner, START_DELIMITER, cases[i].delimiter) == START_DELIMITER);
    }
    // The delimiter reaches the subscript through the snapshot.
    round_trip(&scanner, &restored);
    bool valid[EXTERNAL_TOKEN_COUNT] = {0};
    valid[cases[i].opener] = true;
    valid[cases[i].content] = true;
    Input subscript = input(cases[i].text, strlen(cases[i].text));
    assert(scan(&restored, &subscript.lexer, valid));
    assert(subscript.lexer.result_symbol == cases[i].opener);
    assert(subscript.marked == subscript.end - 2);
  }

  // An ordinary opener cannot stand in for a disabled quoted opener.
  Scanner scanner = {0};
  bool valid[EXTERNAL_TOKEN_COUNT] = {[STRING_DOUBLE_QUOTED_CONTENT] = true, [INTERPOLATED_KEY] = true};
  Input text = input("{k}", 3);
  assert(scan(&scanner, &text.lexer, valid));
  assert(text.lexer.result_symbol == STRING_DOUBLE_QUOTED_CONTENT);
}

static void test_qq_nesting(void) {
  Scanner scanner = {0}, restored = {0};
  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
  int symbol;

  // qq{ { $x } }: the open group survives the interpolation in the snapshot.
  assert(token(&scanner, START_DELIMITER, "{") == START_DELIMITER);
  const char *rest = scan_text(&scanner, STRING_QQ_QUOTED_CONTENT, " { $x } }", &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, "$x } }") == 0);
  assert(scanner.depth == 1);
  assert(serialize(&scanner, state) == SNAPSHOT_HEADER);
  uint32_t depth;
  memcpy(&depth, state, sizeof(depth));
  assert(depth == 1 && state[4] == 4 << OPENER_SHIFT);
  round_trip(&scanner, &restored);
  rest = scan_text(&restored, STRING_QQ_QUOTED_CONTENT, " } }", &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, "}") == 0);
  assert(restored.depth == 0);
  assert(token(&restored, STRING_QQ_QUOTED_CONTENT, "}") == END_DELIMITER);
  assert(serialize(&restored, state) == 0);

  // Siblings close their own groups; escaped delimiters do not count.
  deserialize(&scanner, NULL, 0);
  assert(token(&scanner, START_DELIMITER, "(") == START_DELIMITER);
  rest = scan_text(&scanner, STRING_QQ_QUOTED_CONTENT, "a (b) (c) d) e", &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, ") e") == 0);
  rest = scan_text(&scanner, STRING_QQ_QUOTED_CONTENT, ") e", &symbol);
  assert(symbol == END_DELIMITER && scanner.depth == 0);
  assert(token(&scanner, START_DELIMITER, "[") == START_DELIMITER);
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "\\[") == STRING_QQ_QUOTED_CONTENT);
  assert(scanner.depth == 0);
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "]") == END_DELIMITER);

  // An unpaired delimiter ends the string even after a brace.
  assert(token(&scanner, START_DELIMITER, "!") == START_DELIMITER);
  rest = scan_text(&scanner, STRING_QQ_QUOTED_CONTENT, "{ x! }", &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, "! }") == 0);
  assert(scanner.depth == 0);
  assert(serialize(&scanner, state) == SNAPSHOT_HEADER && state[4] == 0);
  int32_t opener;
  memcpy(&opener, state, sizeof(opener));
  assert(opener == '!');
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "!") == END_DELIMITER);

  // An unfinished group stops at the end of input.
  assert(token(&scanner, START_DELIMITER, "<") == START_DELIMITER);
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "a <b") == STRING_QQ_QUOTED_CONTENT);
  assert(scanner.depth == 1);
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "") == -1);
  round_trip(&scanner, &restored);
  assert(restored.start_delimiter_char == '<' && restored.end_delimiter_char == '>');

  // Unpaired delimiters, including Unicode ones, keep the full code point.
  deserialize(&scanner, NULL, 0);
  scanner.start_delimiter_char = 0x1F42A;
  set_end_delimiter(&scanner, scanner.start_delimiter_char);
  assert(serialize(&scanner, state) == SNAPSHOT_HEADER && state[4] == 0);
  round_trip(&scanner, &restored);
  assert(restored.end_delimiter_char == 0x1F42A && !restored.is_delimiter_enclosing);

  // Other operators keep a paired opener and the separator state.
  deserialize(&scanner, NULL, 0);
  assert(token(&scanner, START_DELIMITER_SEARCH_REPLACE, "{") == START_DELIMITER_SEARCH_REPLACE);
  assert(token(&scanner, SEARCH_REPLACE_CONTENT, "} {") == SEPARATOR_DELIMITER_SEARCH_REPLACE);
  round_trip(&scanner, &restored);
  assert(restored.is_separator_delimiter_parsed && restored.depth == 0);
  assert(token(&restored, SEARCH_REPLACE_CONTENT, "}") == END_DELIMITER_SEARCH_REPLACE);
  assert(serialize(&restored, state) == 0);

  // Reject an opener tag outside the table.
  const char bad_tag[] = {1, 0, 0, 0, (PAIRED_OPENER_COUNT + 1) << OPENER_SHIFT};
  deserialize(&restored, bad_tag, sizeof(bad_tag));
  assert(restored.start_delimiter_char == 0 && restored.depth == 0);

  // A deep group keeps its depth across snapshots and takes one token per run.
  enum { DEEP = 100000 };
  char *deep = malloc(DEEP + 4);
  assert(deep);
  memset(deep, '{', DEEP);
  strcpy(deep + DEEP, "$x");
  deserialize(&scanner, NULL, 0);
  assert(token(&scanner, START_DELIMITER, "{") == START_DELIMITER);
  rest = scan_text(&scanner, STRING_QQ_QUOTED_CONTENT, deep, &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, "$x") == 0);
  assert(scanner.depth == DEEP);
  round_trip(&scanner, &restored);
  memset(deep, '}', DEEP + 1);
  deep[DEEP + 1] = '\0';
  rest = scan_text(&restored, STRING_QQ_QUOTED_CONTENT, deep, &symbol);
  assert(symbol == STRING_QQ_QUOTED_CONTENT && strcmp(rest, "}") == 0);
  assert(token(&restored, STRING_QQ_QUOTED_CONTENT, "}") == END_DELIMITER);
  free(deep);

  // The depth does not reduce the heredoc capacity.
  deserialize(&scanner, NULL, 0);
  char name[sizeof(state) - SNAPSHOT_HEADER - HEREDOC_HEADER + 1];
  memset(name, 'X', sizeof(name) - 1);
  name[sizeof(name) - 1] = '\0';
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, name) == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, START_DELIMITER, "{") == START_DELIMITER);
  assert(token(&scanner, STRING_QQ_QUOTED_CONTENT, "{{{") == STRING_QQ_QUOTED_CONTENT);
  assert(serialize(&scanner, state) == sizeof(state));
  round_trip(&scanner, &restored);
  assert(restored.depth == 3);
  assert(token(&restored, START_DELIMITER, "[") == -1);
  assert(restored.depth == 3 && restored.parent_size == 0);
}

static void test_quote_contexts(void) {
  Scanner outer = {0}, inner = {0};
  assert(token(&outer, START_DELIMITER, "(") == START_DELIMITER);
  const char *escaped[] = {"\\))", "\\()", "\\\\)", NULL};
  for (unsigned i = 0; escaped[i]; i++) {
    int symbol;
    const char *rest = scan_text(&outer, STRING_SINGLE_Q_QUOTED_CONTENT, escaped[i], &symbol);
    assert(symbol == STRING_SINGLE_Q_QUOTED_CONTENT && !strcmp(rest, ")"));
  }
  assert(token(&outer, STRING_SINGLE_Q_QUOTED_CONTENT, ")") == END_DELIMITER);

  assert(token(&outer, HEREDOC_START_IDENTIFIER, "EOF") == HEREDOC_START_IDENTIFIER);
  assert(token(&outer, START_DELIMITER, "{") == START_DELIMITER);
  assert(token(&outer, STRING_QQ_QUOTED_CONTENT, "{{") == STRING_QQ_QUOTED_CONTENT);
  assert(token(&outer, START_DELIMITER, "!") == START_DELIMITER);
  assert(token(&outer, START_DELIMITER, "[") == START_DELIMITER);
  round_trip(&outer, &inner);
  assert(inner.parent_size == 2 * SNAPSHOT_HEADER);
  assert(token(&inner, STRING_QQ_QUOTED_CONTENT, "]") == END_DELIMITER);
  round_trip(&inner, &outer);
  assert(token(&outer, STRING_SINGLE_Q_QUOTED_CONTENT, "!") == END_DELIMITER);
  assert(outer.depth == 2 && outer.start_delimiter_char == '{');
  assert(token(&outer, STRING_QQ_QUOTED_CONTENT, "}}") == STRING_QQ_QUOTED_CONTENT);
  assert(token(&outer, STRING_QQ_QUOTED_CONTENT, "}") == END_DELIMITER);
  assert(token(&outer, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  assert(token(&outer, HEREDOC_CONTENT, "\nEOF") == HEREDOC_END_IDENTIFIER);

  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
  assert(serialize(&outer, state) == 0);
  unsigned count = sizeof(state) / SNAPSHOT_HEADER;
  for (unsigned i = 0; i < count; i++) {
    assert(token(&outer, START_DELIMITER, "(") == START_DELIMITER);
  }
  assert(token(&outer, HEREDOC_START_IDENTIFIER, "AB") == -1);
  unsigned size = serialize(&outer, state);
  assert(size == count * SNAPSHOT_HEADER);
  deserialize(&inner, state, size - 1);
  assert(serialize(&inner, state) == 0);
  round_trip(&outer, &inner);
  assert(token(&outer, START_DELIMITER, "!") == START_DELIMITER);
  assert(outer.parent_size == 0);
  assert(token(&outer, STRING_QQ_QUOTED_CONTENT, "!") == END_DELIMITER);
  assert(serialize(&outer, state) == 0);
  for (unsigned i = 0; i < count; i++) {
    assert(token(&inner, STRING_QQ_QUOTED_CONTENT, ")") == END_DELIMITER);
  }
  assert(serialize(&inner, state) == 0);
}

static void test_indented_heredoc_whitespace(void) {
  Scanner scanner = {0}, restored = {0};
  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE], after[sizeof(state)];
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "~A") == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "B") == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  unsigned length = serialize(&scanner, state);

  // False terminators must leave both pending labels and their flags intact.
  assert(token(&scanner, HEREDOC_CONTENT, "\n \fA") == HEREDOC_CONTENT);
  assert(token(&scanner, HEREDOC_CONTENT, "\n\t\vA") == HEREDOC_CONTENT);
  assert(serialize(&scanner, after) == length && memcmp(after, state, length) == 0);
  deserialize(&restored, after, length);
  assert(token(&scanner, HEREDOC_CONTENT, "\n \tA\r\n") == HEREDOC_END_IDENTIFIER);
  assert(token(&restored, HEREDOC_CONTENT, "\n\t A") == HEREDOC_END_IDENTIFIER);
  assert(token(&restored, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  assert(token(&restored, HEREDOC_CONTENT, "\n B") == HEREDOC_CONTENT);
  assert(token(&restored, HEREDOC_CONTENT, "\nB") == HEREDOC_END_IDENTIFIER);
  assert(serialize(&restored, after) == 0);
}

int main(void) {
  Scanner scanner = {0}, restored = {0};
  test_braced_elements(&scanner);
  test_scalar_digits(&scanner);
  test_interpolated_subscripts();
  test_qq_nesting();
  test_quote_contexts();
  test_indented_heredoc_whitespace();
  test_embedded_nul_and_eof();
  test_declarator_keyword(&scanner);
  test_sub_after_expression(&scanner);
  test_before_comma_and_sub(&scanner);
  test_switch_keywords(&scanner);
  assert(token(&scanner, TIME_BEFORE_ARITHMETIC, "time * 2") == TIME_BEFORE_ARITHMETIC);
  assert(token(&scanner, TIME_BEFORE_ARITHMETIC, "time # c\n- $start") == TIME_BEFORE_ARITHMETIC);
  assert(token(&scanner, TIME_BEFORE_ARITHMETIC, "time+1") == TIME_BEFORE_ARITHMETIC);
  assert(token(&scanner, TIME_BEFORE_ARITHMETIC, "time / 2") == TIME_BEFORE_ARITHMETIC);
  assert(token(&scanner, TIME_BEFORE_ARITHMETIC, "time % 2") == TIME_BEFORE_ARITHMETIC);
  const char *const ordinary[] = {
    "time()", "times + 1", "time => 1", "time}", "time->m", "time++", "time--", "time::f", "time // 1", NULL,
  };
  for (unsigned i = 0; ordinary[i]; i++) assert(token(&scanner, TIME_BEFORE_ARITHMETIC, ordinary[i]) == -1);
  assert(token(&scanner, NAMED_UNARY_BEFORE_SIGN, "length +$a") == NAMED_UNARY_BEFORE_SIGN);
  assert(token(&scanner, NAMED_UNARY_BEFORE_SIGN, "abs -1") == NAMED_UNARY_BEFORE_SIGN);
  assert(token(&scanner, NAMED_UNARY_BEFORE_SIGN, "length->m") == -1);
  assert(token(&scanner, NAMED_UNARY_BEFORE_SIGN, "abs($a)") == -1);
  assert(token(&scanner, NAMED_UNARY_BEFORE_SIGN, "length * 2") == -1);
  assert(token(&scanner, LEADING_SEMICOLON, " \n; $_ => 1 }") == LEADING_SEMICOLON);
  assert(token(&scanner, LEADING_SEMICOLON, " $_ => 1 }") == -1);
  assert(token(&scanner, SUB_AFTER_EXPRESSION, ";") == -1);
  char state[TREE_SITTER_SERIALIZATION_BUFFER_SIZE];
  assert(token(&scanner, START_DELIMITER_SEARCH_REPLACE, "/") == START_DELIMITER_SEARCH_REPLACE);
  unsigned length = serialize(&scanner, state);
  assert(token(&scanner, SEARCH_REPLACE_CONTENT, "/") == SEPARATOR_DELIMITER_SEARCH_REPLACE);
  deserialize(&scanner, state, length);
  assert(token(&scanner, SEARCH_REPLACE_CONTENT, "/") == SEPARATOR_DELIMITER_SEARCH_REPLACE);
  length = serialize(&scanner, state);
  deserialize(&restored, state, length);
  assert(token(&restored, SEARCH_REPLACE_CONTENT, "/") == END_DELIMITER_SEARCH_REPLACE);
  assert(serialize(&restored, state) == 0);

  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "~'A'") == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "~ ") == -1);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "~'unclosed") == -1);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "B") == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  length = serialize(&scanner, state);
  deserialize(&restored, state, length);
  char replay[sizeof(state)];
  assert(serialize(&restored, replay) == length);
  assert(memcmp(replay, state, length) == 0);
  assert(token(&restored, HEREDOC_CONTENT, "$x") == HEREDOC_CONTENT);
  assert(token(&restored, HEREDOC_CONTENT, "\n A") == HEREDOC_END_IDENTIFIER);
  assert(token(&restored, IMAGINARY_HEREDOC_START, "\n") == IMAGINARY_HEREDOC_START);
  assert(token(&restored, HEREDOC_CONTENT, "$x") == -1);
  Input line = input("some text $x", strlen("some text $x"));
  const bool content[EXTERNAL_TOKEN_COUNT] = {[HEREDOC_CONTENT] = true};
  assert(scan(&restored, &line.lexer, content));
  assert(line.lexer.lookahead == '$');
  assert(token(&restored, HEREDOC_CONTENT, "\n B") == HEREDOC_CONTENT);
  assert(token(&restored, HEREDOC_CONTENT, "\nB") == HEREDOC_END_IDENTIFIER);

  deserialize(&scanner, NULL, 0);
  assert(serialize(&scanner, state) == 0);
  char name[sizeof(state) - SNAPSHOT_HEADER - HEREDOC_HEADER + 2];
  memset(name, 'X', sizeof(name));
  name[sizeof(name) - 1] = '\0';
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, name) == -1);
  assert(serialize(&scanner, state) == 0);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, name + 1) == HEREDOC_START_IDENTIFIER);
  assert(token(&scanner, HEREDOC_START_IDENTIFIER, "B") == -1);
  length = serialize(&scanner, state);
  assert(length == sizeof(state));
  deserialize(&restored, state, length);
  name[0] = '\n';
  assert(token(&restored, IMAGINARY_HEREDOC_START, name) == IMAGINARY_HEREDOC_START);
  assert(token(&restored, HEREDOC_CONTENT, name) == HEREDOC_END_IDENTIFIER);
  assert(serialize(&restored, state) == 0);

  // Autoquoted words: a word before `=>` or alone in a subscript is a string.
  deserialize(&scanner, NULL, 0);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo => 1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, " -foo=>1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-Foo::Bar =>") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-and =>") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo\n=> 1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo # c\n=> 1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-x => 1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-x\n=> 1") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-x # c\n=> 1") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-f $file") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo($x)") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo }") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-1 =>") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "- foo =>") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo: =>") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo == 1") == -1);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-foo}") == DASH_BAREWORD_IN_SUBSCRIPT);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, " -x }") == DASH_BAREWORD_IN_SUBSCRIPT);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-foo\n}") == DASH_BAREWORD_IN_SUBSCRIPT);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-foo # c\n}") == DASH_BAREWORD_IN_SUBSCRIPT);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-x\n}") == -1);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-e $f}") == -1);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-foo =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "for => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foreach # key\n => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foreach::test() => 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foreach my $x (@a)") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foreachx => 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "y => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "my => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "y=a=b=") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "my_var => 1") == -1);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "y}") == KEYWORD_IN_SUBSCRIPT);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, " __DATA__ }") == KEYWORD_IN_SUBSCRIPT);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "q{foo}") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, " not=>1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and\n=> 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "not # c\n=> 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and $x") == -1);
  // sub, state and require are keys only before `=>` or a closing brace.
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "state => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "require => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "sub }") == KEYWORD_IN_SUBSCRIPT);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "sub { 1 }}") == -1);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "state $x}") == -1);
  assert(token(&scanner, KEYWORD_IN_SUBSCRIPT, "require, 1}") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub { 1 } => 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "subs => 1") == -1);
  // An empty element after the fat comma does not change the key.
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub => , 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub=>,1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "state =>\n=> 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "require => # c\n, 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub =>") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub => )") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "sub => =~ 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and => , 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "my => => 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and, 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "not, 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "not($x)") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "android =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "nothing =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foo =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and::x =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "-and =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and }") == -1);
  // The search for the ending is bounded: `y #a#b#` is a transliteration.
  static char gap[2 * SIGNATURE_LOOKAHEAD] = "y #";
  memset(gap + 3, 'c', sizeof(gap) - 4);
  int bounded = 0;
  const char *rest_gap = scan_text(&scanner, KEYWORD_BEFORE_COMMA, gap, &bounded);
  assert(bounded == -1 && (size_t)(rest_gap - gap) <= strlen("y") + SIGNATURE_LOOKAHEAD);
  memcpy(gap + SIGNATURE_LOOKAHEAD / 2, "\n=> 1", 6);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, gap) == KEYWORD_BEFORE_COMMA);
  // The scanner stops at the fat comma, before any comment or value.
  const char *rest_value = scan_text(&scanner, KEYWORD_BEFORE_COMMA, "sub => # c\n, 1", &bounded);
  assert(bounded == KEYWORD_BEFORE_COMMA && strcmp(rest_value, "> # c\n, 1") == 0);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo") == -1);
  assert(token(&scanner, DASH_BAREWORD_BEFORE_COMMA, "-foo =") == -1);
  assert(token(&scanner, DASH_BAREWORD_IN_SUBSCRIPT, "-foo") == -1);
  assert(serialize(&scanner, state) == 0);

  // A pending heredoc body starts at the next newline, so a lookahead must
  // stop there instead of reading body text as the end of a key.
  const char pending[] = {0, 0, 0, 0, 0, 5, 0, 0, 'A', 1};
  deserialize(&restored, pending, sizeof(pending));
  assert(restored.pending_size == 5);
  assert(token(&restored, DASH_BAREWORD_BEFORE_COMMA, "-foo =>1") == DASH_BAREWORD_BEFORE_COMMA);
  assert(token(&restored, DASH_BAREWORD_BEFORE_COMMA, "-foo\n=> 1") == -1);
  assert(token(&restored, KEYWORD_BEFORE_COMMA, "and\n=> 1") == -1);
  assert(token(&restored, KEYWORD_BEFORE_COMMA, "sub => , 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&restored, KEYWORD_BEFORE_COMMA, "sub =>\n, 1") == KEYWORD_BEFORE_COMMA);
  assert(token(&restored, DASH_BAREWORD_IN_SUBSCRIPT, "-foo\n}") == -1);
  assert(token(&restored, DECLARATOR_KEYWORD, "method foo {") == DECLARATOR_KEYWORD);
  assert(token(&restored, DECLARATOR_KEYWORD, "method foo\n{") == -1);
  assert(token(&restored, DECLARATOR_KEYWORD, "method foo('\\\n') {") == -1);
  assert(switch_word(&restored, "when (1) {") == WHEN_KEYWORD);
  assert(switch_word(&restored, "when\n(1) {") == -1);
  assert(switch_word(&restored, "given # c\n($x) {") == -1);
  assert(switch_word(&restored, "default {") == DEFAULT_KEYWORD);
  assert(switch_word(&restored, "default\n{") == -1);
  assert(token(&restored, TIME_BEFORE_ARITHMETIC, "time\n+ 1") == -1);
  assert(token(&restored, NAMED_UNARY_BEFORE_SIGN, "length\n+ 1") == -1);
  // The parser never asks for the declarator alone: at the start of a
  // statement the heredoc body is valid too. It starts at the newline, after
  // any blanks, and code before it on the same line is scanned as usual.
  const bool statement[EXTERNAL_TOKEN_COUNT] = {[DECLARATOR_KEYWORD] = true, [IMAGINARY_HEREDOC_START] = true};
  Input same_line = input(" method foo {", 13);
  assert(scan(&restored, &same_line.lexer, statement) && same_line.lexer.result_symbol == DECLARATOR_KEYWORD);
  Input next_line = input(" method foo\n{", 13);
  assert(!scan(&restored, &next_line.lexer, statement));
  Input split = input(" method foo(\n$x) {", 18);
  assert(!scan(&restored, &split.lexer, statement));
  assert(token(&restored, IMAGINARY_HEREDOC_START, " \tx\n") == -1);
  assert(token(&restored, IMAGINARY_HEREDOC_START, " \t\r\n") == IMAGINARY_HEREDOC_START);

  // Check the multi-byte path independently of the locale's iswalnum rules.
  const char snapshot[] = {0, 0, 0, 0, 2, 5, 0, 0, '\xC4', 1};
  deserialize(&restored, snapshot, sizeof(snapshot));
  assert(token(&restored, HEREDOC_CONTENT, "\nD") == HEREDOC_CONTENT);
  assert(token(&restored, HEREDOC_CONTENT, "\n\xC3\x84") == HEREDOC_END_IDENTIFIER);

  // POD termination requires a command boundary after `=cut`.
  int symbol = 0;
  const char *rest_pod = scan_text(&scanner, POD_CONTENT, "\n=cutlery\nstill pod\n=cut\nmy $x = 1;\n", &symbol);
  assert(symbol == POD_CONTENT && strcmp(rest_pod, "\nmy $x = 1;\n") == 0);
  rest_pod = scan_text(&scanner, POD_CONTENT, "\n=cut_foo\n1;", &symbol);
  assert(symbol == POD_CONTENT && strcmp(rest_pod, "\n1;") == 0);
  assert(tree_sitter_perl_external_scanner_serialize(NULL, state) == 0);
  tree_sitter_perl_external_scanner_deserialize(NULL, state, 0);
  assert(!tree_sitter_perl_external_scanner_scan(NULL, NULL, NULL));
}

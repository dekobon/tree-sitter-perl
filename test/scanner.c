// cc -std=c11 -Isrc test/scanner.c -o test-scanner && ./test-scanner
#include <assert.h>
#include "../src/scanner.c"

typedef struct {
  TSLexer lexer;
  const unsigned char *current;
  const unsigned char *next;
  const unsigned char *end;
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

static void mark(TSLexer *lexer) { (void)lexer; }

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
  test_qq_nesting();
  test_quote_contexts();
  test_indented_heredoc_whitespace();
  test_embedded_nul_and_eof();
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
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and, 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "not, 1") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "not($x)") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "android =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "nothing =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "foo =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and::x =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "-and =>") == -1);
  assert(token(&scanner, KEYWORD_BEFORE_COMMA, "and }") == -1);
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
  assert(token(&restored, DASH_BAREWORD_IN_SUBSCRIPT, "-foo\n}") == -1);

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

#include <tree_sitter/parser.h>

#include <stdlib.h>
#include <string.h>
#include <wctype.h>

enum TokenType {
  SCALAR_VARIABLE_EXTERNAL,
  BRACED_ELEMENT_NAME,
  START_DELIMITER,
  END_DELIMITER,
  STRING_CONTENT,
  STRING_SINGLE_QUOTED_CONTENT,
  STRING_SINGLE_Q_QUOTED_CONTENT,
  STRING_QQ_QUOTED_CONTENT,
  STRING_DOUBLE_QUOTED_CONTENT,
  START_DELIMITER_QW,
  ELEMENT_IN_QW,
  END_DELIMITER_QW,
  START_DELIMITER_REGEX,
  START_DELIMITER_SLASH,
  REGEX_PATTERN,
  END_DELIMITER_REGEX,
  START_DELIMITER_SEARCH_REPLACE,
  SEARCH_REPLACE_CONTENT,
  SEPARATOR_DELIMITER_SEARCH_REPLACE,
  END_DELIMITER_SEARCH_REPLACE,
  START_DELIMITER_TRANSLITERATION,
  TRANSLITERATION_CONTENT,
  SEPARATOR_DELIMITER_TRANSLITERATION,
  END_DELIMITER_TRANSLITERATION,
  IMAGINARY_HEREDOC_START,
  HEREDOC_START_IDENTIFIER,
  HEREDOC_CONTENT,
  HEREDOC_END_IDENTIFIER,
  POD_CONTENT,
  DATA_NOT_FOR_COMPILER,
  AUTOMATIC_SEMICOLON,
  KEYWORD_BEFORE_COMMA,
  KEYWORD_IN_SUBSCRIPT,
  DASH_BAREWORD_BEFORE_COMMA,
  DASH_BAREWORD_IN_SUBSCRIPT,
  QQ_DELIMITER_VARIABLE,
  TRAILING_DOT_FLOAT,
  INTERPOLATED_INDEX,
  INTERPOLATED_KEY,
  EXTERNAL_TOKEN_COUNT,
};

// Reserve five snapshot bytes for the delimiter and scanner flags.
// Each pending heredoc is one record: two length bytes, flags, then the name.
enum { SNAPSHOT_HEADER = 5, HEREDOC_HEADER = 3, INTERPOLATE = 1, INDENT = 2 };

// The low two bits of the flags byte record the separator and heredoc body.
// The high bit indicates another saved delimiter before the heredoc records.
// The remaining bits hold 1 + the index of a paired opener in PAIRED_OPENERS,
// or zero for unpaired delimiters. The four data bytes store the nesting depth
// for paired delimiters and the full code point for unpaired delimiters.
enum { SEPARATOR_PARSED = 1, IN_HEREDOC_BODY = 2, OPENER_SHIFT = 2, HAS_PARENT = 128 };
static const int32_t PAIRED_OPENERS[] = {'(', '<', '[', '{'};
enum { PAIRED_OPENER_COUNT = sizeof(PAIRED_OPENERS) / sizeof(PAIRED_OPENERS[0]) };

typedef struct {
  int32_t start_delimiter_char;
  int32_t end_delimiter_char;
  // Unclosed paired openers inside the current qq string: qq{a {b
  uint32_t depth;
  bool is_separator_delimiter_parsed;
  bool is_delimiter_enclosing;
  bool in_heredoc_body;
  unsigned pending_size;
  // Saved quote contexts grow from the other end of the heredoc buffer.
  unsigned parent_size;
  uint8_t pending[TREE_SITTER_SERIALIZATION_BUFFER_SIZE - SNAPSHOT_HEADER];
} Scanner;

static void advance(TSLexer *lexer) {
  lexer->advance(lexer, false);
}

static void skip(TSLexer *lexer) {
  lexer->advance(lexer, true);
}

// runs over spaces like a champ
static void run_over_spaces(TSLexer *lexer) {
  while (iswspace(lexer->lookahead))
    skip(lexer);
}

// runs with the spaces using advance
static void run_with_spaces(TSLexer *lexer) {
  while (iswspace(lexer->lookahead))
    advance(lexer);
}

// Perl allows comments between the parts of s{...}{...} and tr{...}{...},
// but a `#` right after the closing bracket starts a new delimiter.
static void run_over_spaces_and_comments(TSLexer *lexer) {
  if (!iswspace(lexer->lookahead))
    return;
  run_over_spaces(lexer);
  while (lexer->lookahead == '#') {
    while (!lexer->eof(lexer) && lexer->lookahead != '\n')
      skip(lexer);
    run_over_spaces(lexer);
  }
}

static bool is_identifier(TSLexer *lexer) {
  return (iswalnum(lexer->lookahead) || lexer->lookahead == '_');
}

static int32_t get_end_delimiter(Scanner *scanner) {
  return scanner->end_delimiter_char;
}

static bool handle_interpolation(Scanner *scanner, TSLexer *lexer, enum TokenType surrounding_token) {
  if (lexer->lookahead == '$') {
    // allow $ to be last character in a regex
    if (surrounding_token == SEARCH_REPLACE_CONTENT || surrounding_token == REGEX_PATTERN) {
      advance(lexer);
      run_with_spaces(lexer);
      if (lexer->lookahead == get_end_delimiter(scanner)) {
        lexer->result_symbol = surrounding_token;
        lexer->mark_end(lexer);
        return true;
      }
    }
    return false;
  }

  return false;
}

static bool handle_escape_sequence(TSLexer *lexer, enum TokenType surrounding_token) {
  // escape sequences, only basic support as of now
  if (lexer->lookahead == '\\') {
    advance(lexer);
    // also, self end delimiter will be treated as string
    if (
        lexer->lookahead == 't' || lexer->lookahead == 'n' || lexer->lookahead == 'r' || lexer->lookahead == 'f' || lexer->lookahead == 'b' || lexer->lookahead == 'a' || lexer->lookahead == 'e') {
      // advance(lexer);
      lexer->mark_end(lexer);
      return false;
    } else {
      lexer->result_symbol = surrounding_token;
      advance(lexer);
      lexer->mark_end(lexer);
      return true;
    }
    return false;
  }
  return false;
}

static bool scan_nested_delimiters(Scanner *scanner, TSLexer *lexer, enum TokenType token_type) {
  // callers have already consumed the opening delimiter
  size_t depth = 1;
  while (!lexer->eof(lexer)) {
    if (lexer->lookahead == get_end_delimiter(scanner)) {
      advance(lexer);
      if (--depth == 0) {
        lexer->result_symbol = token_type;
        lexer->mark_end(lexer);
        return true;
      }
    } else if (lexer->lookahead == scanner->start_delimiter_char) {
      advance(lexer);
      depth++;
    } else if (lexer->lookahead == '\\') {
      advance(lexer);
      if (!lexer->eof(lexer)) {
        advance(lexer);
      }
    } else {
      advance(lexer);
    }
  }
  lexer->mark_end(lexer);
  return false;
}

static void set_end_delimiter(Scanner *scanner, int32_t start_delimiter);

static void save_delimiter(const Scanner *scanner, uint8_t *header) {
  unsigned tag = 0;
  while (tag < PAIRED_OPENER_COUNT && PAIRED_OPENERS[tag] != scanner->start_delimiter_char) tag++;
  tag = tag < PAIRED_OPENER_COUNT ? tag + 1 : 0;
  if (tag) {
    memcpy(header, &scanner->depth, sizeof(uint32_t));
  } else {
    memcpy(header, &scanner->start_delimiter_char, sizeof(int32_t));
  }
  header[4] = (scanner->is_separator_delimiter_parsed ? SEPARATOR_PARSED : 0) |
              (scanner->parent_size ? HAS_PARENT : 0) | (tag << OPENER_SHIFT);
}

static unsigned opener_tag(const uint8_t *header) {
  return (header[4] & ~HAS_PARENT) >> OPENER_SHIFT;
}

static void restore_delimiter(Scanner *scanner, const uint8_t *header) {
  unsigned tag = opener_tag(header);
  if (tag) {
    scanner->start_delimiter_char = PAIRED_OPENERS[tag - 1];
    memcpy(&scanner->depth, header, sizeof(uint32_t));
  } else {
    memcpy(&scanner->start_delimiter_char, header, sizeof(int32_t));
    scanner->depth = 0;
  }
  set_end_delimiter(scanner, scanner->start_delimiter_char);
  scanner->is_separator_delimiter_parsed = header[4] & SEPARATOR_PARSED;
}

static void clear_delimiter(Scanner *scanner) {
  if (scanner->parent_size) {
    restore_delimiter(scanner, scanner->pending + sizeof(scanner->pending) - scanner->parent_size);
    scanner->parent_size -= SNAPSHOT_HEADER;
    return;
  }
  scanner->start_delimiter_char = 0;
  scanner->end_delimiter_char = 0;
  scanner->depth = 0;
  scanner->is_separator_delimiter_parsed = false;
  scanner->is_delimiter_enclosing = false;
}

static bool parse_delimited_and_interpolated_content(Scanner *scanner, TSLexer *lexer, enum TokenType token_type, enum TokenType ending_delimiter, bool can_escape, bool can_interpolate) {
  const int32_t end = get_end_delimiter(scanner);
  if (!end) return false;
  if (lexer->lookahead == end) {
    lexer->result_symbol = ending_delimiter;
    clear_delimiter(scanner);
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  } else {
    // oh boy! the interpolation
    if (can_interpolate && lexer->lookahead == '$') {
      return handle_interpolation(scanner, lexer, token_type);
    }
    // escape sequences, only basic support as of now
    if (can_escape && lexer->lookahead == '\\') {
      return handle_escape_sequence(lexer, token_type);
    }

    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }

    // handling nested delimiters qq { hello { from { the}}};
    if (lexer->lookahead == scanner->start_delimiter_char) {
      lexer->result_symbol = token_type;
      advance(lexer);
      return scan_nested_delimiters(scanner, lexer, token_type);
    }

    lexer->result_symbol = token_type;
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  }

  // shouldn't reach here
  return false;
}

// qq{a {$x} b} interpolates $x, so a nested group cannot be one token like in
// q{}. Count the unclosed openers in the scanner state instead, and keep runs
// of text and delimiters together until the next possible token boundary.
static bool scan_qq_content(Scanner *scanner, TSLexer *lexer) {
  if (lexer->eof(lexer)) return false;
  const int32_t end = scanner->end_delimiter_char;
  if (lexer->lookahead == end && !scanner->depth) {
    lexer->result_symbol = END_DELIMITER;
    clear_delimiter(scanner);
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  }
  if (lexer->lookahead == '$') return false;
  if (lexer->lookahead == '\\') return handle_escape_sequence(lexer, STRING_QQ_QUOTED_CONTENT);

  lexer->result_symbol = STRING_QQ_QUOTED_CONTENT;
  do {
    // An unpaired delimiter is its own closer and always ends the string.
    if (lexer->lookahead == end) {
      if (!scanner->depth) break;
      scanner->depth--;
    } else if (lexer->lookahead == scanner->start_delimiter_char) {
      scanner->depth++;
    }
    advance(lexer);
  } while (!lexer->eof(lexer) && lexer->lookahead != '$' && lexer->lookahead != '\\');
  lexer->mark_end(lexer);
  return true;
}

static void set_end_delimiter(Scanner *scanner, int32_t start_delimiter) {
  // round, angle, square, curly
  scanner->is_delimiter_enclosing = true;
  if (start_delimiter == '(') {
    scanner->end_delimiter_char = ')';
  } else if (start_delimiter == '<') {
    scanner->end_delimiter_char = '>';
  } else if (start_delimiter == '[') {
    scanner->end_delimiter_char = ']';
  } else if (start_delimiter == '{') {
    scanner->end_delimiter_char = '}';
  } else {
    scanner->is_delimiter_enclosing = false;
    scanner->end_delimiter_char = start_delimiter;
  }
}

static bool process_separator_delimiter(Scanner *scanner, TSLexer *lexer, enum TokenType separator_token, enum TokenType end_token) {
  if (scanner->is_separator_delimiter_parsed) {
    lexer->result_symbol = end_token;
    clear_delimiter(scanner);
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  } else {
    lexer->result_symbol = separator_token;
    advance(lexer);
    lexer->mark_end(lexer);

    // if delimiter is {}, (), <>, []
    if (scanner->is_delimiter_enclosing) {
      run_over_spaces_and_comments(lexer);

      if (lexer->lookahead == scanner->start_delimiter_char) {
        lexer->result_symbol = separator_token;
        advance(lexer);
        lexer->mark_end(lexer);

        scanner->is_separator_delimiter_parsed = true;

        return true;
      }

      return false;
    } else {
      scanner->is_separator_delimiter_parsed = true;

      return true;
    }

    return false;
  }
}

// Give a token type, parses the start delimiter,
// and keeps track of it in memory.
static bool parse_start_delimiter(Scanner *scanner, TSLexer *lexer, enum TokenType token_type) {
  run_over_spaces(lexer);

  // Zero marks an unset delimiter, so a NUL byte cannot open a quote either.
  if (!lexer->lookahead) return false;
  // A subscript in an interpolation can itself contain a quote, as in
  // qq{ ${h{q{key}}} }. Resume the outer delimiter when that quote ends.
  if (scanner->start_delimiter_char) {
    unsigned free_bytes = sizeof(scanner->pending) - scanner->parent_size - scanner->pending_size;
    if (free_bytes >= SNAPSHOT_HEADER) {
      save_delimiter(scanner, scanner->pending + sizeof(scanner->pending) - scanner->parent_size - SNAPSHOT_HEADER);
      scanner->parent_size += SNAPSHOT_HEADER;
    } else if (scanner->parent_size) {
      // Recovery can abandon incomplete substitutions without an end token.
      // At the snapshot limit, restart at this quote so later statements can
      // still parse. Never discard pending heredocs to make space.
      scanner->parent_size = 0;
    } else {
      return false;
    }
  }

  scanner->start_delimiter_char = lexer->lookahead;
  set_end_delimiter(scanner, scanner->start_delimiter_char);
  scanner->depth = 0;

  // for substitute and tr/y usecase
  scanner->is_separator_delimiter_parsed = false;

  lexer->result_symbol = token_type;
  advance(lexer);
  lexer->mark_end(lexer);

  return true;
}

// A variable-length encoding keeps ASCII names compact without discarding
// the high bytes of non-ASCII identifiers.
static unsigned encode_char(uint32_t c, uint8_t bytes[5]) {
  unsigned n = 0;
  while (c >= 128) {
    bytes[n++] = (c & 127) | 128;
    c >>= 7;
  }
  bytes[n++] = c;
  return n;
}

static bool advance_word(Scanner *scanner, TSLexer *lexer) {
  unsigned available = sizeof(scanner->pending) - scanner->pending_size - scanner->parent_size;
  if (available <= HEREDOC_HEADER) return false;
  uint8_t *record = scanner->pending + scanner->pending_size;
  unsigned size = HEREDOC_HEADER;
  bool has_space_before = false;
  bool allows_interpolation = true;
  bool allows_indent = lexer->lookahead == '~';
  if (allows_indent) advance(lexer);

  // <<\EOF, <<~\EOF
  if (lexer->lookahead == '\\') {
    allows_interpolation = false;
    advance(lexer);
  }

  // run over the spaces
  if (iswspace(lexer->lookahead)) {
    run_over_spaces(lexer);
    has_space_before = true;
  }

  int32_t quote = 0;
  if (
    lexer->lookahead == '\''
    || lexer->lookahead == '"'
    || lexer->lookahead == '`'
  ) {
    allows_interpolation = (lexer->lookahead == '\'') ? false : true;
    quote = lexer->lookahead;
    advance(lexer);
  }
  else if (has_space_before) {
    return false;
  }

  // Perl keeps a NUL byte inside a quoted label, as in <<"A\0B".
  while (
    (is_identifier(lexer) || (quote && !lexer->lookahead && !lexer->eof(lexer)))
    && !(quote ? lexer->lookahead == quote : iswspace(lexer->lookahead))
  ) {
    uint8_t bytes[5];
    unsigned n = encode_char(lexer->lookahead, bytes);
    if (n > available - size) return false;
    memcpy(record + size, bytes, n);
    size += n;
    advance(lexer);
  }

  if (size == HEREDOC_HEADER) return false;
  if (quote) {
    if (lexer->lookahead != quote) return false;
    advance(lexer);
  }

  // Publish only complete records that fit in a scanner snapshot.
  record[0] = size & 255;
  record[1] = size >> 8;
  record[2] = (allows_indent ? INDENT : 0) | (allows_interpolation ? INTERPOLATE : 0);
  scanner->pending_size += size;
  return true;
}

static unsigned record_size(const uint8_t *record) {
  return record[0] | (record[1] << 8);
}

static bool exit_if_heredoc_end_delimiter(Scanner *scanner, TSLexer *lexer) {
  unsigned size = record_size(scanner->pending);
  unsigned offset = HEREDOC_HEADER;
  lexer->result_symbol = HEREDOC_CONTENT;
  while (offset < size && !lexer->eof(lexer) && !iswspace(lexer->lookahead)) {
    uint8_t bytes[5];
    unsigned n = encode_char(lexer->lookahead, bytes);
    if (n > size - offset || memcmp(scanner->pending + offset, bytes, n)) {
      advance(lexer);
      return true;
    }
    offset += n;
    advance(lexer);
  }
  if (offset == size) {
    // The label must occupy the rest of the line, including when it contains NUL.
    lexer->mark_end(lexer);
    if (!lexer->eof(lexer)) {
      if (lexer->lookahead == '\r') advance(lexer);
      if (lexer->lookahead != '\n') return true;
    }
    lexer->result_symbol = HEREDOC_END_IDENTIFIER;
    scanner->in_heredoc_body = false;
    scanner->pending_size -= size;
    memmove(scanner->pending, scanner->pending + size, scanner->pending_size);
  }
  return true;
}

static bool is_ascii_digit(int32_t c) {
  return c >= '0' && c <= '9';
}

static bool isSpecialVariableIdentifier(TSLexer *lexer) {
  if (
    is_ascii_digit(lexer->lookahead)
    // || lexer->lookahead == 'a' // ab
    // || lexer->lookahead == 'b'
    || lexer->lookahead == '!'
    || lexer->lookahead == '_'
    || lexer->lookahead == '"'
    // || lexer->lookahead == '#' // no longer supported as part of perl 5.30
    || lexer->lookahead == '$'
    || lexer->lookahead == '%'
    || lexer->lookahead == '&'
    || lexer->lookahead == '\''
    || lexer->lookahead == '('
    || lexer->lookahead == ')'
    // || lexer->lookahead == '*' // no longer supported as part of perl 5.30
    || lexer->lookahead == '+'
    || lexer->lookahead == '-'
    || lexer->lookahead == '.'
    || lexer->lookahead == '/'
    || lexer->lookahead == ':'
    || lexer->lookahead == ';'
    || lexer->lookahead == '<'
    || lexer->lookahead == '='
    || lexer->lookahead == '>'
    || lexer->lookahead == '?'
    || lexer->lookahead == '@'
    || lexer->lookahead == ']'
    || lexer->lookahead == '['
    || lexer->lookahead == '\\'
    || lexer->lookahead == '`'
    || lexer->lookahead == '|'
    || lexer->lookahead == '~'
  ) {
    return true;
  }
  return false;
}

static bool is_file_test_letter(int32_t c) {
  return c > 0 && c < 128 && strchr("rwxoRWXOezsfdlpSbctugkTBMAC", c);
}

static bool is_autoquoted_keyword(const char *word, size_t len) {
  switch (len) {
    case 1:
      return word[0] == 'm' || word[0] == 'q' || word[0] == 's' || word[0] == 'y';
    case 2:
      return memcmp(word, "my", 2) == 0 || memcmp(word, "qq", 2) == 0 ||
             memcmp(word, "qr", 2) == 0 || memcmp(word, "qw", 2) == 0 ||
             memcmp(word, "qx", 2) == 0 || memcmp(word, "tr", 2) == 0;
    case 3:
      return memcmp(word, "and", 3) == 0 || memcmp(word, "for", 3) == 0 ||
             memcmp(word, "not", 3) == 0 || memcmp(word, "our", 3) == 0;
    case 4:
      return memcmp(word, "goto", 4) == 0;
    case 5:
      return memcmp(word, "bless", 5) == 0 || memcmp(word, "local", 5) == 0;
    case 7:
      return memcmp(word, "__END__", 7) == 0 || memcmp(word, "foreach", 7) == 0;
    case 8:
      return memcmp(word, "__DATA__", 8) == 0;
    default:
      return false;
  }
}

// Perl quotes a word before `=>` and a word alone in a hash subscript, and
// keeps a leading dash: `and => 1`, `-foo => 1`, `$h{-foo}`. The grammar
// cannot tell these from the operators `and`, `not` and `-X`, so look ahead
// for the two endings and leave everything else (`-f $file`, `-shift`,
// `not $x`) to the ordinary rules.
//
// A single file test letter such as `-x` is quoted only when the ending is on
// the same line; after a newline or a comment Perl reads a file test.
static bool scan_autoquoted_word(const Scanner *scanner, TSLexer *lexer, const bool *valid_symbols) {
  const bool before_comma = valid_symbols[DASH_BAREWORD_BEFORE_COMMA];
  const bool in_subscript = valid_symbols[DASH_BAREWORD_IN_SUBSCRIPT];
  const bool pending = scanner->pending_size != 0;
  const bool dash = lexer->lookahead == '-';
  if (dash) {
    if (!before_comma && !in_subscript) return false;
    advance(lexer);
  }
  const int32_t first = lexer->lookahead;
  bool file_test = false;
  if (dash) {
    if (!(first >= 'a' && first <= 'z') && !(first >= 'A' && first <= 'Z') && first != '_') return false;
    advance(lexer);
    file_test = is_file_test_letter(first) && !is_identifier(lexer) && lexer->lookahead != ':';
    for (;;) {
      while (is_identifier(lexer)) advance(lexer);
      if (lexer->lookahead != ':') break;
      advance(lexer);
      if (lexer->lookahead != ':') return false;
      advance(lexer);
      if (!is_identifier(lexer)) return false;
    }
  } else {
    if (!valid_symbols[KEYWORD_BEFORE_COMMA] && !valid_symbols[KEYWORD_IN_SUBSCRIPT]) return false;
    char word[16];
    size_t len = 0;
    while (is_identifier(lexer)) {
      if (len >= sizeof(word) || lexer->lookahead <= 0 || lexer->lookahead >= 128) return false;
      word[len++] = (char)lexer->lookahead;
      advance(lexer);
    }
    if (!is_autoquoted_keyword(word, len)) return false;
  }
  lexer->mark_end(lexer);

  for (;;) {
    const int32_t c = lexer->lookahead;
    if (c == ' ' || c == '\t') {
      advance(lexer);
    } else if (file_test || lexer->eof(lexer)) {
      break;
    } else if (c == '#') {
      while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
    } else if (iswspace(c) && !(pending && c == '\n')) {
      advance(lexer);
    } else {
      break;
    }
  }

  if (lexer->lookahead == '}') {
    if (dash) {
      if (!in_subscript) return false;
      lexer->result_symbol = DASH_BAREWORD_IN_SUBSCRIPT;
      return true;
    }
    if (!valid_symbols[KEYWORD_IN_SUBSCRIPT]) return false;
    lexer->result_symbol = KEYWORD_IN_SUBSCRIPT;
    return true;
  }
  if (lexer->lookahead != '=') return false;
  advance(lexer);
  if (lexer->lookahead != '>') return false;
  if (dash) {
    if (!before_comma) return false;
    lexer->result_symbol = DASH_BAREWORD_BEFORE_COMMA;
  } else {
    if (!valid_symbols[KEYWORD_BEFORE_COMMA]) return false;
    lexer->result_symbol = KEYWORD_BEFORE_COMMA;
  }
  return true;
}

// Only claim the name in ${name[index]} or ${name{key}} after seeing a
// subscript. In ${name()} and ${name->method()} the grammar needs the name
// as an ordinary identifier to parse the expression inside the braces.
static bool scan_braced_element_name(TSLexer *lexer) {
  if (lexer->lookahead == ':') {
    advance(lexer);
    if (lexer->lookahead != ':') return false;
    advance(lexer);
  }
  for (;;) {
    if (!iswalpha(lexer->lookahead) && lexer->lookahead != '_') return false;
    do advance(lexer); while (is_identifier(lexer));
    if (lexer->lookahead == ':') {
      advance(lexer);
      if (lexer->lookahead != ':') return false;
    } else if (lexer->lookahead != '\'') {
      break;
    }
    advance(lexer);
  }
  lexer->mark_end(lexer);
  if (lexer->lookahead == '-') {
    advance(lexer);
    if (lexer->lookahead != '>') return false;
    advance(lexer);
  }
  if (lexer->lookahead != '[' && lexer->lookahead != '{') return false;
  lexer->result_symbol = BRACED_ELEMENT_NAME;
  return true;
}

static bool scan_trailing_dot_float(TSLexer *lexer) {
  do {
    if (!is_ascii_digit(lexer->lookahead)) return false;
    do advance(lexer); while (is_ascii_digit(lexer->lookahead));
    if (lexer->lookahead != '_') break;
    advance(lexer);
  } while (true);
  if (lexer->lookahead != '.') return false;
  advance(lexer);
  // Leave ranges, fractional digits and exponents to the generated lexer.
  const int32_t c = lexer->lookahead;
  if (c == '.' || is_ascii_digit(c) || c == 'e' || c == 'E') return false;
  lexer->result_symbol = TRAILING_DOT_FLOAT;
  return true;
}

static inline bool scan(Scanner *scanner, TSLexer *lexer, const bool *valid_symbols) {
  // on ERROR, external scanner is called with all valid_symbols to be true.
  // so for our usecase we need this logic.
  // ref - https://github.com/tree-sitter/tree-sitter/issues/1128
  if (
      valid_symbols[SCALAR_VARIABLE_EXTERNAL]
      && valid_symbols[START_DELIMITER]
      && valid_symbols[END_DELIMITER]
      && valid_symbols[STRING_CONTENT]
      && valid_symbols[STRING_SINGLE_QUOTED_CONTENT]
      && valid_symbols[STRING_SINGLE_Q_QUOTED_CONTENT]
      && valid_symbols[STRING_QQ_QUOTED_CONTENT]
      && valid_symbols[STRING_DOUBLE_QUOTED_CONTENT] && valid_symbols[START_DELIMITER_QW] && valid_symbols[END_DELIMITER_QW] && valid_symbols[START_DELIMITER_REGEX] && valid_symbols[REGEX_PATTERN] && valid_symbols[END_DELIMITER_REGEX] && valid_symbols[START_DELIMITER_SEARCH_REPLACE] && valid_symbols[SEARCH_REPLACE_CONTENT] && valid_symbols[SEPARATOR_DELIMITER_SEARCH_REPLACE] && valid_symbols[END_DELIMITER_SEARCH_REPLACE] && valid_symbols[START_DELIMITER_TRANSLITERATION] && valid_symbols[TRANSLITERATION_CONTENT] && valid_symbols[SEPARATOR_DELIMITER_TRANSLITERATION] && valid_symbols[END_DELIMITER_TRANSLITERATION] && valid_symbols[IMAGINARY_HEREDOC_START] && valid_symbols[HEREDOC_START_IDENTIFIER] && valid_symbols[HEREDOC_CONTENT] && valid_symbols[HEREDOC_END_IDENTIFIER] && valid_symbols[POD_CONTENT]
      && valid_symbols[DATA_NOT_FOR_COMPILER]
      && valid_symbols[START_DELIMITER_SLASH]
      && valid_symbols[AUTOMATIC_SEMICOLON]) {
    return false;
  }

  // Prefer adjacent subscripts to string text. In a regex, [ and { can
  // instead start a character class or a quantifier.
  if ((valid_symbols[INTERPOLATED_INDEX] || valid_symbols[INTERPOLATED_KEY]) &&
      (valid_symbols[STRING_DOUBLE_QUOTED_CONTENT] || valid_symbols[STRING_QQ_QUOTED_CONTENT] ||
       valid_symbols[HEREDOC_CONTENT])) {
    const int32_t end = valid_symbols[STRING_QQ_QUOTED_CONTENT] ? scanner->end_delimiter_char : 0;
    bool arrow = lexer->lookahead == '-' && end != '-';
    if (arrow) {
      // Fall back to just the dash if the arrow has no subscript.
      lexer->result_symbol = valid_symbols[STRING_DOUBLE_QUOTED_CONTENT] ? STRING_DOUBLE_QUOTED_CONTENT :
                             valid_symbols[STRING_QQ_QUOTED_CONTENT] ? STRING_QQ_QUOTED_CONTENT : HEREDOC_CONTENT;
      advance(lexer);
      lexer->mark_end(lexer);
      if (lexer->lookahead != '>' || end == '>') return true;
      advance(lexer);
    }
    const int32_t c = lexer->lookahead;
    if ((c == '[' && valid_symbols[INTERPOLATED_INDEX]) ||
        (c == '{' && valid_symbols[INTERPOLATED_KEY])) {
      lexer->result_symbol = c == '[' ? INTERPOLATED_INDEX : INTERPOLATED_KEY;
      advance(lexer);
      lexer->mark_end(lexer);
      return true;
    }
    if (arrow) return true;
  }

  if (valid_symbols[BRACED_ELEMENT_NAME] &&
      (iswalpha(lexer->lookahead) || lexer->lookahead == '_' || lexer->lookahead == ':')) {
    return scan_braced_element_name(lexer);
  }

  if (valid_symbols[SCALAR_VARIABLE_EXTERNAL]) {
    // run over spaces
    run_over_spaces(lexer);

    // some exit conditions
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }
    
    bool met_identifier = false;
    // $_abc is not valid
    // ie, any scalar variable starting with special scalar identifier is not valid
    if (isSpecialVariableIdentifier(lexer)) {

      if (is_ascii_digit(lexer->lookahead)) {
        advance(lexer);
        if (iswalnum(lexer->lookahead)) {
          lexer->result_symbol = SCALAR_VARIABLE_EXTERNAL;
          advance(lexer);
          met_identifier = true;
        }
        else {
          lexer->mark_end(lexer);
          return false;
        }
      }
      else {
        lexer->mark_end(lexer);
        return false;
      }
    }
    // # -> length of array. ex $#array
    else if (lexer->lookahead == '#' || lexer->lookahead == '*') {
      lexer->result_symbol = SCALAR_VARIABLE_EXTERNAL;
      advance(lexer);
    }
    // $^A
    else if (lexer->lookahead == '^') {
      lexer->result_symbol = SCALAR_VARIABLE_EXTERNAL;
      advance(lexer);
      if (iswupper(lexer->lookahead) && iswalpha(lexer->lookahead)) {
        advance(lexer);
        lexer->mark_end(lexer);
        return true;
      }
      else {
        lexer->mark_end(lexer);
        return false;
      }
    }

    while (is_identifier(lexer)) {
      lexer->result_symbol = SCALAR_VARIABLE_EXTERNAL;
      advance(lexer);
      met_identifier = true;
    }

    lexer->mark_end(lexer);
    return met_identifier;
  }

  if (valid_symbols[STRING_SINGLE_QUOTED_CONTENT]) {
    // end when you reach the final single quote '
    if (lexer->lookahead == '\'') {
      lexer->mark_end(lexer);
      advance(lexer);
      return false;
    }
    // check for escaped single quote \'
    else if (lexer->lookahead == '\\') {
      lexer->result_symbol = STRING_SINGLE_QUOTED_CONTENT;
      advance(lexer);

      if (lexer->lookahead == '\'') {
        advance(lexer);
      }
      lexer->mark_end(lexer);
      return true;
    }

    // some exit conditions
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }

    lexer->result_symbol = STRING_SINGLE_QUOTED_CONTENT;
    advance(lexer);
    lexer->mark_end(lexer);

    return true;
  }

  // TODO: handle qqqSTRINGq; - this should throw error
  if (valid_symbols[START_DELIMITER]) {
    return parse_start_delimiter(scanner, lexer, START_DELIMITER);
  }

  if (valid_symbols[STRING_SINGLE_Q_QUOTED_CONTENT]) {
    return parse_delimited_and_interpolated_content(scanner, lexer, STRING_SINGLE_Q_QUOTED_CONTENT, END_DELIMITER, 0, 0);
  }

  if (valid_symbols[STRING_QQ_QUOTED_CONTENT]) {
    if (!scanner->end_delimiter_char) return false;
    // In qq( ($) ... ) the ')' in $) also closes the inner pair. Let
    // the grammar handle ${...}, whose braces already balance each other.
    if (valid_symbols[QQ_DELIMITER_VARIABLE] && scanner->is_delimiter_enclosing && lexer->lookahead == '$') {
      advance(lexer);
      if (lexer->lookahead == scanner->start_delimiter_char && lexer->lookahead != '{') {
        scanner->depth++;
      } else if (lexer->lookahead == scanner->end_delimiter_char && scanner->depth) {
        scanner->depth--;
      } else {
        return false;
      }
      advance(lexer);
      lexer->mark_end(lexer);
      lexer->result_symbol = QQ_DELIMITER_VARIABLE;
      return true;
    }
    return scan_qq_content(scanner, lexer);
  }

  if (valid_symbols[STRING_DOUBLE_QUOTED_CONTENT]) {
    if (lexer->lookahead == '"') {
      lexer->mark_end(lexer);
      advance(lexer);
      return false;
    }

    // oh boy! the interpolation
    if (lexer->lookahead == '$') {
      return handle_interpolation(scanner, lexer, STRING_DOUBLE_QUOTED_CONTENT);
    }
    // escape sequences, only basic support as of now
    if (lexer->lookahead == '\\') {
      return handle_escape_sequence(lexer, STRING_DOUBLE_QUOTED_CONTENT);
    }

    // some exit conditions
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }

    lexer->result_symbol = STRING_DOUBLE_QUOTED_CONTENT;
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  }

  if (valid_symbols[START_DELIMITER_QW]) {
    return parse_start_delimiter(scanner, lexer, START_DELIMITER_QW);
  }

  if (valid_symbols[ELEMENT_IN_QW]) {
    if (!scanner->end_delimiter_char) return false;
    run_over_spaces(lexer);

    if (lexer->lookahead == get_end_delimiter(scanner)) {
      lexer->result_symbol = END_DELIMITER_QW;
      clear_delimiter(scanner);
      advance(lexer);
      lexer->mark_end(lexer);
      return true;
    }

    // exit condition
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }

    while (
        !lexer->eof(lexer)
        && lexer->lookahead != ' ' && lexer->lookahead != '\t' && lexer->lookahead != '\r' && lexer->lookahead != '\n' && lexer->lookahead != get_end_delimiter(scanner)) {
      lexer->result_symbol = ELEMENT_IN_QW;
      advance(lexer);
    }

    lexer->mark_end(lexer);
    return true;
  }

  // for // regex patterns
  if (valid_symbols[START_DELIMITER_SLASH]) {
    if (lexer->lookahead == '/') {
      return parse_start_delimiter(scanner, lexer, START_DELIMITER_SLASH);
    }
    else {
      lexer->mark_end(lexer);
      return false;
    }
  }

  // if (valid_symbols[START_DELIMITER_SLASH]) {
  //   return parse_start_delimiter(scan, lexer, START_DELIMITER_SLASH);
  // }

  if (valid_symbols[START_DELIMITER_REGEX]) {
    return parse_start_delimiter(scanner, lexer, START_DELIMITER_REGEX);
  }
  if (valid_symbols[REGEX_PATTERN]) {
    return parse_delimited_and_interpolated_content(scanner, lexer, REGEX_PATTERN, END_DELIMITER_REGEX, 1, 1);
  }

  if (valid_symbols[START_DELIMITER_SEARCH_REPLACE]) {
    return parse_start_delimiter(scanner, lexer, START_DELIMITER_SEARCH_REPLACE);
  }

  if (valid_symbols[SEARCH_REPLACE_CONTENT]) {
    if (!scanner->end_delimiter_char) return false;
    if (lexer->lookahead == get_end_delimiter(scanner)) {
      return process_separator_delimiter(scanner, lexer, SEPARATOR_DELIMITER_SEARCH_REPLACE, END_DELIMITER_SEARCH_REPLACE);
    } else {
      // oh boy! the interpolation
      if (lexer->lookahead == '$') {
        return handle_interpolation(scanner, lexer, SEARCH_REPLACE_CONTENT);
      }
      // escape sequences, only basic support as of now
      if (lexer->lookahead == '\\') {
        return handle_escape_sequence(lexer, SEARCH_REPLACE_CONTENT);
      }

      // some exit conditions
      if (lexer->eof(lexer)) {
        lexer->mark_end(lexer);
        return false;
      }

      // handling nested delimiters qq { hello { from { the}}};
      if (lexer->lookahead == scanner->start_delimiter_char) {
        lexer->result_symbol = SEARCH_REPLACE_CONTENT;
        advance(lexer);
        return scan_nested_delimiters(scanner, lexer, SEARCH_REPLACE_CONTENT);
      }

      lexer->result_symbol = SEARCH_REPLACE_CONTENT;
      advance(lexer);
      return true;
    }
  }

  if (valid_symbols[START_DELIMITER_TRANSLITERATION]) {
    return parse_start_delimiter(scanner, lexer, START_DELIMITER_TRANSLITERATION);
  }
  if (valid_symbols[TRANSLITERATION_CONTENT]) {
    if (!scanner->end_delimiter_char) return false;
    if (lexer->lookahead == get_end_delimiter(scanner)) {
      return process_separator_delimiter(scanner, lexer, SEPARATOR_DELIMITER_TRANSLITERATION, END_DELIMITER_TRANSLITERATION);
    }

    // exit condition
    if (lexer->eof(lexer)) {
      lexer->mark_end(lexer);
      return false;
    }

    // escape sequence
    if (lexer->lookahead == '\\') {
      lexer->result_symbol = TRANSLITERATION_CONTENT;
      advance(lexer);
      // self end delimiter
      if (lexer->lookahead == get_end_delimiter(scanner)) {
        advance(lexer);
      }

      lexer->mark_end(lexer);
      return true;
    }

    // handling nested delimiters qq { hello { from { the}}};
    if (lexer->lookahead == scanner->start_delimiter_char) {
      lexer->result_symbol = TRANSLITERATION_CONTENT;
      advance(lexer);
      return scan_nested_delimiters(scanner, lexer, TRANSLITERATION_CONTENT);
    }

    lexer->result_symbol = TRANSLITERATION_CONTENT;
    advance(lexer);
    lexer->mark_end(lexer);
    return true;
  }

  if (valid_symbols[HEREDOC_START_IDENTIFIER]) {
    lexer->result_symbol = HEREDOC_START_IDENTIFIER;

    return advance_word(scanner, lexer);
  }

  if (
      (valid_symbols[HEREDOC_CONTENT] || valid_symbols[IMAGINARY_HEREDOC_START])
      && scanner->pending_size != 0
  ) {
    if (!scanner->in_heredoc_body) {
      if (lexer->lookahead == '\r') skip(lexer);
      if (lexer->lookahead != '\n') return false;
      scanner->in_heredoc_body = true;

      lexer->result_symbol = IMAGINARY_HEREDOC_START;
      lexer->mark_end(lexer);
      return true;
    }
    if (lexer->eof(lexer)) return false;

    uint8_t flags = scanner->pending[2];
    if (flags & INTERPOLATE) {
      if (lexer->lookahead == '$') return false;
      if (lexer->lookahead == '\\') return handle_escape_sequence(lexer, HEREDOC_CONTENT);
    }
    if (lexer->lookahead == '\n') {
      skip(lexer);
      lexer->mark_end(lexer);
      if (flags & INDENT) {
        while (lexer->lookahead == ' ' || lexer->lookahead == '\t') advance(lexer);
      }
      return exit_if_heredoc_end_delimiter(scanner, lexer);
    }
    lexer->result_symbol = HEREDOC_CONTENT;
    // Every external token carries a snapshot of all pending names. Keep
    // ordinary body text together until the next possible token boundary.
    do {
      advance(lexer);
    } while (!lexer->eof(lexer) && lexer->lookahead != '\n' &&
             (!(flags & INTERPOLATE) || (lexer->lookahead != '$' && lexer->lookahead != '\\')));
    return true;
  }

  if (valid_symbols[POD_CONTENT]) {
    lexer->result_symbol = POD_CONTENT;
    while (!lexer->eof(lexer)) {
      while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
      if (lexer->eof(lexer)) break;
      advance(lexer);
      const char *command = "=cut";
      while (*command && lexer->lookahead == *command) {
        advance(lexer);
        command++;
      }
      // Perl ends POD at =cut0 and =cut_foo, but keeps =cutlery in POD.
      const int32_t c = lexer->lookahead;
      if (*command || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) continue;
      while (!lexer->eof(lexer) && lexer->lookahead != '\n') advance(lexer);
      break;
    }
    lexer->mark_end(lexer);
    return true;
  }

  if (valid_symbols[DATA_NOT_FOR_COMPILER]) {
    lexer->result_symbol = DATA_NOT_FOR_COMPILER;
    while (!lexer->eof(lexer)) {
      advance(lexer);
    }

    lexer->mark_end(lexer);
    return true;
  }
  if (valid_symbols[TRAILING_DOT_FLOAT] || valid_symbols[KEYWORD_BEFORE_COMMA] || valid_symbols[KEYWORD_IN_SUBSCRIPT] ||
      valid_symbols[DASH_BAREWORD_BEFORE_COMMA] || valid_symbols[DASH_BAREWORD_IN_SUBSCRIPT]) {
    // Do not cross the start of a pending heredoc body during lookahead.
    while (iswspace(lexer->lookahead) && !(scanner->pending_size && lexer->lookahead == '\n')) skip(lexer);
    if (valid_symbols[TRAILING_DOT_FLOAT] && is_ascii_digit(lexer->lookahead)) return scan_trailing_dot_float(lexer);
    if (lexer->lookahead == '-' || lexer->lookahead == '_' ||
        (lexer->lookahead >= 'a' && lexer->lookahead <= 'z')) {
      return scan_autoquoted_word(scanner, lexer, valid_symbols);
    }
  }

  if (valid_symbols[AUTOMATIC_SEMICOLON]) {
    for (;;) {
      if (lexer->lookahead == '}' || lexer->eof(lexer)) {
        lexer->result_symbol = AUTOMATIC_SEMICOLON;
        lexer->mark_end(lexer);
        return true;
      }
      else if (lexer->lookahead == ';' || !iswspace(lexer->lookahead)) {
        return false;
      }
      else if (iswspace(lexer->lookahead)) {
        skip(lexer);
      }
    }
    

    return false;
  }

  return false;
}

static unsigned serialize(const Scanner *scanner, char *buffer) {
  if (!scanner->start_delimiter_char && !scanner->pending_size &&
      !scanner->is_separator_delimiter_parsed) return 0;

  save_delimiter(scanner, (uint8_t *)buffer);
  if (scanner->in_heredoc_body) buffer[4] |= IN_HEREDOC_BODY;
  memcpy(buffer + SNAPSHOT_HEADER, scanner->pending + sizeof(scanner->pending) - scanner->parent_size,
         scanner->parent_size);
  memcpy(buffer + SNAPSHOT_HEADER + scanner->parent_size, scanner->pending, scanner->pending_size);
  return SNAPSHOT_HEADER + scanner->parent_size + scanner->pending_size;
}

static void deserialize(Scanner *scanner, const char *buffer, unsigned length) {
  scanner->pending_size = 0;
  scanner->parent_size = 0;
  scanner->in_heredoc_body = false;
  clear_delimiter(scanner);
  if (length < SNAPSHOT_HEADER || length > TREE_SITTER_SERIALIZATION_BUFFER_SIZE) return;

  const uint8_t *header = (const uint8_t *)buffer;
  unsigned offset = 0;
  for (;;) {
    if (length - offset < SNAPSHOT_HEADER || opener_tag(header + offset) > PAIRED_OPENER_COUNT) return;
    if (!(header[offset + 4] & HAS_PARENT)) break;
    offset += SNAPSHOT_HEADER;
  }
  const uint8_t *records = header + offset + SNAPSHOT_HEADER;
  unsigned size = length - offset - SNAPSHOT_HEADER;
  for (unsigned pos = 0; pos < size;) {
    if (size - pos < HEREDOC_HEADER) return;
    unsigned n = record_size(records + pos);
    if (n <= HEREDOC_HEADER || n > size - pos) return;
    pos += n;
  }
  restore_delimiter(scanner, header);
  scanner->in_heredoc_body = size && (header[4] & IN_HEREDOC_BODY);
  scanner->parent_size = offset;
  memcpy(scanner->pending + sizeof(scanner->pending) - offset, header + SNAPSHOT_HEADER, offset);
  memcpy(scanner->pending, records, size);
  scanner->pending_size = size;
}

void *tree_sitter_perl_external_scanner_create() {
  return calloc(1, sizeof(Scanner));
}

unsigned tree_sitter_perl_external_scanner_serialize(
    void *payload,
    char *buffer) {
  Scanner *scanner = (Scanner *)payload;
  if (!scanner) return 0;
  return serialize(scanner, buffer);
}

void tree_sitter_perl_external_scanner_deserialize(
    void *payload,
    const char *buffer,
    unsigned length) {
  Scanner *scanner = (Scanner *)payload;
  if (!scanner) return;
  deserialize(scanner, buffer, length);
}

bool tree_sitter_perl_external_scanner_scan(
    void *payload,
    TSLexer *lexer,
    const bool *valid_symbols) {
  Scanner *scanner = (Scanner *)payload;
  if (!scanner) return false;
  return scan(scanner, lexer, valid_symbols);
}

void tree_sitter_perl_external_scanner_destroy(void *payload) {
  free(payload);
}

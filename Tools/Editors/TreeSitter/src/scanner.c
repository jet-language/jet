// External scanner for the Jet tree-sitter grammar.
//
// Block comments nest the way the Jet lexer reads them (S5), so
// `/* a /* b */ c */` is one comment. A regular expression cannot count depth,
// so this token is scanned here.
//
// A typed literal's body (`SQL{…}`, `URL{…}`, `Regex{…}`, a user DSL) is
// either Jet elements (`Point{x: 1}`, `U8{250}`) or the type's own text. The
// compiler reads a body as text when the element reading fails; this scanner
// does the same at the start of a body: it reads ahead as the grammar would
// and, only when that reading fails (a quote that is no char literal, a `//`
// touching text, a closer that matches no opener), returns the body up to
// its closing `}` as one `literal_text` token. The text reading balances
// `{}`, `()` and `[]`, treats a closer that matches no opener as text
// (`Regex{[}]}`, `(* } *)`) and keeps a backslash pair together.

#include "tree_sitter/parser.h"

enum TokenType {
  BLOCK_COMMENT,
  STRING_GUARD,
  LITERAL_TEXT,
};

#define JET_BODY_DEPTH 256

void *tree_sitter_jet_external_scanner_create(void) { return NULL; }

void tree_sitter_jet_external_scanner_destroy(void *payload) { (void)payload; }

unsigned tree_sitter_jet_external_scanner_serialize(void *payload, char *buffer) {
  (void)payload;
  (void)buffer;
  return 0;
}

void tree_sitter_jet_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
  (void)payload;
  (void)buffer;
  (void)length;
}

static bool jet_is_space(int32_t c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static bool jet_is_hex(int32_t c) {
  return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

// The text reading of a body, fed every character the element reading
// consumes. `closed` is set, and the token end marked, at the body's `}`.
// A backtick fence (`` ``…`` ``) holds raw text up to a run of its length.
typedef struct {
  TSLexer *lexer;
  char stack[JET_BODY_DEPTH];
  unsigned depth;
  unsigned opening;
  unsigned fence;
  unsigned run;
  bool escaped;
  bool overflow;
  bool closed;
} JetBody;

static void jet_text_feed(JetBody *body, int32_t c) {
  if (body->closed || body->overflow) return;
  if (body->fence > 0) {
    body->run = c == '`' ? body->run + 1 : 0;
    if (body->run == body->fence) body->fence = 0;
    return;
  }
  if (body->escaped) {
    body->escaped = false;
    return;
  }
  if (c == '`') {
    body->opening += 1;
    return;
  }
  if (body->opening > 0) {
    body->fence = body->opening;
    body->opening = 0;
    body->run = 0;
    return;
  }
  char top = body->stack[body->depth - 1];
  switch (c) {
    case '\\':
      body->escaped = true;
      return;
    case '{':
    case '(':
    case '[':
      if (body->depth == JET_BODY_DEPTH) {
        body->overflow = true;
        return;
      }
      body->stack[body->depth++] = (char)c;
      return;
    case ')':
      if (top == '(') body->depth -= 1;
      return;
    case ']':
      if (top == '[') body->depth -= 1;
      return;
    case '}':
      if (top != '{') return;
      body->depth -= 1;
      if (body->depth == 0) {
        body->lexer->mark_end(body->lexer);
        body->closed = true;
      }
      return;
    default:
      return;
  }
}

// Consume one character, feeding it to the text reading first.
static void jet_step(JetBody *body) {
  jet_text_feed(body, body->lexer->lookahead);
  body->lexer->advance(body->lexer, false);
}

// After an opening `'`: whether a char literal follows, as `char_literal`
// reads it (`'a'`, `'\n'`, `'\u{1F600}'`).
static bool jet_char_literal(JetBody *body) {
  TSLexer *lexer = body->lexer;
  int32_t c = lexer->lookahead;
  if (lexer->eof(lexer) || c == '\n' || c == '\'') return false;
  if (c == '\\') {
    jet_step(body);
    if (lexer->eof(lexer)) return false;
    bool unicode = lexer->lookahead == 'u';
    jet_step(body);
    if (unicode && lexer->lookahead == '{') {
      jet_step(body);
      if (!jet_is_hex(lexer->lookahead)) return false;
      while (jet_is_hex(lexer->lookahead)) jet_step(body);
      if (lexer->lookahead != '}') return false;
      jet_step(body);
    }
  } else {
    jet_step(body);
  }
  if (lexer->lookahead != '\'') return false;
  jet_step(body);
  return true;
}

// Whether the body reads as Jet elements up to its closing `}`. Any doubt
// reads as text: the editor then shows the body as the literal's text.
static bool jet_body_reads_as_elements(JetBody *body, int32_t before) {
  TSLexer *lexer = body->lexer;
  char stack[JET_BODY_DEPTH];
  unsigned depth = 1;
  stack[0] = '{';
  int32_t prev = before;
  while (!lexer->eof(lexer)) {
    int32_t c = lexer->lookahead;
    char top = stack[depth - 1];
    if (top == '"') {
      if (c == '\\') {
        jet_step(body);
        if (lexer->eof(lexer)) return false;
        jet_step(body);
      } else if (c == '"') {
        jet_step(body);
        depth -= 1;
        prev = c;
      } else if (c == '{') {
        jet_step(body);
        if (lexer->lookahead == '{') {
          jet_step(body);
        } else {
          if (depth == JET_BODY_DEPTH) return false;
          stack[depth++] = 'i';
          prev = c;
        }
      } else {
        jet_step(body);
      }
      continue;
    }
    switch (c) {
      case '"':
        if (depth == JET_BODY_DEPTH) return false;
        jet_step(body);
        stack[depth++] = '"';
        break;
      case '\'':
        jet_step(body);
        if (!jet_char_literal(body)) return false;
        break;
      case '`': {
        // A raw string ends at the first run of its opening fence's length.
        unsigned fence = 0;
        while (lexer->lookahead == '`') {
          jet_step(body);
          fence += 1;
        }
        if (fence > 4) return false;
        unsigned run = 0;
        while (run < fence) {
          if (lexer->eof(lexer)) return false;
          run = lexer->lookahead == '`' ? run + 1 : 0;
          jet_step(body);
        }
        break;
      }
      case '/':
        jet_step(body);
        if (lexer->lookahead == '/') {
          if (!jet_is_space(prev)) return false;
          while (!lexer->eof(lexer) && lexer->lookahead != '\n') jet_step(body);
        } else if (lexer->lookahead == '*') {
          if (!jet_is_space(prev)) return false;
          jet_step(body);
          unsigned nested = 1;
          while (nested > 0) {
            if (lexer->eof(lexer)) return false;
            int32_t d = lexer->lookahead;
            jet_step(body);
            if (d == '/' && lexer->lookahead == '*') {
              jet_step(body);
              nested += 1;
            } else if (d == '*' && lexer->lookahead == '/') {
              jet_step(body);
              nested -= 1;
            }
          }
        }
        break;
      case '{':
      case '(':
      case '[':
        if (depth == JET_BODY_DEPTH) return false;
        jet_step(body);
        stack[depth++] = (char)c;
        break;
      case ')':
        if (top != '(') return false;
        jet_step(body);
        depth -= 1;
        break;
      case ']':
        if (top != '[') return false;
        jet_step(body);
        depth -= 1;
        break;
      case '}':
        if (top != '{' && top != 'i') return false;
        jet_step(body);
        depth -= 1;
        if (depth == 0) return true;
        break;
      default:
        jet_step(body);
        break;
    }
    prev = c;
  }
  return false;
}

static bool jet_scan_literal_text(TSLexer *lexer, int32_t before) {
  // An empty body reads as elements.
  if (lexer->eof(lexer) || lexer->lookahead == '}') return false;
  JetBody body = {.lexer = lexer, .depth = 1};
  body.stack[0] = '{';
  if (jet_body_reads_as_elements(&body, before)) return false;
  while (!body.closed && !body.overflow && !lexer->eof(lexer)) jet_step(&body);
  if (!body.closed) return false;
  lexer->result_symbol = LITERAL_TEXT;
  return true;
}

static bool jet_scan_block_comment(TSLexer *lexer) {
  while (jet_is_space(lexer->lookahead)) lexer->advance(lexer, true);
  if (lexer->lookahead != '/') return false;
  lexer->advance(lexer, false);
  if (lexer->lookahead != '*') return false;
  lexer->advance(lexer, false);
  unsigned depth = 1;
  while (!lexer->eof(lexer)) {
    if (lexer->lookahead == '/') {
      lexer->advance(lexer, false);
      if (lexer->lookahead == '*') {
        lexer->advance(lexer, false);
        depth += 1;
      }
    } else if (lexer->lookahead == '*') {
      lexer->advance(lexer, false);
      if (lexer->lookahead == '/') {
        lexer->advance(lexer, false);
        depth -= 1;
        if (depth == 0) {
          lexer->mark_end(lexer);
          lexer->result_symbol = BLOCK_COMMENT;
          return true;
        }
      }
    } else {
      lexer->advance(lexer, false);
    }
  }
  // An unclosed comment is no token here; the compiler reports it.
  return false;
}

bool tree_sitter_jet_external_scanner_scan(void *payload, TSLexer *lexer, const bool *valid_symbols) {
  (void)payload;
  // Inside quoted text `/*` is text, never a comment: the guard symbol is
  // valid exactly where a string's content may continue. It is also valid
  // during error recovery, where nothing is scanned here.
  if (valid_symbols[STRING_GUARD]) return false;
  if (valid_symbols[LITERAL_TEXT]) {
    int32_t before = '{';
    while (jet_is_space(lexer->lookahead)) {
      before = lexer->lookahead;
      lexer->advance(lexer, true);
    }
    // A body opening with a comment reads as elements; the comment is
    // scanned below.
    if (lexer->lookahead != '/') return jet_scan_literal_text(lexer, before);
  }
  if (!valid_symbols[BLOCK_COMMENT]) return false;
  return jet_scan_block_comment(lexer);
}

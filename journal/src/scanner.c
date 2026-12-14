#include "tree_sitter/parser.h"

#include <stdlib.h>

// Account names, read the way hledger reads them.
//
// A name is everything up to two or more spaces or tabs, or the end of the
// line. Nothing else ends it: "a ; b", "a = 1" and "a 100" are whole names.
// A single trailing space is not part of it.
//
// In a posting, a name wrapped in ( ) or [ ] is a virtual posting and the
// brackets are not part of the name. Only the whole name says which it is:
// "(a) b" is an ordinary account, "(a (b))" is the virtual account "a (b)".
// So the opening bracket is a token of its own, decided here by reading
// ahead to the end of the name, and what was decided is remembered for the
// call that reads the name itself.

enum TokenType {
  ACCOUNT_NAME,
  VIRTUAL_OPEN,
  BALANCED_OPEN,
  NAME_OPEN,
  ERROR_SENTINEL,
};

// What the name about to be read is inside.
enum { BARE = 0, IN_NAME = 1 };  // otherwise the closing bracket, ')' or ']'

static bool is_space(int32_t c) { return c == ' ' || c == '\t'; }

static bool is_end_of_line(int32_t c) { return c == 0 || c == '\n' || c == '\r'; }

void *tree_sitter_hledger_external_scanner_create(void) {
  return calloc(1, sizeof(char));
}

void tree_sitter_hledger_external_scanner_destroy(void *payload) {
  free(payload);
}

unsigned tree_sitter_hledger_external_scanner_serialize(void *payload, char *buffer) {
  buffer[0] = *(char *)payload;
  return 1;
}

void tree_sitter_hledger_external_scanner_deserialize(void *payload, const char *buffer, unsigned length) {
  *(char *)payload = length > 0 ? buffer[0] : BARE;
}

bool tree_sitter_hledger_external_scanner_scan(
  void *payload,
  TSLexer *lexer,
  const bool *valid_symbols
) {
  char *inside = payload;

  // Every token is valid only while recovering from an error; guess nothing.
  if (valid_symbols[ERROR_SENTINEL]) {
    return false;
  }

  int32_t first = lexer->lookahead;
  if (is_space(first) || is_end_of_line(first)) {
    return false;
  }

  // Brackets open virtual postings only where a posting's account starts.
  bool starts_posting = *inside == BARE && (valid_symbols[VIRTUAL_OPEN] || valid_symbols[BALANCED_OPEN]);

  if (starts_posting) {
    // A posting's line can instead be a comment, and "*" or "!" before the
    // account is its status.
    if (first == ';' || first == '*' || first == '!') {
      return false;
    }

    if (first == '(' || first == '[') {
      int32_t close = first == '(' ? ')' : ']';
      lexer->advance(lexer, false);
      lexer->mark_end(lexer);

      // Read ahead to the last character of the name.
      int32_t last = first;
      int length = 1;
      while (!is_end_of_line(lexer->lookahead)) {
        if (is_space(lexer->lookahead)) {
          lexer->advance(lexer, false);
          if (is_space(lexer->lookahead)) break;
          continue;
        }
        last = lexer->lookahead;
        length++;
        lexer->advance(lexer, false);
      }

      if (length == 1) {
        *inside = BARE;
        lexer->result_symbol = ACCOUNT_NAME;
        return valid_symbols[ACCOUNT_NAME];
      }
      if (last == close && length > 2) {
        *inside = (char)close;
        lexer->result_symbol = first == '(' ? VIRTUAL_OPEN : BALANCED_OPEN;
        return true;
      }
      if (!valid_symbols[NAME_OPEN]) {
        return false;
      }
      *inside = IN_NAME;
      lexer->result_symbol = NAME_OPEN;
      return true;
    }
  } else if (*inside == BARE && (first == ';' || first == '(' || first == '[')) {
    // Outside a posting hledger refuses a name that starts with a bracket.
    return false;
  }

  if (!valid_symbols[ACCOUNT_NAME]) {
    return false;
  }

  // Inside brackets the name stops short of its last character, the closing
  // bracket, so the end is marked before each character rather than after.
  bool bracketed = *inside == ')' || *inside == ']';
  *inside = BARE;

  bool has_content = false;
  while (!is_end_of_line(lexer->lookahead)) {
    if (is_space(lexer->lookahead)) {
      lexer->advance(lexer, false);
      if (is_space(lexer->lookahead)) break;
      continue;
    }
    if (bracketed) {
      if (has_content) lexer->mark_end(lexer);
      lexer->advance(lexer, false);
    } else {
      lexer->advance(lexer, false);
      lexer->mark_end(lexer);
    }
    has_content = true;
  }

  if (!has_content) {
    return false;
  }
  lexer->result_symbol = ACCOUNT_NAME;
  return true;
}

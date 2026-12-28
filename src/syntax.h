#pragma once

#include "file.h"

typedef enum {
    SYNTAX_DEFAULT,
    SYNTAX_STRING,
    SYNTAX_COMMENT,
    SYNTAX_NUMBER,
    SYNTAX_KEYWORD
} Syntax;

typedef struct {
    size_t count;
    Syntax *items;
} SyntaxRow;

typedef struct {
    size_t count;
    SyntaxRow *rows;
} SyntaxList;

static const char *const SYNTAX_C_KEYWORDS[] = {
    "auto", "break", "case", "char", "const", "continue", "default", "do",
    "double", "else", "enum", "extern", "float", "for", "goto", "if",
    "inline", "int", "long", "register", "restrict", "return", "short",
    "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
    "unsigned", "void", "volatile", "while",
    "_Alignas", "_Alignof", "_Atomic", "_Bool", "_Complex", "_Generic",
    "_Imaginary", "_Noreturn", "_Static_assert", "_Thread_local"
};

#define SYNTAX_C_KEYWORD_COUNT (sizeof(SYNTAX_C_KEYWORDS) / sizeof(SYNTAX_C_KEYWORDS[0]))

bool syntax_prepare_lines(SyntaxList *output, const LineList *lines);
const char *syntax_vt_sequence(Syntax syntax);

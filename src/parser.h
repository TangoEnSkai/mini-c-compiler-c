/* The parser: a table-driven LALR(1) parser that builds the syntax tree. */
#ifndef PARSER_H
#define PARSER_H

#include <stdio.h>

#include "ast.h"
#include "scanner.h"

/* Parses the text of a scanner. Returns the tree, allocated in the scanner's
 * arena, or NULL if there were errors, which are reported through the scanner's
 * diagnostics. If trace is not NULL, every reduction is printed to it. */
Node *parse(Scanner *scanner, FILE *trace);

#endif

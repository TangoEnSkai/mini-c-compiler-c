/* The syntax tree.
 *
 * Every node points to its first son and to its next brother. The kinds and
 * their sons follow from the rules in grammar/minic.gr: "=> NODE" makes a node
 * whose sons are the nodes on the right side of the rule. Identifiers and
 * numbers are the leaves.
 */
#ifndef AST_H
#define AST_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "diag.h"
#include "grammar.h"

typedef struct Node {
    NodeKind kind;
    Pos pos; /* of the operator, or else of the first token */
    bool in_parentheses; /* they leave no other trace */
    struct Node *son, *brother;
    const char *name;      /* NODE_IDENT */
    int32_t value;         /* NODE_NUMBER */
    struct Symbol *symbol; /* NODE_IDENT: what the name means; set by check_program */
} Node;

/* Prints a tree, one node per line, indented by depth. */
void print_tree(FILE *out, const Node *root);

#endif

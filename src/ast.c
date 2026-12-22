#include "ast.h"

static void print_nodes(FILE *out, const Node *node, int indent)
{
    for (; node; node = node->brother) {
        fprintf(out, "%*s", indent, "");
        if (node->kind == NODE_IDENT)
            fprintf(out, "Terminal: %s\n", node->name);
        else if (node->kind == NODE_NUMBER)
            fprintf(out, "Terminal: %d\n", (int)node->value);
        else
            fprintf(out, "Nonterminal: %s\n", node_name[node->kind]);
        print_nodes(out, node->son, indent + 3);
    }
}

void print_tree(FILE *out, const Node *root)
{
    print_nodes(out, root, 0);
}

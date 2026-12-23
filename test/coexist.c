#include <dekobon/tree-sitter-perl.h>

const TSLanguage *tree_sitter_perl(void);

// Linking both object sets catches collisions in the scanner as well as the
// language entry point. Each build must supply its own language instance.
int main(void) {
    return !tree_sitter_perl() || !dekobon_tree_sitter_perl() ||
           tree_sitter_perl() == dekobon_tree_sitter_perl();
}

// Package tree_sitter_perl exposes the Perl grammar to go-tree-sitter.
package tree_sitter_perl

// #cgo CFLAGS: -std=c11 -I${SRCDIR}/../../src
// #include "../c/tree_sitter/tree-sitter-perl.h"
import "C"

import "unsafe"

// Language returns the static grammar pointer for tree_sitter.NewLanguage.
func Language() unsafe.Pointer {
	return unsafe.Pointer(C.tree_sitter_perl())
}

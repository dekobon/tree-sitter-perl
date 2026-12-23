#include <Python.h>
#include <dekobon/tree-sitter-perl.h>

static PyObject *language(PyObject *self, PyObject *args) {
    return PyCapsule_New((void *)dekobon_tree_sitter_perl(), "tree_sitter.Language", NULL);
}

static PyMethodDef methods[] = {
    {"language", language, METH_NOARGS, "Return the Perl grammar for tree_sitter.Language."},
    {NULL, NULL, 0, NULL},
};

static struct PyModuleDef module = {
    PyModuleDef_HEAD_INIT, "_binding", NULL, 0, methods,
};

PyMODINIT_FUNC PyInit__binding(void) {
    return PyModule_Create(&module);
}

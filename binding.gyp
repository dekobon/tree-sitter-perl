{
  "targets": [
    {
      "target_name": "tree_sitter_perl_binding",
      "dependencies": [
        "<!(node -p \"require('node-addon-api').targets\"):node_addon_api_except",
      ],
      "include_dirs": [
        "src",
      ],
      "sources": [
        "bindings/node/binding.cc",
        "bindings/c/native/language.c",
        # NOTE: if your language has an external scanner, add it here.
        "bindings/c/native/external.c"
      ],
      "cflags_c": [
        "-std=c11",
      ],
    }
  ]
}

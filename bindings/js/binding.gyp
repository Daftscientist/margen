{
  # Builds the addon with node-gyp. `build.sh` does the same with a plain C compiler.
  #
  #   MARGEN_INCLUDE_DIR   the directory that holds margen/dom.h
  #   MARGEN_LIB_DIR       the directory that holds the Margen shared library
  "targets": [
    {
      "target_name": "margen",
      "sources": ["addon/addon.c", "addon/node_runtime.c", "addon/dom_addon.c", "addon/window_addon.c"],
      "include_dirs": ["addon", "<!(echo ${MARGEN_INCLUDE_DIR:-/usr/local/include})"],
      "libraries": ["-L<!(echo ${MARGEN_LIB_DIR:-/usr/local/lib})", "-lmargen", "-Wl,-rpath,<!(echo ${MARGEN_LIB_DIR:-/usr/local/lib})"],
      "cflags": ["-std=c11", "-fvisibility=hidden"]
    }
  ]
}

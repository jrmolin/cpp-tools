# cpp-tools

A small Bazel-based C++ tools repo with a reusable utility library and driver binaries.

## Layout

- `cpptools/`: reusable C++ utility library targets
- `drivers/`: command-line binaries that depend on the library
- `tests/`: `cc_test` targets

Current utilities include string helpers and `//cpptools:dag`, a generic
directed acyclic graph implementation in `cpptools/dag.h`.

## Common Commands

Build everything:

```sh
bazelisk build //...
```

Run tests:

```sh
bazelisk test //...
```

Run the sample driver:

```sh
bazelisk run //drivers:text_tool -- "  Hello Bazel World  "
```

Inspect the dependency graph for the driver:

```sh
bazelisk query 'deps(//drivers:text_tool)'
```

## Adding Another Driver

Add a `.cc` file under `drivers/`, then add another `cc_binary` target in
`drivers/BUILD.bazel` with `deps = ["//cpptools:cpptools"]`.

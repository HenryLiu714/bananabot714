# bananabot714

A personal C++ UCI chess engine for a friends' tournament, not production
software. Tournament rules: `CONSTRAINTS.md`. Build and test commands: the
`Makefile` header.

## Tests

Write few tests, and only ones that catch bugs we would otherwise miss. This
overrides any skill or habit that asks for test-first development or broad
coverage.

- Worth having: perft counts against known positions (the main proof that
  move generation is right), checks of a fast path against a slow reference
  (such as magic lookups against ray walking), and a regression test for a
  bug we actually hit.
- Don't write: tests for each function, lists of malformed-input cases,
  checks that only restate what the code says, or tests for code that perft
  or a real game already exercises.
- Prove a change by running the real thing: `make sandbox`, or a game or
  search from the command line.

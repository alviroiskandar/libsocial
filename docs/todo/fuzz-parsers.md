# fuzz-parsers

Fuzz the URL parser, the HTML scanner and the platform modules' reading
of pages with libFuzzer.

## Why

They read hostile input. Unit tests show that they handle the mistakes
somebody thought of.

## Scope

- One fuzz target for each, built with Clang by an option of its own,
  with the fixtures as the starting corpus.
- `make fuzz` runs each for a limited time.

## Depends on

- `parsing-helpers`

## Done when

- An hour of each target finds nothing, and what was found before has a
  unit test.

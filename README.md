# Hemocortex

An experimental relational database written in Blood. The goal is to run the same engine inside an application or in a separate server process. We want to measure how much useful work a complete [Vampiric](https://github.com/maplepreneur/vampiric-web) app can do on 512 MB to 4 GB of memory.

[Engineering roadmap](ROADMAP.md) · [Design brief](PLAN.md) · [Journal format](spec/format.md)

## Current status

This is an early development tree. The first storage tests cover exclusive ownership, framed binary records, stable sync, torn appends and checksum failures. Work on the query engine and server is in progress. Use temporary fictional data. There is no stable file format, production release or measured performance advantage.

## Check the project

Use Blood 0.0.24 from the checkout root.

```sh
blood check --frozen
blood lint
blood test
blood test --engine native
```

## Companion projects

- [vamp_hemocortex](https://github.com/maplepreneur/vamp_hemocortex) connects the two modes to Blood’s SQL interface.
- [Nightwire](https://github.com/maplepreneur/nightwire) exercises voting, stable ranks and nested replies.
- [Coven](https://github.com/maplepreneur/coven) exercises friendship changes and post visibility.
- [Fangmates](https://github.com/maplepreneur/fangmates) exercises mutual likes and exactly one match per pair.

The apps start with a SQLite reference implementation. See the [comparison protocol](roadmap/07-benchmarks.md) for the planned trials against SQLite, PostgreSQL, MySQL and MongoDB.

## Contributing

Use Blood for implementation, tests and tooling. Include a small reproducer, the exact compiler and host versions, and output from the checks above. Keep fixtures fictional and exclude database files and secrets. See [the license](LICENSE).

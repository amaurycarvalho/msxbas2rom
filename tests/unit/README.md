# Unit Tests

## Purpose

`tests/unit/` contains module-focused automated tests for core components.

## Structure

- `src/`: unit test sources (`test_*.cpp`)
- `Makefile`: build and run support for unit binaries
- `bin/`, `obj/`, `tmp/`: generated artifacts

## How To Run

From repository root:

```bash
make test-unit
```

Or directly:

```bash
make -C tests/unit all
cd tests/unit && ./bin/test_unit
```

Coverage and sanitizer targets use the same isolated runner:

```bash
make test-coverage
make test-sanitize
```

## Execution Isolation

On POSIX hosts, `./bin/test_unit` runs each doctest test case in a fresh child
process. The parent runner starts from the pre-test process image, waits for
each child to exit, and therefore relies on the operating system to reclaim all
heap allocations, destructors, and allocator state from the completed case
before starting the next one.

The parent selects cases using the existing doctest filters, ordering, and
range options. Each child is identified by its stable filtered position after
source-file/suite/name filtering and file/line/template ordering, so duplicate
test-case names cannot select the wrong case.

Use the explicit in-process mode for mutation testing and on non-POSIX hosts:

```bash
make -C tests/unit run-in-process
# or directly:
cd tests/unit && ./bin/test_unit --in-process
```

The mutation runner uses this mode together with its existing Slow-suite
exclusion. Normal `make test-unit`, coverage, and sanitizer runs use isolated
mode on Linux CI and other POSIX hosts.

## Maintenance Policy

- Add new module-level automated tests here.
- Keep tests deterministic and isolated.
- Do not store integration scenarios or large fixture datasets in this folder.

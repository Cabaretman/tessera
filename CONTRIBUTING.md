# Contributing

## Workflow

Work proceeds in the increments listed in `docs/roadmap.md`. Before
starting, read `docs/status.md` for the next increment. When it is done,
update the status file in the same series.

Every commit must leave `make lint test` passing. Split work into small
commits that each make one logical change: a new unit and its
testbench may share a commit; unrelated changes may not.

## Commit messages

Commits follow the Linux kernel convention.

    subsystem: imperative summary in lower case, no trailing period

    Body explaining what changed and why, wrapped at 72 columns. Describe
    the problem, the approach, and anything a reviewer would otherwise
    have to work out from the diff. Omit what the diff already says.

    Signed-off-by: Name <email>

- Summary line at most 72 characters, ideally under 60.
- Subsystem prefixes in use: `build`, `ci`, `docs`, `rtl/core`,
  `rtl/mem`, `rtl/bus`, `rtl/periph`, `rtl/soc`, `tb`, `tsim`, `tsys`,
  `sw/tests`, `sw/boot`, `kernel`, `libc`, `user`, `tas`, `tld`, `tc`.
  Use the narrowest one that covers the change.
- Fixes reference the commit they fix:
  `Fixes: <12-char sha> ("subject")`.

## Style

See section 10 of `docs/design.md`.

# Working on Hemocortex

## Language rule (strict): Blood only for Hemocortex code and scripting

Use **Blood 0.0.30** for all implementation, tests, developer tools, build and release logic, packaging, benchmarks, test harnesses, migration logic and one-off automation in this repository. Do **not** write or run Python, shell/Bash scripts as programs, Perl or any other scripting language for Hemocortex implementation or repository automation. Plain terminal invocations of tools (`blood ...`, `git ...`, `gh ...`, `docker ...`, `psql ...`) are fine at a shell prompt; put any multi-step logic, loops, parsing or file generation in a `.blood` program run with `blood run` or built and executed as a Blood binary.

Only these non-Blood items are permitted:
- **SQL** (`.sql` fixtures, SQL corpus files and SQL strings — we are building a relational database).
- **Studio JavaScript** (browser JavaScript in `studio/` frontend views/scripts for UI behavior).
- **External client drivers as test subjects**: pre-existing external database client libraries and their driver scripts (`pgwire/fixtures/` C libpq clients, Ruby `pg`, Node/Bun drivers and Python `psycopg` client checks) may be **executed as client subjects from Blood test harnesses** to verify wire/driver compatibility. Never write Hemocortex test harnesses, build scripts or release automation in those languages — write new harnesses in Blood.

## Toolchain and checks

Use Blood 0.0.30 for implementations, tools and tests. See ROADMAP.md and the appropriate chapter in roadmap/ for dependencies, expected results and limits. Use Blood lookup tools such as bfd, bgrep, bbat and blood show. Run blood check, blood lint and blood test from the workspace root. Exercise real file and process behavior with blood test --engine native.

Use disposable data directories, fictional fixtures and loopback listeners. Keep local data, secrets and machine-specific paths out of version control. Record failures as well as confirmed results. Never weaken the requested durability settings to improve a benchmark.

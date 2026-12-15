# yyjson (vendored)

- Source: https://github.com/ibireme/yyjson, tag `0.13.0`, files `src/yyjson.c` and `src/yyjson.h`
- Licence: MIT (upstream `LICENSE`)
- Vendored: 2026-12-15. Both files are unmodified; their git blob hashes match upstream at the tag:
  - `yyjson.c` a9bc5f87a07758d07a33f87e2c28beabd67d94d4
  - `yyjson.h` 60561d535bd0be451c63a184d5452e7bb9830a09
- Vetting: see the Dependencies table in `docs/superpowers/specs/2026-12-15-task-companion-design.md`.
  The pool allocator (`yyjson_alc_pool_init`) has an open advisory and must not be used.

To update: download the two files from the new tag, compare blob hashes with
`git hash-object` against `gh api repos/ibireme/yyjson/contents/src/<file>?ref=<tag> --jq .sha`,
and update this file.

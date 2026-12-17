# Contributing

- C11, no new runtime dependencies on device beyond SDL 1.2.
- Run `make test` (ASan/UBSan) and `make arm-test` before committing; add
  tests for every save-format change, using synthetic fixtures only.
- Never commit ROMs, BIOS, real saves or copyrighted artwork.
- Any new capability starts as `CAP_UNSUPPORTED`, moves to `CAP_EXPERIMENTAL`
  with synthetic tests, and to `CAP_VERIFIED` only with real-save evidence
  recorded in TEST_REPORT.md.
- UI: no placeholder buttons; hide what does not work.

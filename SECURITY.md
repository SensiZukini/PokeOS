# Security and privacy

- PokéOS has no network code. It never uploads saves or telemetry.
- `diagnostics.txt` (Settings › Export diagnostics) lists file names and
  capability flags only; it contains no save bytes.
- Untrusted input: ROM headers, save files and HOME records are parsed with
  bounds checks, size limits (`pk_read_file` max), CRC32/checksums, and are
  fuzzed by mutation in `test_gen3` under ASan/UBSan.
- Secrets: none are needed to build; never commit tokens or `.env` files
  (`.gitignore` covers them).
- Report issues privately to the repository owner.

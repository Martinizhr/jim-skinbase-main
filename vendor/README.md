# vendor/ — out-of-package board support (tracked snapshot)

These files normally live in the **installed PlatformIO packages** under
`~/.platformio`, NOT in the project, so they are lost on a package/framework
reinstall or on a fresh machine. They are snapshotted here so the full board
bring-up is version-controlled and restorable.

| Snapshot | Live location |
|----------|---------------|
| `fsp-variant/CUSTOM_RA6T1/` | `~/.platformio/packages/framework-renesas-fsp/variants/CUSTOM_RA6T1/` |
| `builder/frameworks/fsp.py` | `~/.platformio/platforms/renesas-ra/builder/frameworks/fsp.py` |
| `builder/main.py` | `~/.platformio/platforms/renesas-ra/builder/main.py` |

## Keeping it in sync

Run after editing any variant/builder file (so the repo tracks the change):

```sh
tools/sync_fsp_support.sh save      # live install -> this vendor/ snapshot
```

After a clean framework/platform install (or on a new machine):

```sh
tools/sync_fsp_support.sh restore   # this vendor/ -> live install
pio run -t clean && pio run         # rebuild against the restored files
```

`tools/sync_fsp_support.sh diff` shows snapshot-vs-live differences without
changing anything. **The build still compiles the live `~/.platformio` copies**
— this snapshot does not change the build; it is a tracked mirror. Re-run `save`
and commit whenever the live files change.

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

These snapshots are **hardlinks** to the live files (same filesystem under
`/home/$USER`), so editing the live variant/builder shows up in `git status` here
with no extra `save` step — they share an inode. A `git checkout`/pull, or an
editor that saves atomically (write-temp-then-rename), replaces the inode and
breaks the link; re-run `tools/sync_fsp_support.sh save` (it re-`cp -al`s) to
re-establish it.

> The flashable image is also committed as `firmware/firmware.bin` (hardlinked
> from the gitignored `.pio/build/custom_ra6t1/firmware.bin`). `pio run` rewrites
> the build output with a fresh inode, so after a rebuild re-link + stage it:
> `ln -f .pio/build/custom_ra6t1/firmware.bin firmware/firmware.bin`.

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

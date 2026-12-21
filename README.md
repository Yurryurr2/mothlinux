# emperor

**emperor** is the package manager of [MothLinux](#about-mothlinux), a small source-based Linux distribution built on musl, busybox and runit.

emperor is written in plain POSIX `sh`. It is a handful of tiny scripts, each doing one job, chained together by a main command. Recipes and the package database are plain text files. The design follows the Unix philosophy and is inspired by [KISS Linux](https://kisslinux.github.io/)'s `kiss`.

> **Status:** prototype. emperor works, but it has no dependency handling yet and expects a fixed directory layout under `/moth`.

## Quick start

```sh
emperor install hello     # fetch, verify, build and install a package
emperor remove hello      # remove it again
```

## How it works

Every package goes through four steps:

```
fetch  ->  verify  ->  build  ->  install
```

`emperor install PKG` runs all four in order. Every script runs with `sh -e`, so the chain stops at the first error. A package whose checksum does not match is never built.

## Commands

| Command | What it does |
| --- | --- |
| `emperor install PKG` | Runs fetch (if needed), verify, build and install for `PKG` |
| `emperor remove PKG` | Removes an installed package |
| `emperor-fetch URL` | Downloads `URL` into the current directory |
| `emperor-verify FILE SHA256` | Checks that `FILE` has the expected SHA256 checksum |
| `emperor-build PKG` | Builds `PKG` from its recipe into a staging directory |
| `emperor-install PKG` | Copies a built package into the target system and records it |
| `emperor-remove PKG` | Deletes the files of an installed package |

### emperor

The main command. It reads the first argument and dispatches to the matching helper.

- `install`: if the recipe has a `sources` file and the archive is not yet in `/moth/sources`, it calls `emperor-fetch`. Then it runs `emperor-verify`, `emperor-build` and `emperor-install`.
- Recipes without a `sources` file (for example `baselayout`) skip fetch and verify.
- `remove`: hands over to `emperor-remove`.

### emperor-fetch

```sh
emperor-fetch URL
```

Downloads a file with `curl -fLO`:

- `-L` follows redirects to mirrors.
- `-O` keeps the original file name.
- `-f` treats HTTP errors such as 404 as failures instead of saving an error page.

On failure it exits with status 1.

### emperor-verify

```sh
emperor-verify FILE SHA256
```

Computes the SHA256 checksum of `FILE` and compares it with the expected value from the recipe's `checksums` file. A single changed byte gives a completely different checksum, so this catches broken downloads and tampered files. On mismatch it prints an error and exits with status 1.

### emperor-build

```sh
emperor-build PKG
```

1. Checks that `/moth/repo/PKG` exists.
2. Deletes and recreates `/moth/build/PKG` and `/moth/pkg/PKG`, so every build starts clean.
3. If the recipe has `sources`, extracts the archive from `/moth/sources` with `tar --strip-components=1`.
4. If the recipe has a `files/` directory, copies its contents into the build directory.
5. Changes into the build directory and runs the recipe's `build` script with `/moth/pkg/PKG` as `$1`.

The real system is not touched during a build.

### emperor-install

```sh
emperor-install PKG
```

1. Checks that `/moth/pkg/PKG` exists (the package was built).
2. Writes the list of all files and symlinks of the package to `/moth/root/var/db/emperor/PKG/manifest`. Directories are left out because packages share them.
3. Copies the package into `/moth/root` with `cp -a --remove-destination`.
4. Saves the version to `/moth/root/var/db/emperor/PKG/version`.

`--remove-destination` matters: without it, `cp` would write *through* an existing symlink. When a real program replaces a busybox applet link (for example runit's `sv`), plain `cp` would overwrite the busybox binary itself.

### emperor-remove

```sh
emperor-remove PKG
```

Reads `/moth/root/var/db/emperor/PKG/manifest`, deletes exactly those files and symlinks from `/moth/root`, and then removes `/moth/root/var/db/emperor/PKG`. Directories are kept because other packages may still use them.

Removing core packages (`musl`, `busybox`, `baselayout`, `moth-init`) leaves the system unusable.

## Recipes

A recipe is a directory `/moth/repo/PKG` with a few plain text files:

| File | Required | Content | Example |
| --- | --- | --- | --- |
| `version` | yes | Version, one line | `2.3.1` |
| `build` | yes | Executable `sh` script that installs into `$1` | `make DESTDIR="$1" install` |
| `sources` | no | Download URL of the source archive | `https://smarden.org/runit/runit-2.3.1.tar.gz` |
| `checksums` | with `sources` | SHA256 of the archive (64 hex characters) | `634f23c8...6fe9` |
| `files/` | no | Extra files copied into the build directory | `files/etc/passwd` |

### Example: hello

```
/moth/repo/hello/
├── version     2.12.1
├── sources     https://ftp.gnu.org/gnu/hello/hello-2.12.1.tar.gz
├── checksums   8d99142afd92576f30b0cd7cb42a8dc6809998bc5d607d88761f512e26c7db20
└── build
```

`build`:

```sh
#!/bin/sh -e
./configure --prefix=/usr
make
make DESTDIR="$1" install
```

## Directory layout

| Path | Purpose |
| --- | --- |
| `/moth/bin` | The emperor scripts |
| `/moth/repo/PKG` | Recipes |
| `/moth/sources` | Downloaded source archives |
| `/moth/build/PKG` | Build directory (unpacked sources) |
| `/moth/pkg/PKG` | Staging directory with the built package |
| `/moth/root` | The target MothLinux system |
| `/moth/root/var/db/emperor/PKG` | Installed package database (`manifest`, `version`), inside the target system so Moth itself knows what is installed |

## Roadmap

- Dependencies between packages
- Create the work directories automatically
- Configurable target root instead of a fixed `/moth/root`

## About MothLinux

MothLinux is a from-scratch, source-based distribution:

- **libc:** musl
- **Base tools:** busybox
- **Init:** runit
- **Package manager:** emperor
- **Kernel:** Linux longterm (6.18)

## How this was made

MothLinux is a learning project. All emperor scripts and recipes were typed in by hand, step by step, with Claude (an AI assistant by Anthropic) acting as a tutor: explaining each step and suggesting the code.

The README was drafted by Claude, because I was honestly too lazy to write it myself.

## License

MIT, see [LICENSE](LICENSE). This covers emperor, the recipes and the MothLinux branding. The software the recipes download (Linux, musl, busybox, runit, ...) keeps its own license.

# emperor

**emperor** is the package manager of [MothLinux](#about-mothlinux), a small source-based Linux distribution built on musl, sbase/ubase and its own init, luna.

emperor is written in C. It is a handful of tiny programs, each doing one job, chained together by a main command. They hand the heavy lifting to standard tools such as `cp`, `tar`, `curl` and `sha256sum`. Recipes and the package database are plain text files. The design follows the Unix philosophy and is inspired by [KISS Linux](https://kisslinux.github.io/)'s `kiss`.

> **Status:** prototype. MothLinux builds itself, including its kernel and compiler, and boots in QEMU. It has not been installed on real hardware yet, there is no installer, and root has no password. emperor has no dependency handling yet and expects a fixed directory layout under `/moth`.

## Quick start

Compile emperor once. The programs end up in `/moth/bin`:

```sh
cd /moth
make
```

Then:

```sh
emperor install hello     # fetch, verify, build and install a package
emperor remove hello      # remove it again
emperor list              # show installed packages
emperor upgrade           # install everything that is outdated
```

## How it works

Every package goes through four steps:

```
fetch  ->  verify  ->  build  ->  install
```

`emperor install PKG` runs all four in order. Every step ends with an error status when something goes wrong, so the chain stops at the first error. A package whose checksum does not match is never built.

## Commands

| Command | What it does |
| --- | --- |
| `emperor install PKG...` | Runs fetch (if needed), verify, build and install for each `PKG` |
| `emperor remove PKG...` | Removes installed packages |
| `emperor list` | Lists the installed packages with their versions |
| `emperor outdated` | Lists installed packages whose recipe has a different version |
| `emperor upgrade` | Installs every package that `emperor outdated` lists |
| `emperor search WORD` | Lists the recipes with `WORD` in their name |
| `emperor info PKG...` | Shows the version, source and install state of a package |
| `emperor files PKG...` | Lists the files of an installed package |
| `emperor owns FILE` | Shows which package a file belongs to (full path, for example `/sbin/init`) |
| `emperor version` | Shows the version of emperor |
| `emperor-fetch URL` | Downloads `URL` into `/moth/sources` |
| `emperor-verify FILE SHA256` | Checks that `FILE` has the expected SHA256 checksum |
| `emperor-build PKG` | Builds `PKG` from its recipe into a staging directory |
| `emperor-install PKG` | Copies a built package into the target system and records it |
| `emperor-clean PKG` | Deletes files that only the old version of a package had (called by `emperor-install`) |
| `emperor-remove PKG` | Deletes the files of an installed package |
| `moth-enter` | Opens a shell inside the target system |

### emperor

The main command. It reads the first argument and dispatches to the matching helper.

- `install`: if the recipe has a `sources` file and the archive is not yet in `/moth/sources`, it calls `emperor-fetch`. Then it runs `emperor-verify`, `emperor-build` and `emperor-install`.
- Recipes without a `sources` file (for example `baselayout`) skip fetch and verify.
- `install` takes several packages. It first checks that every recipe exists, so a typo stops it before anything is built.
- `remove`: runs `emperor-remove` for each package.
- `list`, `outdated`, `upgrade`, `search`, `info`, `files` and `owns` hand over to the helper of the same name, for example `emperor-list`.

`outdated` compares with the recipes in `/moth/repo`. It does not look for new releases on the internet. `upgrade` passes that list on to `emperor install`.

### emperor-fetch

```sh
emperor-fetch URL
```

Downloads a file into `/moth/sources` with `curl -fLO`:

- `-L` follows redirects to mirrors.
- `-O` keeps the original file name.
- `-f` treats HTTP errors such as 404 as failures instead of saving an error page.

URLs of the form `git+URL#COMMIT` are fetched with git instead. emperor clones the repository, packs exactly that commit with `git archive` and stores the result in `/moth/sources`, named after the part following the last `/` (for example `sbase#52f075d1...`). sbase and ubase use this, because their last release is very old.

On failure it exits with status 1.

MothLinux itself has no `curl` or `git` yet, so sources are currently downloaded on the host system before building inside Moth.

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
3. If the recipe has `sources`, unpacks the archive from `/moth/sources`. The file extension decides between `gzip`, `xz`, `bzip2` and no compression. The archive must contain a single top-level directory, which becomes the build directory.
4. If the recipe has a `files/` directory, copies its contents into the build directory.
5. Changes into the build directory and runs the recipe's `build` script with `/moth/pkg/PKG` as `$1`.

The real system is not touched during a build.

### emperor-install

```sh
emperor-install PKG
```

1. Checks that `/moth/pkg/PKG` exists (the package was built).
2. Creates the directories that are missing in the target system, with the permissions they have in the package.
3. Copies every file and symlink with `cp -a` to a temporary name next to its destination and then renames it. The old file is replaced in one step, so nothing ever sees half a file. This also works for programs and libraries that are in use.
4. Writes the list of all files and symlinks to `/var/db/emperor/PKG/manifest` in the target system. Directories are left out because packages share them.
5. Saves the package's original `/etc` files to `/var/db/emperor/PKG/etc`.
6. Runs `emperor-clean`, which deletes files that only the old version had. Files in `/etc` and files that another package also lists are kept.
7. Saves the version to `/var/db/emperor/PKG/version`.

The target system is `/moth/root`, unless `EMPEROR_ROOT` is set. Inside MothLinux it is set to `/`.

**Files in `/etc` that you changed are kept.** If a package brings a new version of a file you changed, emperor leaves yours alone, puts the new one next to it as `FILE.new` and tells you.

### emperor-remove

```sh
emperor-remove PKG
```

Reads the package's `manifest`, deletes those files and symlinks from the target system, and then removes the package's database entry. Files that another installed package also lists are kept. Directories are kept too, because other packages may still use them. `EMPEROR_ROOT` works the same way as for `emperor-install`.

Removing core packages (`musl`, `sbase`, `ubase`, `oksh`, `baselayout`, `luna`, `sphinx`) leaves the system unusable.

### moth-enter

```sh
moth-enter
```

Mounts `/moth`, `/dev` and `/proc` into `/moth/root`, opens a shell there with a clean environment and `EMPEROR_ROOT=/`, and unmounts everything when you exit. Packages built in this shell are built by MothLinux's own toolchain. It needs root.

## Recipes

A recipe is a directory `/moth/repo/PKG` with a few plain text files:

| File | Required | Content | Example |
| --- | --- | --- | --- |
| `version` | yes | Version, one line | `2.12.1` |
| `build` | yes | Executable `sh` script that installs into `$1` | `make DESTDIR="$1" install` |
| `sources` | no | Download URL of the source archive, or `git+URL#COMMIT` | `https://ftp.gnu.org/gnu/hello/hello-2.12.1.tar.gz` |
| `checksums` | with `sources` | SHA256 of the archive (64 hex characters) | `8d99142a...db20` |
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
rm -f "$1/usr/share/info/dir"
```

The last line removes the shared index of the info pages. Several packages would install their own copy of it and overwrite each other's.

## Directory layout

| Path | Purpose |
| --- | --- |
| `/moth/src` | The source code of emperor |
| `/moth/bin` | The compiled emperor programs and `moth-enter` |
| `/moth/repo/PKG` | Recipes |
| `/moth/sources` | Downloaded source archives |
| `/moth/build/PKG` | Build directory (unpacked sources) |
| `/moth/pkg/PKG` | Staging directory with the built package |
| `/moth/root` | The target MothLinux system (default for `EMPEROR_ROOT`) |
| `/moth/root/var/db/emperor/PKG` | Installed package database (`manifest`, `version`, `etc/`), inside the target system so Moth itself knows what is installed |

## Roadmap

- Dependencies between packages
- Downloads over https inside MothLinux (curl and certificates)
- Installation on real hardware, by hand from a stage tarball (the kernel config still lacks NVMe support)

## About MothLinux

MothLinux is a from-scratch, source-based distribution:

- **libc:** musl
- **Base tools:** [sbase](https://git.suckless.org/sbase/) and [ubase](https://git.suckless.org/ubase/) from suckless, plus GNU sed, findutils, gawk, diffutils and patch
- **Own tools:** moth-utils (`nproc`, `resize`, `install`, `realpath`, `poweroff`, `reboot`, `keymap`, ...)
- **Shell:** oksh, also as `/bin/sh`
- **Init:** luna, a small PID 1 written in C that comes with its own service supervision.
- **Login:** sphinx, written in C
- **Network:** io, a small DHCP client written in C
- **Package manager:** emperor
- **Toolchain:** GCC 16.2 (C and C++), binutils 2.47
- **Kernel:** Linux longterm (6.18)
- **Text console:** 1280x800 with 160x50 characters in a QEMU window, in the colors of the moth logo (brown, dark gray and light gray)

### keymap

`keymap de` or `keymap us` switches the keyboard layout of the text console and saves the choice in `/etc/keymap`, which is loaded again at boot. It has no effect on a serial console, where the terminal on the other side decides. The layouts are plain text files in `/usr/share/keymaps`: one line per key, with the key number and the characters for the key alone, with Shift and with AltGr.

### luna

luna is the init system of MothLinux: three small C programs and two `sh` scripts, all in `repo/luna/files`.

- `luna` is the first process the kernel starts (PID 1). It runs `/etc/luna/boot`, then starts `luna-watch`. If `luna-watch` dies, luna starts it again.
- `luna-watch` runs the services and restarts the ones that end. A service is an executable file in `/etc/luna/services`, for example `/etc/luna/services/tty1`.
- `luna-service` controls the services.
- Shutdown: `poweroff` sends luna `USR1`, `reboot` sends it `INT`. luna then stops the services, runs `/etc/luna/shutdown` and turns the machine off or restarts it.

```sh
luna-service list          # show all services with their process numbers
luna-service off ttyS0     # stop a service and keep it off, also after a reboot
luna-service on ttyS0      # turn it on again
luna-service restart ttyS0 # restart a service
```

A service that is turned off has an empty file with its name in `/etc/luna/off`. A console where somebody is logged in only stops or restarts after they log out. luna has no logging and no dependencies between services yet.

If luna ever fails to start, the kernel parameter `init=/bin/sh` opens a root shell without any init system.

### sphinx

sphinx is the login of MothLinux, one small C program in `repo/sphinx/files`. luna starts it on the screen (`tty1`) through `getty`. It asks for name and password, compares the password with the hash in `/etc/shadow`, switches to the user and then becomes the user's shell.

- Accounts without a password are refused, so `root` needs one before the first boot. Set it with `passwd` inside `moth-enter`.
- A password can have up to 127 characters. Anything longer is refused, not cut off.
- After a wrong password sphinx waits two seconds.

The serial console (`ttyS0`) still uses `login` from ubase. sphinx does not write a login record, so `who` does not list its users.

### io

io connects MothLinux to a wired network. It consists of two small C programs in `repo/io/files`.

- `io-watch` is a luna service. It takes the first Ethernet card with a cable, gets an address from the router (DHCP), sets address, gateway and DNS servers, and renews the address when half of its time is over. If the address is lost or changes, `io-watch` ends and luna starts it again.
- `io` shows the connection. It exits with 0 if there is one, otherwise with 1.

```sh
io                         # show address, gateway and DNS servers
luna-service off io        # disconnect and stay offline, also after a reboot
luna-service on io         # connect again
```

Anyone in the same network can answer a DHCP request, so `io-watch` checks the length of every field before it copies it, never passes anything from the network to a shell, and only uses address, mask, gateway, DNS servers and lease time. It cannot recognize a fake router that sends valid answers, no DHCP client can.

There is no Wi-Fi, no IPv6 and no fixed address yet.

MothLinux is self-hosting: its toolchain and kernel are built inside MothLinux itself. It started out on busybox and has run without it since December 2026. The `busybox` recipe is still in the repository as a fallback.

## How this was made

MothLinux is a learning project. Nearly all of emperor and the recipes were typed in by hand, step by step, with Claude (an AI assistant by Anthropic) acting as a tutor: explaining each step and suggesting the code.

The README was drafted by Claude, because I was genuinely too lazy to write it myself.

## License

MIT, see [LICENSE](LICENSE). This covers emperor and the recipes. The MothLinux name and logo are not part of it, see [BRANDING.md](BRANDING.md). The software the recipes download (Linux, musl, GCC, sbase, ...) keeps its own license.

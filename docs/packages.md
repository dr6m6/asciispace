# Linux packages

The studio opens in Firefox. The CLI works without a browser. Both use the same local renderer, and neither requires Noctalia. Install Firefox if you want the studio and FFmpeg for photo import. No npm install is needed.

## Prebuilt archive

Use the x86-64 archive on Linux with glibc 2.38 or newer, Wayland client and cursor libraries, GNU coreutils and Node.js 22.2 or newer. On NixOS use the flake below.

Download the archive and checksum for the same version from [releases](https://github.com/dr6m6/asciispace/releases). Run from the download directory.

```sh
sha256sum -c asciispace-0.13.0-linux-x86_64.tar.gz.sha256
tar -xzf asciispace-0.13.0-linux-x86_64.tar.gz
cd asciispace-0.13.0-linux-x86_64
bin/asciispace list
bin/asciispace
```

The two commands in `bin/` use relative links. Keep `lib/` beside it. To install the commands, launcher and desktop integrations for this user, check for existing installations first, then run the following from the extracted directory.

```sh
mkdir -p "$HOME/.local"
cp -a bin lib share "$HOME/.local/"
```

Add `~/.local/bin` to your session's PATH for the app menu entry and Noctalia's external renderer. The desktop integrations in `share/` still need to be enabled in the corresponding desktop settings. After moving the installation, run `asciispace autostart on` again if you use autostart.

## Nix

On x86-64 Linux, run `nix run github:dr6m6/asciispace` for the studio. To pin the app in a NixOS or Home Manager configuration, add `asciispace.url = "github:dr6m6/asciispace";` to the flake inputs and include `inputs.asciispace.packages.x86_64-linux.default` in the package list. Keep Firefox available in the session. The package supplies Node.js and FFmpeg.

To build and test from a checkout, run these commands at the repository root.

```sh
nix build
nix run . -- list
./result/bin/asciispace
```

## Source install

Use a GNU C11 compiler, GNU make, GNU coreutils, pkg-config, Wayland client and cursor development files, wayland-scanner, wayland-protocols and Node.js 22.2+. On Debian and Ubuntu the Wayland packages are `libwayland-dev`, `libwayland-bin` and `wayland-protocols`.

```sh
make -j3 check-desktop
make install PREFIX="$HOME/.local"
```

The default prefix is `/usr/local`. Packagers can use `make install DESTDIR="$pkgdir" PREFIX=/usr` to stage the files without writing to the host. `bin/asciispace-render` points to the native renderer. The optional Noctalia plugin is in `lib/asciispace/plugin` under the same prefix.

## Arch Linux

The [asciispace-git recipe](../packaging/aur/PKGBUILD) follows the public main branch. On Arch with base-devel and Git installed, review the recipe and build it in a separate directory.

```sh
work=$(mktemp -d)
cp packaging/aur/PKGBUILD "$work/"
(cd "$work" && makepkg -si)
```

After a [PKGBUILD](https://man.archlinux.org/man/PKGBUILD.5.en) change, regenerate metadata with `(cd packaging/aur && makepkg --printsrcinfo > .SRCINFO)`. The AUR submission consists of those two files.

## Building the release archive

The [manual workflow](../.github/workflows/linux.yml) tests the selected revision and saves the tarball and SHA-256 file as a workflow artifact. It has read-only repository access. Use the same revision for the release tag and source.

For the same build locally, use `make -j3 dist` with bash, binutils, patchelf, GNU tar and gzip, or `nix develop --command make -j3 dist`. Find both files in `build/`. The staging step checks the installed CLI, the loader and glibc requirements and runs the packaged renderer. The archivable files come from the same install target as the [Nix package](https://nix.dev/manual/nix/stable/command-ref/new-cli/nix3-run.html) and Arch recipe. Relative symlinks keep the tree relocatable. Relying on system Wayland libraries and Firefox keeps those components updatable by the distribution.

The archive contains the renderer source under `share/doc/asciispace/renderer-source`. Run `make` there to rebuild it. JavaScript and Luau sources ship as plain text in `lib/asciispace`. Licenses and protocol notices are under `share/licenses/asciispace`.

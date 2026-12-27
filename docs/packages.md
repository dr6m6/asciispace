# Linux packages

The native Qt 6 studio and the CLI use the same local renderer. Both work independently of Noctalia. Install FFmpeg for photo import. No npm install is needed.

## Ubuntu 24.04 on amd64

Download the [Debian package](https://github.com/dr6m6/asciispace/releases/download/v0.16.0/asciispace-0.16.0-linux-amd64.deb). Open it in your software installer or run this command in the download directory.

```sh
sudo apt install ./asciispace-0.16.0-linux-amd64.deb
```

## Updating

Choose **Updates** in the standalone studio to check GitHub for a newer stable release. Older versions can use the [release page](https://github.com/dr6m6/asciispace/releases/latest). Before installing, turn off the wallpaper and close the studio. Keep using the same installation method.

- **Debian package** — open the new .deb or run the install command above with its new filename.
- **Archive** — verify and extract the new archive, then run its `bin/asciispace`. If you copied it to `~/.local`, repeat the copy step below.
- **Nix** — run `nix run --refresh github:dr6m6/asciispace` or update your pinned input with `nix flake update asciispace` and rebuild your configuration.
- **Arch** — rebuild the package using your usual package manager.

## Prebuilt archive

Use the x86-64 archive on Linux with glibc 2.38 or newer, Wayland client and cursor libraries, GNU coreutils and Node.js 18 or newer. The native studio also needs Qt 6.4+ Widgets and Network, the Qt Wayland platform plugin and a compatible C++ runtime. On Ubuntu 24.04, install `libqt6widgets6t64`, `libqt6network6t64`, `ca-certificates` and `qt6-wayland`. On Arch install `qt6-base`. The CLI runs without Qt. On NixOS use the flake below.

The native studio starts with version 0.14.0. Download the Linux archive and matching checksum from [releases](https://github.com/dr6m6/asciispace/releases), then run these commands in the download directory.

```sh
sha256sum -c asciispace-0.16.0-linux-x86_64.tar.gz.sha256
tar -xzf asciispace-0.16.0-linux-x86_64.tar.gz
cd asciispace-0.16.0-linux-x86_64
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

On x86-64 Linux, run `nix run github:dr6m6/asciispace` for the studio. To pin the app in a NixOS or Home Manager configuration, add `asciispace.url = "github:dr6m6/asciispace";` to the flake inputs and include `inputs.asciispace.packages.x86_64-linux.default` in the package list. The package supplies Qt, Node.js and FFmpeg.

To build and test from a checkout, run these commands at the repository root.

```sh
nix build
nix run . -- list
./result/bin/asciispace
```

## Source install

Use GNU C11 and C++17 compilers, GNU make, GNU coreutils, pkg-config, Qt 6 Widgets and Network development files, Wayland client and cursor development files, wayland-scanner, wayland-protocols and Node.js 22.2+. On Debian and Ubuntu install `qt6-base-dev`, `qt6-qpa-plugins`, `qt6-wayland`, `libwayland-dev`, `libwayland-bin` and `wayland-protocols`. For a checkout build, `make studio` builds the complete app. Plain `make` builds just the renderer, which also serves the CLI and the local Noctalia plugin.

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

The [manual workflow](../.github/workflows/linux.yml) tests the selected revision and saves the .deb, tarball and SHA-256 file as a workflow artifact. It has read-only repository access. The desktop release number comes from [VERSION](../VERSION). The Noctalia plugin keeps a separate version in its manifest. Use the same revision for the release tag and source.

For a release build, use Ubuntu 24.04 and `make -j3 dist RELEASE=1` with bash, binutils, patchelf, GNU tar and gzip. Run `bash packaging/deb.sh` with dpkg-deb to package and check the same tree. The release check rejects newer Qt, glibc and libstdc++ symbol versions. For a local build run `make -j3 dist` or `nix develop --command make -j3 dist`. Local builds may need newer Qt and libstdc++ versions. Find the archive and checksum in `build/`. The archive records required symbol versions in `share/doc/asciispace/requirements.txt`.

The build checks a preview in an isolated offscreen window, tests the installed CLI and renderer, and checks both ELF loaders. The archive uses the same install target as the [Nix package](https://nix.dev/manual/nix/stable/command-ref/new-cli/nix3-run.html) and Arch recipe. The native sources are under `share/doc/asciispace/native-source`. Run `make studio` there to rebuild them. JavaScript and Luau sources ship as plain text in `lib/asciispace`. Licenses and protocol notices are under `share/licenses/asciispace`.

#!/usr/bin/env bash
# Invoked by make dist after the desktop tests pass.
set -euo pipefail
export LC_ALL=C
version=$(sed -n 's/^version = "\(.*\)"$/\1/p' plugin/plugin.toml)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="asciispace-$version-linux-x86_64"
stage=$(mktemp -d "$PWD/build/dist.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
prefix=$stage/$name
make --no-print-directory PREFIX= DESTDIR="$prefix" install

# Bundle the build inputs for the native binary, including the asset generator.
# All JavaScript and Luau sources are installed as plain text.
source_dir=$prefix/share/doc/asciispace/renderer-source
install -d "$source_dir/plugin"
install -Dm644 -t "$source_dir" Makefile art.mjs ascii.mjs glyphs.mjs silhouettes.mjs
install -Dm644 -t "$source_dir/engine" engine/*.c engine/*.h engine/*.xml engine/assets.mjs

renderer=$prefix/lib/asciispace/plugin/asciispace
strip --strip-unneeded "$renderer"
loader=$(patchelf --print-interpreter "$renderer")
if [[ $loader == /nix/store/* ]]; then
    # Clear the old string too, since --remove-rpath alone leaves it in .dynstr.
    patchelf --set-rpath '' --set-interpreter /lib64/ld-linux-x86-64.so.2 "$renderer"
    patchelf --remove-rpath "$renderer"
fi
[[ $(patchelf --print-interpreter "$renderer") == /lib64/ld-linux-x86-64.so.2 ]]
[[ -z $(patchelf --print-rpath "$renderer") ]]
if grep -aFq '/nix/store/' "$renderer"; then
    echo "The archive still depends on the Nix store." >&2
    exit 1
fi
glibc=$(readelf --version-info "$renderer" | grep -oE 'GLIBC_[0-9.]+' | sort -Vu | tail -1)
if [[ $(printf '%s\n' "$glibc" GLIBC_2.38 | sort -V | tail -1) != GLIBC_2.38 ]]; then
    echo "This build needs $glibc. Build the archive on Ubuntu 24.04 or with the pinned dev shell." >&2
    exit 1
fi

bash packaging/check-install.sh "$prefix" "$loader"
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner \
    -C "$stage" -cf - "$name" | gzip -n >"$stage/$name.tar.gz"
mv "$stage/$name.tar.gz" build/
cd build
sha256sum "$name.tar.gz" | tee "$name.tar.gz.sha256"

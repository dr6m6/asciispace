#!/usr/bin/env bash
# Invoked by make dist after the desktop tests pass.
set -euo pipefail
export LC_ALL=C
version=$(<VERSION)
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]
name="asciispace-$version-linux-x86_64"
stage=$(mktemp -d "$PWD/build/dist.XXXXXXXX")
trap 'rm -rf -- "$stage"' EXIT
prefix=$stage/$name
make --no-print-directory PREFIX= DESTDIR="$prefix" install

# Bundle the build inputs for the native programs, including the asset generator.
# All JavaScript and Luau sources are installed as plain text.
source_dir=$prefix/share/doc/asciispace/native-source
install -d "$source_dir/plugin"
install -Dm644 -t "$source_dir" VERSION Makefile art.mjs ascii.mjs glyphs.mjs silhouettes.mjs
install -Dm644 -t "$source_dir/engine" engine/*.c engine/*.h engine/*.xml engine/assets.mjs
install -Dm644 -t "$source_dir/desktop/native" desktop/native/*.cpp desktop/native/*.h

renderer=$prefix/lib/asciispace/plugin/asciispace
studio=$prefix/lib/asciispace/desktop/asciispace-studio
loader=$(patchelf --print-interpreter "$renderer")
studio_libs=$(patchelf --print-rpath "$studio")
for binary in "$renderer" "$studio"; do
    strip --strip-unneeded "$binary"
    if [[ $loader == /nix/store/* ]]; then
        # Clear the old string too, since --remove-rpath alone leaves it in .dynstr.
        patchelf --set-rpath '' --set-interpreter /lib64/ld-linux-x86-64.so.2 "$binary"
        patchelf --remove-rpath "$binary"
    fi
    [[ $(patchelf --print-interpreter "$binary") == /lib64/ld-linux-x86-64.so.2 ]]
    [[ -z $(patchelf --print-rpath "$binary") ]]
    if grep -aFq '/nix/store/' "$binary"; then
        echo "$binary still depends on the Nix store." >&2
        exit 1
    fi
done

# The Qt and C++ runtime versions vary with the build host. Record the
# actual symbol requirements so local archives describe their own ABI.
versions=$prefix/share/doc/asciispace/requirements.txt
readelf --version-info "$renderer" "$studio" | grep -oE '(GLIBC|GLIBCXX|CXXABI|Qt)_[0-9.]+' | sort -Vu > "$versions"
check_version() {
    local highest
    highest=$(grep "^${1}_" "$versions" | tail -1)
    if [[ $(printf '%s\n' "$highest" "${1}_$2" | sort -V | tail -1) != "${1}_$2" ]]; then
        echo "This build needs $highest. Use Ubuntu 24.04 for release builds." >&2
        exit 1
    fi
}
check_version GLIBC 2.38
if [[ ${RELEASE:-0} == 1 ]]; then
    check_version Qt 6.4
    check_version GLIBCXX 3.4.33
    check_version CXXABI 1.3.15
fi

bash packaging/check-install.sh "$prefix" "$loader" "$studio_libs"
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH:-0}" --owner=0 --group=0 --numeric-owner \
    -C "$stage" -cf - "$name" | gzip -n >"$stage/$name.tar.gz"
mv "$stage/$name.tar.gz" build/
cd build
sha256sum "$name.tar.gz" | tee "$name.tar.gz.sha256"

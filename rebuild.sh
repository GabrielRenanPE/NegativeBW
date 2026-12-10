#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
set -euo pipefail

source_dir=$(CDPATH='' cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
prefix="${XDG_DATA_HOME:-$HOME/.local/share}/negativebw"
mkdir -p -- "$prefix"
build_dir=$(mktemp -d "$prefix/.build.XXXXXXXX")
release_dir=
cleanup() {
    rm -rf -- "$build_dir"
    if [[ -n "$release_dir" ]]; then
        rm -rf -- "$release_dir"
    fi
}
trap cleanup EXIT

cmake -S "$source_dir" -B "$build_dir" "$@" \
    -DCMAKE_BUILD_TYPE=Release -DKDE_INSTALL_USE_QT_SYS_PATHS=OFF -DKDE_INSTALL_QTPLUGINDIR=plugins
cmake --build "$build_dir" --config Release --parallel

# Publish both modules together. A failed build or install leaves the previous pair in use.
release_dir=$(mktemp -d "$prefix/.release.XXXXXXXX")
env -u DESTDIR cmake --install "$build_dir" --config Release --prefix "$release_dir"
if [[ ! -f "$release_dir/plugins/kwin/effects/plugins/contrastcursor.so" ||
      ! -f "$release_dir/plugins/kwin/effects/configs/kwin_contrastcursor_config.so" ]]; then
    printf 'NegativeBW installation is missing one or both plug-ins.\n' >&2
    exit 1
fi
ln -s -- "${release_dir##*/}/plugins" "$build_dir/plugins"
exec 9>"$prefix/.install.lock"
flock 9
previous=$(readlink -- "$prefix/plugins" || true)
mv -Tf -- "$build_dir/plugins" "$prefix/plugins"
release_dir=
if [[ "$previous" =~ ^\.release\.[[:alnum:]]{8}/plugins$ ]]; then
    rm -rf -- "$prefix/${previous%/plugins}"
fi

printf 'NegativeBW plug-ins installed in %s\n' "$prefix/plugins"

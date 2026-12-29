#!/usr/bin/env bash
# SPDX-License-Identifier: BSD-2-Clause-Patent
# Run the two board prototypes in a disposable directory. No downloads or device I/O.
set -euo pipefail
if [[ $# != 1 ]]; then
    echo "Usage: bash replay.sh PATH_TO_LOCAL_OPD2515_GIT_REPO" >&2
    exit 2
fi
base=7e0a8cf8b012ea79647175bd08f7fefdd4ed3bd4
here=$(cd "$(dirname "$0")" && pwd -P)
repo=$(cd "$1" && pwd -P)
git -C "$repo" cat-file -e "$base^{commit}"
work=$(mktemp -d "${TMPDIR:-/tmp}/smartpalm.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
# Use committed source, never the caller's local changes. Supply all files
# touched by the two patches, plus the unmodified headers used by the host probe.
git -C "$repo" archive "$base" \
    board/opd2515/package/Opd2515{KbdProto.h,TouchGesture.h,TouchHbp.h,TouchHid.cpp,TouchProbe.cpp,TouchProto.h} \
    tests/touch_eval_bench.cpp tests/touch_host_test.cpp | tar -x -C "$work"
(
    cd "$work"
    git init -q
    for version in 21 22; do
        case "$version" in
            21) patch=01-v0.5.4-to-2.1.patch ;;
            22) patch=02-2.1-to-2.2.patch ;;
        esac
        git apply --check "$here/$patch"
        git apply "$here/$patch"
        "${CXX:-c++}" -std=c++17 -O1 -Wall -Wextra -Werror -fsanitize=address,undefined \
            -fno-omit-frame-pointer -Iboard/opd2515/package -Itests \
            -DPROTOTYPE="$version" "$here/probe.cpp" -o probe
        echo "Driver 2.${version#2}"
        ./probe
    done
)

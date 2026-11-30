#!/usr/bin/env bash
#
# Fetch backend sources at pinned commits.
#
# Pinned by commit rather than by tag: gl4es' newest tag (v1.1.6, 2024-05) is
# about two and a half years behind master, and master already reports 1.1.7.
# Shallow fetches keep CI honest about what it builds and fast enough to run on
# every push; Mesa in particular would be unworkable as a full clone.
#
# Deliberately not git submodules: several backends need shallow clones and one
# of them is measured in gigabytes, which a submodule checkout cannot express.
set -euo pipefail

cd "$(dirname "$0")"

fetch() {
    local name=$1 url=$2 sha=$3 dir=$1

    if [ -d "$dir/.git" ] && git -C "$dir" rev-parse --verify -q "$sha^{commit}" >/dev/null; then
        echo "== $name already at $sha"
    else
        echo "== $name $url @ ${sha:0:12}"
        rm -rf "$dir"
        mkdir -p "$dir"
        git -C "$dir" init -q
        git -C "$dir" remote add origin "$url"
        git -C "$dir" fetch -q --depth 1 origin "$sha"
        git -C "$dir" checkout -q FETCH_HEAD
    fi
    git -C "$dir" log --oneline -1
}

# gl4es -- OpenGL 2.1/1.5 -> GLES 2.0/1.1, MIT.
fetch gl4es \
    https://github.com/ptitSeb/gl4es.git \
    8b1a3da5d2331d0f88b70be25963182d46eed857

echo "done"

#!/usr/bin/env bash
# Version source of truth: the nearest v* git tag. VERSION is only a
# fallback for source tarballs without a .git directory.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
fallback="$(tr -d '[:space:]' < "$root/VERSION" 2>/dev/null || true)"
[[ -n "$fallback" ]] || fallback="0.0.0"

full=""
if [[ -n "${MICH_VERSION:-}" ]]; then
    full="${MICH_VERSION#v}"
elif git -C "$root" rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    if tag=$(git -C "$root" describe --tags --match 'v[0-9]*' \
             --exact-match --dirty 2>/dev/null); then
        full="${tag#v}"
    elif tag=$(git -C "$root" describe --tags --match 'v[0-9]*' \
               --always --dirty 2>/dev/null); then
        full="${tag#v}"
    fi
fi
[[ -n "$full" ]] || full="$fallback"

numeric="$(printf '%s' "$full" |
    sed -E 's/^([0-9]+\.[0-9]+\.[0-9]+).*/\1/')"
if [[ ! "$numeric" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    numeric="$fallback"
    full="$fallback"
fi

IFS=. read -r major minor patch <<< "$numeric"
code=$((10#$major * 10000 + 10#$minor * 100 + 10#$patch))

case "${1:---full}" in
    --full)    printf '%s\n' "$full" ;;
    --numeric) printf '%s\n' "$numeric" ;;
    --code)    printf '%s\n' "$code" ;;
    --header)
        path="${2:?header path required}"
        mkdir -p "$(dirname "$path")"
        tmp="$(mktemp)"
        {
            printf '#pragma once\n'
            printf '#define MICH_VERSION "%s"\n' "$numeric"
            printf '#define MICH_VERSION_FULL "%s"\n' "$full"
        } > "$tmp"
        if ! cmp -s "$tmp" "$path" 2>/dev/null; then
            mv "$tmp" "$path"
        else
            rm -f "$tmp"
        fi
        ;;
    *)
        echo "usage: $0 [--full|--numeric|--code|--header PATH]" >&2
        exit 2
        ;;
esac

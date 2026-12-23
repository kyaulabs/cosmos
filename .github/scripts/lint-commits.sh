#!/usr/bin/env bash
# Lint every single-parent commit once, including on a main-to-develop back-merge.
# Also check the new tip directly, including when it is a server-generated merge.
set -euo pipefail
base=$1
head=$2
git rev-parse --verify "$head^{commit}" >/dev/null
if [[ -n "$base" && ! "$base" =~ ^0+$ ]]; then
  git merge-base "$base" "$head" >/dev/null
  commits=$(git rev-list --no-merges --reverse "$base..$head")
  for commit in $commits; do
    if [[ "$commit" != "$head" ]]; then
      git show --no-patch --format=%B "$commit" | commitlint
    fi
  done
fi
git show --no-patch --format=%B "$head" | commitlint

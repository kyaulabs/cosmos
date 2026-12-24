#!/bin/sh
# Check the index, including renamed and force-added copies. Never print private paths or data.
set -eu
profiles=$(git ls-files --cached -- ':(icase,glob)**/profile.cosmos*' ':(icase,glob)**/*.cosmosx')
if [ -n "$profiles" ]; then
    echo 'A local COSMOS profile is staged. Remove it from the index.' >&2
    exit 1
fi
if git grep --cached -a -q -e '^COSMOS-PROFILE/[0-9]' -e '^COSMOS-SERVERS/[0-9]' --; then
    echo 'Found a COSMOS profile in tracked content. Remove it from the index.' >&2
    exit 1
else
    status=$?
    [ "$status" -eq 1 ] || exit "$status"
fi

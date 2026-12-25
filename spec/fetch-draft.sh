#!/bin/sh
# Fetches the LaTeX source of the C++ working draft this project tracks into spec/draft
# (source/ and tools/ of https://github.com/cplusplus/draft at COMMIT). Not kept in git.
set -eu
COMMIT=b43bf1d20967edad7773e2cb6b5f0a47a4624f09
D=$(dirname "$0")/draft
if [ ! -d "$D/.git" ]; then
  git init -q "$D"
  git -C "$D" remote add origin https://github.com/cplusplus/draft.git
  git -C "$D" config remote.origin.promisor true
  git -C "$D" config remote.origin.partialclonefilter blob:none
fi
git -C "$D" sparse-checkout set source tools
git -C "$D" fetch -q --depth 1 --filter=blob:none origin "$COMMIT"
git -C "$D" checkout -q --detach FETCH_HEAD
echo "spec/draft at $(git -C "$D" rev-parse HEAD)"

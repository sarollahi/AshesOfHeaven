#!/usr/bin/env bash
set -euo pipefail

# Fetches the people that the People workflow exported, when their assets are not in the repository yet.
# Scripts/people/export.txt names the run. Scripts/ci/author-missing-assets.sh turns them into assets.
# Usage: GH_TOKEN=... fetch-people.sh

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
RUN="$(head -n 1 "$ROOT/Scripts/people/export.txt")"
if python3 "$ROOT/Scripts/people/missing.py" | grep -q .; then
  mkdir -p "$ROOT/Saved/People"
  gh run download "$RUN" -R "$GITHUB_REPOSITORY" -p 'people-*' -D "$ROOT/Saved/People"
  find "$ROOT/Saved/People" -name '*.json.gz' | sort
else
  echo "Everybody is in the repository."
fi

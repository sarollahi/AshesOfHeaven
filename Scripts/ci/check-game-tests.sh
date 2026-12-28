#!/usr/bin/env bash
set -euo pipefail

# Succeeds when the Linux test build has built the game and passed all its tests with the code of a
# commit. Waits for a build that is still running. A pull request cannot start that build itself: it
# needs a secret, which has to stay out of reach of other people's code. A push to the branch starts it.
# Usage: check-game-tests.sh <commit>. Needs GH_TOKEN, GH_REPO and the history of the commit.

COMMIT="$(git rev-parse "$1^{commit}")"
WORKFLOW=linux-build.yml
WAIT_MINUTES="${WAIT_MINUTES:-200}"

# What the build itself does not start for cannot make a difference to its result.
mapfile -t ignored < <(git show "$COMMIT:.github/workflows/$WORKFLOW" | sed -n '/^    paths-ignore:/,/^[a-z]/s/^ *- \(.*\)$/:(exclude,glob)\1/p')
same_game() { # same_game <other commit>
  git cat-file -e "$1^{commit}" 2>/dev/null && git diff --quiet "$1" "$COMMIT" -- . "${ignored[@]}"
}
tests_of() { # tests_of <run>: a run without the secret builds nothing and is green too
  gh api "repos/$GH_REPO/actions/runs/$1/jobs" --jq '[.jobs[].steps[]? | select(.name == "Run the automation tests") | .conclusion][0] // "none"'
}

end=$((SECONDS + WAIT_MINUTES * 60))
appear=$((SECONDS + ${APPEAR_MINUTES:-3} * 60))
while :; do
  waiting=""; failed=""
  while read -r run sha status conclusion; do
    same_game "$sha" || continue
    if [[ "$status" != completed ]]; then
      waiting="$run"
    elif [[ "$conclusion" == success && "$(tests_of "$run")" == success ]]; then
      echo "The game was built and all its tests passed: https://github.com/$GH_REPO/actions/runs/$run (commit ${sha:0:7})"
      exit 0
    elif [[ "$conclusion" != cancelled ]]; then
      failed="${failed:-$run}"
    fi
  done < <(gh api "repos/$GH_REPO/actions/workflows/$WORKFLOW/runs?per_page=50" --jq '.workflow_runs[] | "\(.id) \(.head_sha) \(.status) \(.conclusion)"')
  if [[ -n "$waiting" ]]; then
    ((SECONDS < end)) || { echo "::error::The Linux test build takes too long: https://github.com/$GH_REPO/actions/runs/$waiting"; exit 1; }
    echo "$(date -u +%T) The game is being built and tested: https://github.com/$GH_REPO/actions/runs/$waiting"
    sleep "${PAUSE:-60}"
  elif [[ -n "$failed" ]]; then
    echo "::error::The game could not be built or a test failed: https://github.com/$GH_REPO/actions/runs/$failed"
    exit 1
  elif ((SECONDS < appear)); then
    sleep 15
  else
    echo "::error::This code was never built and tested. Start \"Linux test build\" for its branch on the Actions page, then run this again."
    exit 1
  fi
done

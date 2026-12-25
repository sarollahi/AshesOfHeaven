#!/usr/bin/env bash
set -euo pipefail

# Deletes toolchains a GitHub-hosted runner ships with and this project never uses. They take
# most of its disk, and Unreal needs the room.
if [[ "${GITHUB_ACTIONS:-}" != "true" || "${RUNNER_ENVIRONMENT:-}" != "github-hosted" ]]; then
  echo "ERROR: this deletes system folders and only runs on a GitHub-hosted runner." >&2
  exit 2
fi

echo "Before: $(df -h --output=avail / | tail -1) free on /"
sudo rm -rf /usr/share/dotnet /usr/local/lib/android /opt/ghc /usr/local/.ghcup /usr/share/swift \
  /opt/hostedtoolcache /usr/local/share/boost /usr/local/share/powershell /usr/local/share/chromium \
  /opt/microsoft /opt/google /opt/az /usr/lib/jvm /usr/lib/google-cloud-sdk /home/linuxbrew
sudo docker image prune --all --force >/dev/null 2>&1 || true
echo "After:  $(df -h --output=avail / | tail -1) free on /"
df -h
free -h
nproc

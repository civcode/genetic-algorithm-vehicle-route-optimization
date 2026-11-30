#!/usr/bin/env bash
# Wrapper for `docker compose` on this machine: $HOME/.docker is read-only, so buildx/CLI state is
# redirected to /tmp. All docker usage in this project goes through this script.
set -euo pipefail
export BUILDX_CONFIG="${BUILDX_CONFIG:-/tmp/vrp-buildx}"
export DOCKER_CONFIG="${DOCKER_CONFIG:-/tmp/vrp-docker}"
mkdir -p "$BUILDX_CONFIG" "$DOCKER_CONFIG"
cd "$(dirname "${BASH_SOURCE[0]}")/../docker"
exec docker compose "$@"

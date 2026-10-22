#!/bin/bash
set -euo pipefail

mode=${1:---smoke}
case "$mode" in
    --smoke|--ci) ;;
    *) echo "Usage: bash $0 [--smoke|--ci]" >&2; exit 2 ;;
esac
root=$(git -C "$(dirname "$0")" rev-parse --show-toplevel)
image=openflap-combined:local
results="${root}/build/devcontainer-validation"
docker build --progress=plain \
    --build-arg "USER_UID=$(id -u)" --build-arg "USER_GID=$(id -g)" \
    -t "$image" "${root}/.devcontainer/combined"
mkdir -p "$results"
docker run --rm --init --shm-size=1g \
    --mount "type=bind,source=${root},target=/source,readonly" \
    --mount "type=bind,source=${results},target=/results" \
    "$image" bash /usr/local/share/openflap/validate-ci.sh "$mode"

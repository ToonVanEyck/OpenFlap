#!/bin/bash
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
mkdir -p .vscode
if [[ -f .vscode/settings.json ]]; then
    # Do not replace existing JSONC settings or silently leave an incompatible setup.
    if ! jq -e 'type == "object"' .vscode/settings.json > /dev/null; then
        echo "Cannot update .vscode/settings.json: expected a JSON object. Set idf.currentSetup to /home/openflap/.espressif/v5.3.1/esp-idf manually." >&2
        exit 1
    fi
else
    printf '{}\n' > .vscode/settings.json
fi
settings=$(mktemp .vscode/settings.XXXXXX)
trap 'rm -f "$settings"' EXIT
jq --arg idf "$(jq -er '.idfInstalled[0].path' /home/openflap/.espressif/tools/eim_idf.json)" \
    '.["idf.currentSetup"] = $idf | del(.["idf.espIdfPath"], .["idf.pythonBinPath"], .["idf.toolsPath"])' \
    .vscode/settings.json > "$settings"
mv "$settings" .vscode/settings.json
for config in tasks.json launch.json; do
    if [[ ! -e ".vscode/${config}" ]]; then
        cp ".devcontainer/combined/${config}" ".vscode/${config}"
    else
        echo "Keeping existing .vscode/${config}; combined templates are in .devcontainer/combined/."
    fi
done

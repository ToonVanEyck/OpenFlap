#!/bin/bash
set -eo pipefail
source /usr/local/share/openflap/environment.sh

registry=/home/openflap/.espressif/tools/eim_idf.json
jq -e '.idfInstalled | length == 1' "$registry"
jq -e '.idfSelectedId == .idfInstalled[0].id and .idfInstalled[0].status == "finished"' "$registry"
test "$(jq -er '.idfInstalled[0].path' "$registry")" = "$IDF_PATH"
test "$(jq -er '.idfInstalled[0].idfToolsPath' "$registry")" = "$IDF_TOOLS_PATH"
test "$(jq -er '.idfInstalled[0].python' "$registry")" = "${IDF_PYTHON_ENV_PATH}/bin/python"
test -w "$registry"
test -w "$IDF_PATH"
activation=$(jq -er '.idfInstalled[0].activationScript' "$registry")
test -r "$activation"
# This is the same activation interface used by the ESP-IDF extension.
bash "$activation" -e | grep '^IDF_PATH='
eim --do-not-track true list
idf.py --version
"${IDF_PYTHON_ENV_PATH}/bin/python" -m pytest --version
"${IDF_PYTHON_ENV_PATH}/bin/python" -c 'import pytest_embedded_idf, pytest_embedded_qemu, idf_build_apps'
"${IDF_PYTHON_ENV_PATH}/bin/python" "${IDF_PATH}/tools/idf_tools.py" check-python-dependencies
qemu-system-xtensa --version
arm-none-eabi-gcc --version
arm-none-eabi-gdb --version
pyocd --version
test -f /opt/unity/src/unity.c
test -s /etc/udev/rules.d/60-openocd.rules
clang-format --version | grep 'version 18\.'
codespell --version
kicad-cli version
kibot --version
gerbolyze --help > /dev/null
svg-flatten --help > /dev/null
usvg --version
chromium --version
chromedriver --version
python3 -c 'import selenium, requests_toolbelt, tqdm, tabulate'
mkdocs --version
/opt/FreeCAD/usr/bin/python -c 'import sys; sys.path.append("/opt/FreeCAD/usr/lib"); import FreeCAD, MeshPart, colorama, lxml; print("FreeCAD", FreeCAD.Version())'
echo "OpenFlap Dev container smoke checks passed."

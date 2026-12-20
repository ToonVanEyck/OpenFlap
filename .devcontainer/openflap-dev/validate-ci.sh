#!/bin/bash
set -eo pipefail
source /usr/local/share/openflap/environment.sh

mkdir -p /results
status=0
run_check() {
    local name=$1
    shift
    echo "=== ${name} ==="
    if "$@" 2>&1 | tee "/results/${name}.log"; then
        echo "PASS ${name}" | tee -a /results/summary.txt
    else
        echo "FAIL ${name}" | tee -a /results/summary.txt
        status=1
    fi
}
: > /results/summary.txt
run_check smoke bash /usr/local/share/openflap/smoke-test.sh
if [[ "${1:-}" == "--smoke" ]]; then
    exit "$status"
fi

# Clone metadata and overlay current tracked/untracked source, never host build caches.
GIT_LFS_SKIP_SMUDGE=1 git clone --no-checkout --no-hardlinks /source /tmp/OpenFlap
git -C /tmp/OpenFlap read-tree HEAD
cd /source
git ls-files --cached --others --exclude-standard -z |
    while IFS= read -r -d '' path; do
        if [[ -e "$path" || -L "$path" ]]; then
            printf '%s\0' "$path"
        fi
    done |
    tar --null --no-recursion -T - -cf - |
    tar -xf - -C /tmp/OpenFlap
cd /tmp/OpenFlap
git submodule update --init --recursive

check_workspace() {
    mkdir -p .vscode || return
    printf '{"editor.tabSize": 4, "idf.currentSetup": "/stale", "idf.pythonBinPath": "/stale"}\n' > .vscode/settings.json
    bash .devcontainer/openflap-dev/configure-workspace.sh || return
    bash .devcontainer/openflap-dev/configure-workspace.sh || return
    jq -e --arg idf "$IDF_PATH" \
        '.["idf.currentSetup"] == $idf and .["editor.tabSize"] == 4 and (has("idf.pythonBinPath") | not)' \
        .vscode/settings.json || return
    jq -e '.tasks | length > 0' .vscode/tasks.json || return
    jq -e '.configurations | length > 0' .vscode/launch.json
}

check_freecad() {
    bash ./mechanical/ci-script-freecad.sh || return
    local part
    for part in shell core short_hub long_hub flap_assembly_tool flap_assembly_guide french_cleat_mount; do
        test -s "build/mechanical/${part}.stl" || return 1
    done
}

check_flaps() {
    bash -e -o pipefail ./hardware/ci-script-flaps.sh --pcb --3d || return
    unzip -t build/flaps/flaps.zip || return
    local svg name count=0
    while IFS= read -r svg; do
        [[ "$svg" == *.svg ]] || continue
        name=$(basename "$svg" .svg)
        test -s "build/flaps/3d/${name}.stl" || return 1
        unzip -t "build/flaps/pcb/${name}.zip" || return
        count=$((count + 1))
    done < <(unzip -Z1 build/flaps/flaps.zip)
    test "$count" -gt 0
}

run_check workspace check_workspace
run_check formatting bash -e -o pipefail ./ci-script-formatting.sh --dry-run
run_check freecad check_freecad
run_check kibot bash ./hardware/ci-script-kibot.sh --dry-run
run_check flaps check_flaps
run_check docs mkdocs build --strict --site-dir build/docs-validation
run_check esp-idf bash ./software/controller/ci-script-esp.sh --build-only
run_check madelink-tests-configure cmake -S software/common/madelink -B build/madelink-tests
run_check madelink-tests-build cmake --build build/madelink-tests
run_check madelink-tests ctest --test-dir build/madelink-tests --output-on-failure --no-tests=error
run_check puya-configure cmake --toolchain "$PWD/software/module/puya_toolchain.cmake" -S software/module -B build/module
run_check puya-build cmake --build build/module
run_check puya-tests-configure cmake --toolchain "$PWD/software/module/linux_toolchain.cmake" -S software/module -B build/module-tests
run_check puya-tests-build cmake --build build/module-tests
run_check puya-tests ctest --test-dir build/module-tests --output-on-failure --no-tests=error

mkdir -p /results/artifacts/{hardware,mechanical,flaps/pcb,flaps/3d}
for directory in hardware mechanical; do
    if [[ -d "build/${directory}" ]]; then
        cp -a "build/${directory}/." "/results/artifacts/${directory}/"
    fi
done
for directory in pcb 3d; do
    if [[ -d "build/flaps/${directory}" ]]; then
        cp -a "build/flaps/${directory}/." "/results/artifacts/flaps/${directory}/"
    fi
done

exit "$status"

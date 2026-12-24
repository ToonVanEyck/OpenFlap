# Developing

This repository contains everything you need to build and develop the OpenFlap display system. To effectively develop and contribute to the project, it's important that you are familiar with the following technologies:

- VS-Code devcontainers
- ESP-IDF & FreeRTOS
- ARM Bare Metal development
- KiCad & FreeCAD

## Devcontainers 

Development and CI use the OpenFlap Dev VS Code devcontainer:

Select **OpenFlap Dev** with **Dev Containers: Reopen in Container**.
This Linux x86-64 container combines the three environments: KiCad 8/KiBot,
FreeCAD 1.0, browser-based flap generation and Gerbolyze, the ARM 12.3 toolchain,
Unity/pyOCD, ESP-IDF 5.3.1 with QEMU, formatting tools and MkDocs.

ESP-IDF is installed non-interactively by the pinned
[Espressif Installation Manager (EIM)](https://docs.espressif.com/projects/idf-im-ui/en/latest/)
as `openflap`, the same user running the ESP-IDF extension. The extension reads
EIM's generated `~/.espressif/tools/eim_idf.json` and activation script; Python
environment paths are not guessed or copied from another image. The workspace
setup selects this installation and removes obsolete legacy IDF path settings,
while preserving other settings. Existing workspace settings must be valid JSON.
Build/flash/test tasks and ESP-IDF/Cortex-Debug launch configurations are added
when absent; existing task and launch files are preserved.
CAD/Puya Python utilities live in a separate environment so they do not modify
KiCad's system Python or ESP-IDF's dependencies.
Gerbolyze uses native `usvg` and `svg-flatten` backends. The latter is pinned to
3.3.0, which fixes a concave-hole conversion hang encountered in the flap set.

The container initializes its own Bash configuration rather than binding the
host's configuration. USB devices are exposed for flashing/debugging; the
headless validator does not need privileged mode or attached hardware.
VS Code builds the container with host networking to avoid Docker bridge
download timeouts. The running container also uses host networking and runs an
mDNS resolver (Avahi), so `openflap.local` resolves from inside it. On Windows/WSL2, multicast only
reaches WSL when mirrored networking is enabled in `%UserProfile%\.wslconfig`
(run `wsl --shutdown` afterwards):

```ini
[wsl2]
networkingMode=mirrored
```

The browser-based flap CI waits for the default project and the completed ZIP
download, then verifies the archive contains the expected SVG files.

#### Validate without opening VS Code

Run from the repository on a Linux x86-64 Docker host:

```bash
# Build the image and verify installed tools, EIM registration and activation.
bash .devcontainer/openflap-dev/validate.sh --smoke

# Also execute all CI scripts and build/test Puya in a disposable checkout.
bash .devcontainer/openflap-dev/validate.sh --ci
```

The image is cached as `openflap-dev:local`. Allow ample disk space and
network access for the first build. Logs and an explicit pass/fail summary are
saved under `build/devcontainer-validation/`. Any failed check makes validation
exit nonzero; design-rule, formatting or firmware errors are not suppressed.
The CI mode overlays current non-ignored source changes onto a temporary clone
and initializes submodules, without changing source files or build caches in
your checkout. It builds the controller application but does not flash boards
or run target tests. The flap and CAD scripts can take
considerably longer than smoke checks.

GitHub Actions uses this same container for pull-request validation.
The validation workflow builds the image from the checked-out source and runs
the full CI checks. The Pages workflow builds documentation in the published
`openflap-dev` image and deploys it on pushes to `master` or when manually requested.

This validates the extension's installation-discovery and activation interface
headlessly, not VS Code's graphical UI or physical USB/debug-probe access.

## Repository Structure

This repository contains everything you need to build and develop the OpenFlap display system. The repository is structured as follows:

- `.devcontainer`: Contains the OpenFlap Dev container used for development and CI.
- `docs`: Contains the documentation for the project.
- `hardware`: Contains all the hardware (PCB) designs for the project.
- `software`: Contains all the software for the project.
- `mechanical`: Contains all the mechanical designs for the project.
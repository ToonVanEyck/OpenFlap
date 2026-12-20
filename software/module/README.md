# OpenFlap module firmware

Firmware for the OpenFlap module, targeting the Puya PY32F003 microcontroller.

Run all commands below from the repository root.

## Prerequisites

Use the OpenFlap development container, which provides the Arm toolchain, CMake, and pyOCD. Connect the module through a debug probe and verify that pyOCD detects it:

```bash
pyocd list
```

## Build

Configure and build the bootloader, application, and configuration:

```bash
cmake --toolchain "$PWD/software/module/puya_toolchain.cmake" -S software/module -B build/module
cmake --build build/module
```

The build output is written to `build/module/`.

## Flash

Erase the device and flash the complete bootloader, application, and configuration image:

```bash
cmake --build build/module --target flash_target
```

To update only the application without erasing the bootloader and configuration:

```bash
cmake --build build/module --target flash_app
```

## RTT logging

Attach pyOCD's RTT listener to the running firmware:

```bash
cmake --build build/module --target rtt
```

## Host tests

Build and run the module's host-side unit tests:

```bash
cmake --toolchain "$PWD/software/module/linux_toolchain.cmake" -S software/module -B build/module-tests
cmake --build build/module-tests
ctest --test-dir build/module-tests --output-on-failure --no-tests=error
```

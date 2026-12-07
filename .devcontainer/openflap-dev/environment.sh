#!/bin/bash

if [[ "${OPENFLAP_ENVIRONMENT_READY:-}" != 1 ]]; then
    _openflap_activation=$(jq -er '.idfInstalled[0].activationScript' /home/openflap/.espressif/tools/eim_idf.json) || return 1
    _openflap_environment=$(bash "$_openflap_activation" -e) || return 1
    while IFS='=' read -r _openflap_key _openflap_value; do
        if [[ ! "$_openflap_key" =~ ^[A-Za-z_][A-Za-z0-9_]*$ ]]; then
            echo "Invalid environment variable from EIM: ${_openflap_key}" >&2
            return 1
        fi
        if [[ "$_openflap_key" == PATH ]]; then
            export PATH="${_openflap_value}:${PATH}"
        else
            export "${_openflap_key}=${_openflap_value}"
        fi
    done <<< "$_openflap_environment"
    unset _openflap_activation _openflap_environment _openflap_key _openflap_value
    # EIM's command shims use IDF's Python; CAD scripts use the tools venv.
    export PATH="/opt/openflap-tools/bin:/usr/local/bin:/opt/gcc-arm/arm-gnu-toolchain-12.3.rel1-x86_64-arm-none-eabi/bin:${PATH}"
    export OPENFLAP_ENVIRONMENT_READY=1
fi

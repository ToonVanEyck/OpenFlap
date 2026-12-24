# syntax=docker/dockerfile:1
FROM ghcr.io/inti-cmnb/kicad_auto_full:dev_k8_1.8.3-6506638_k8.0.6_d_sid_b3.5.1@sha256:39b5e4ed7f8e6fc5838e31d0448b98edebefd3b9c08aea22dc2e17c7250d1a75

SHELL ["/bin/bash", "-o", "pipefail", "-c"]
USER root
ARG DEBIAN_FRONTEND=noninteractive
ARG USER_UID=1000
ARG USER_GID=1000
ARG IDF_VERSION=v5.3.1
ARG EIM_VERSION=0.20.1
ARG EIM_SHA256=f12e049b3d6620ca4e6d7299be0f469bd351353e854140d8fabfa8ad3264e471

RUN test "$(dpkg --print-architecture)" = amd64 && \
    apt-get update && apt-get install -y --no-install-recommends \
        avahi-daemon libnss-mdns bash-completion bison build-essential ca-certificates ccache chromium \
        chromium-driver cmake curl dfu-util figlet flex gdb-multiarch git git-lfs \
        gperf jq lcov less libbsd-dev libdbus-1-dev libffi-dev libfuse2 \
        libglib2.0-0 libnuma1 libpixman-1-0 libsdl2-dev libslirp0 libssl-dev \
        libusb-1.0-0-dev netcat-traditional ninja-build openssh-client \
        pkg-config python3-dev python3-pip python3-venv ruby-full srecord sudo \
        udev unzip wget xxd xz-utils && \
    rm -rf /var/lib/apt/lists/*

# Resolve *.local (e.g. openflap.local) via mDNS. Avahi only browses/resolves:
# publishing is disabled so the container never claims the "openflap" name.
RUN sed -i -e 's/^#\?enable-dbus=.*/enable-dbus=no/' \
        -e 's/^#\?disable-publishing=.*/disable-publishing=yes/' \
        /etc/avahi/avahi-daemon.conf && \
    grep -q '^hosts:.*mdns4_minimal' /etc/nsswitch.conf

RUN groupadd --gid "${USER_GID}" openflap && \
    useradd --uid "${USER_UID}" --gid "${USER_GID}" -m -s /bin/bash \
        -G sudo,dialout,plugdev openflap && \
    useradd -m -s /bin/bash -G sudo,openflap openflap_ci && \
    echo '%sudo ALL=(ALL) NOPASSWD: ALL' > /etc/sudoers.d/openflap && \
    chmod 0440 /etc/sudoers.d/openflap && \
    ln -s /usr/bin/gdb-multiarch /usr/local/bin/arm-none-eabi-gdb

ENV HOME=/home/openflap \
    USER=openflap \
    LANG=C.UTF-8 \
    LC_ALL=C.UTF-8 \
    QT_QPA_PLATFORM=offscreen \
    OPENFLAP_DEVCONTAINER=openflap-dev

# Keep CAD automation separate from both Debian's KiCad Python and IDF's venv.
RUN python3 -m venv --system-site-packages /opt/openflap-tools && \
    /opt/openflap-tools/bin/pip install --no-cache-dir \
        clang-format==18.1.8 codespell==2.4.1 pyocd==0.36.0 \
        gerbolyze==3.1.9 'svg-flatten-wasi[resvg-wasi]==3.1.9' resvg-wasi==0.31.0 \
        selenium==4.27.1 requests requests_toolbelt tqdm tabulate \
        mkdocs mkdocs-material mkdocs-same-dir mkdocs-glightbox

RUN curl -fsSL https://github.com/FreeCAD/FreeCAD/releases/download/1.0.0/FreeCAD_1.0.0-conda-Linux-x86_64-py311.AppImage \
        -o /tmp/freecad.AppImage && \
    chmod +x /tmp/freecad.AppImage && cd /tmp && \
    ./freecad.AppImage --appimage-extract > /dev/null && \
    mv squashfs-root /opt/FreeCAD && rm /tmp/freecad.AppImage && \
    /opt/FreeCAD/usr/bin/python -m pip install --no-cache-dir colorama lxml

ENV KICAD8_SYMBOL_DIR=/usr/share/kicad/symbols \
    KICAD8_FOOTPRINT_DIR=/usr/share/kicad/footprints \
    KICAD8_3DMODEL_DIR=/usr/share/kicad/3dmodels \
    KICAD8_3RD_PARTY=/home/openflap/.local/share/kicad/8.0/3rdparty
RUN mkdir /tmp/espressif-libraries && cd /tmp/espressif-libraries && \
    curl -fsSL https://github.com/espressif/kicad-libraries/releases/download/3.0.1/espressif-kicad-addon.zip -o libraries.zip && \
    unzip -q libraries.zip && \
    for kind in footprints symbols 3dmodels; do \
        mkdir -p "${KICAD8_3RD_PARTY}/${kind}/com_github_espressif_kicad-libraries"; \
        cp -r "${kind}/." "${KICAD8_3RD_PARTY}/${kind}/com_github_espressif_kicad-libraries/"; \
    done && \
    find "${KICAD8_3RD_PARTY}/3dmodels" -name '*.wrl' -delete && \
    sed -i '$i \ \ (lib (name "PCM_Espressif")(type "KiCad")(uri ${KICAD8_3RD_PARTY}/symbols/com_github_espressif_kicad-libraries/Espressif.kicad_sym)(options "")(descr "Espressif symbols"))' /usr/share/kicad/template/sym-lib-table && \
    sed -i '$i \ \ (lib (name "PCM_Espressif")(type "KiCad")(uri ${KICAD8_3RD_PARTY}/footprints/com_github_espressif_kicad-libraries/Espressif.pretty)(options "")(descr "Espressif footprints"))' /usr/share/kicad/template/fp-lib-table && \
    rm -r /tmp/espressif-libraries

RUN mkdir -p /opt/gcc-arm && \
    curl -fsSL https://developer.arm.com/-/media/Files/downloads/gnu/12.3.rel1/binrel/arm-gnu-toolchain-12.3.rel1-x86_64-arm-none-eabi.tar.xz \
        -o /tmp/arm.tar.xz && \
    tar -xf /tmp/arm.tar.xz -C /opt/gcc-arm && rm /tmp/arm.tar.xz && \
    git clone --depth 1 --branch v2.6.1 https://github.com/ThrowTheSwitch/Unity.git /opt/unity

RUN curl -fsSL "https://github.com/espressif/idf-im-ui/releases/download/v${EIM_VERSION}/eim-cli-linux-x64.zip" -o /tmp/eim.zip && \
    echo "${EIM_SHA256}  /tmp/eim.zip" | sha256sum -c - && \
    unzip -q /tmp/eim.zip -d /tmp/eim && \
    install "$(find /tmp/eim -type f -name eim)" /usr/local/bin/eim && \
    rm -r /tmp/eim /tmp/eim.zip && \
    chown -R openflap:openflap /home/openflap

USER openflap
WORKDIR /home/openflap
COPY eim.toml /tmp/eim.toml
# EIM must run as the same user as the extension, not root.
RUN eim --do-not-track true --log-file /tmp/eim-install.log install \
        --config /tmp/eim.toml \
        --non-interactive true --idf-versions "${IDF_VERSION}" \
        --path /home/openflap/.espressif --esp-idf-json-path /home/openflap/.espressif/tools \
        --target esp32 --idf-features ci,pytest --cleanup true \
        --skip-components-download true --pypi-mirror https://pypi.org/simple && \
    eim --do-not-track true select "${IDF_VERSION}" && \
    jq -er '.idfInstalled | length == 1' /home/openflap/.espressif/tools/eim_idf.json && \
    rm /tmp/eim-install.log

USER root
RUN git clone --recursive --depth 1 --branch v3.3.0 https://github.com/jaseg/gerbolyze.git /tmp/gerbolyze && \
    make -C /tmp/gerbolyze/svg-flatten -j2 CXX=g++ build/svg-flatten && \
    install /tmp/gerbolyze/svg-flatten/build/svg-flatten /usr/local/bin/svg-flatten && \
    rm -r /tmp/gerbolyze && \
    curl -fsSL https://github.com/linebender/resvg/releases/download/v0.31.0/usvg-linux-x86_64.tar.gz -o /tmp/usvg.tar.gz && \
    tar -xzf /tmp/usvg.tar.gz -C /usr/local/bin usvg && rm /tmp/usvg.tar.gz
ENV SVG_FLATTEN=/usr/local/bin/svg-flatten
COPY entrypoint.sh environment.sh smoke-test.sh validate-ci.sh /usr/local/share/openflap/
RUN chmod +x /usr/local/share/openflap/*.sh && \
    install "$(find /home/openflap/.espressif/tools/openocd-esp32 -name 60-openocd.rules)" /etc/udev/rules.d/60-openocd.rules && \
    printf '\nsource /usr/local/share/openflap/environment.sh\n' >> /etc/bash.bashrc
USER openflap

ENTRYPOINT ["/usr/local/share/openflap/entrypoint.sh"]
CMD ["sleep", "infinity"]

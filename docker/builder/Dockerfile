# The image that builds Ichor apps for Linux, Windows, macOS, Android and the web. From the root:
#
#   docker build --platform linux/amd64 -f docker/builder/Dockerfile -t ichor-builder .
#
# It has open-source tools only. The SDKs of Apple, Google and Microsoft may not be passed on, so
# they must never get into a layer of it: `ichor-sdk` fetches two of them into /sdks for the person
# who accepts their terms.
FROM ubuntu:24.04 AS tools
ENV DEBIAN_FRONTEND=noninteractive
RUN apt-get update -qq \
 && apt-get install -yqq --no-install-recommends ca-certificates curl dpkg-dev git nsis unzip zip xz-utils python3 openjdk-17-jre-headless \
      clang-19 lld-19 llvm-19 libclang-rt-19-dev pkg-config libwayland-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev \
      libxkbcommon-dev libxcb1-dev libxcb-randr0-dev libdbus-1-dev libcurl4t64 mesa-vulkan-drivers xvfb xauth fonts-dejavu-core \
 && rm -rf /var/lib/apt/lists/*

# Each version has the checksum of its download.
ARG BLOOD=0.0.28
ARG BLOOD_SHA256=6722f48ec0407017595c0539682077132385607710f1657e3766884a6483365b
ARG WGPU=29.0.1.1
ARG WGPU_SHA256=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a
ARG XWIN=0.10.0
ARG XWIN_SHA256=d870eb4b2f390878af6da1ccd3cf321d22fcb72720984853b4be732ae597fc88
ARG RCODESIGN=0.29.0
ARG RCODESIGN_SHA256=dbe85cedd8ee4217b64e9a0e4c2aef92ab8bcaaa41f20bde99781ff02e600002
RUN set -eu; cd /tmp; \
    get() { curl --retry 5 --retry-all-errors -fsSLo "$1" "$2"; echo "$3  $1" | sha256sum -c; }; \
    get blood.tgz "https://github.com/anomalyco/blood/releases/download/v$BLOOD/blood-$BLOOD-linux-x86_64.tar.gz" "$BLOOD_SHA256"; \
    get wgpu.zip "https://github.com/gfx-rs/wgpu-native/releases/download/v$WGPU/wgpu-linux-x86_64-release.zip" "$WGPU_SHA256"; \
    get xwin.tgz "https://github.com/Jake-Shadle/xwin/releases/download/$XWIN/xwin-$XWIN-x86_64-unknown-linux-musl.tar.gz" "$XWIN_SHA256"; \
    get rcodesign.tgz "https://github.com/indygreg/apple-platform-rs/releases/download/apple-codesign%2F$RCODESIGN/apple-codesign-$RCODESIGN-x86_64-unknown-linux-musl.tar.gz" "$RCODESIGN_SHA256"; \
    mkdir /opt/blood /opt/xwin /opt/rcodesign; \
    tar -xzf blood.tgz -C /opt/blood; \
    unzip -q wgpu.zip -d /usr/local; ldconfig; \
    tar -xzf xwin.tgz -C /opt/xwin --strip-components=1; \
    tar -xzf rcodesign.tgz -C /opt/rcodesign --strip-components=1; \
    ln -s "$(dirname "$(find /opt/blood -name blood -type f | head -1)")" /opt/blood-bin; \
    rm *.tgz *.zip

COPY docker/builder/ichor-sdk /usr/local/bin/ichor-sdk
# Anyone may write here, so that `docker run --user` works.
RUN mkdir -p /sdks /app /home/ichor/.cache /home/ichor/.android \
 && ln -s /sdks/android/debug.keystore /home/ichor/.android/debug.keystore \
 && chmod 1777 /sdks /app /home/ichor /home/ichor/.cache /home/ichor/.android \
 && git config --system --add safe.directory '*'
ENV HOME=/home/ichor \
    PATH=/opt/blood-bin:/opt/xwin:/opt/rcodesign:/usr/lib/llvm-19/bin:/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin \
    ANDROID_HOME=/sdks/android ICHOR_WINDOWS_SDK=/sdks/windows ICHOR_MACOS_SDK=/sdks/macos
WORKDIR /app

FROM tools AS cli
COPY . /src
RUN cd /src && blood build ichor.cli.main --release -o /ichor

FROM tools
LABEL org.opencontainers.image.title="Ichor builder" \
      org.opencontainers.image.description="Builds Ichor apps for Linux, Windows, macOS, Android and the web" \
      org.opencontainers.image.documentation="https://ichor-framework.com/docs/platforms/docker"
COPY --from=cli /ichor /usr/local/bin/ichor
COPY LICENSE-APACHE-2.0 LICENSE-MIT NOTICE.md /usr/share/doc/ichor/
CMD ["ichor", "help"]

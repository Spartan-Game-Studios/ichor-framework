#!/busybox/sh
# Builds, tries and publishes the builder image, for workflows/image.yml.
#
# Only for Kaniko's own container. Kaniko needs no Docker and no extra rights, because it runs the
# Dockerfile right there: it replaces every file of the container, and leaves those of the image.
set -eu
image=/kaniko/ichor-builder.tar
version=$(sed -nE 's/^const VERSION: str = "(.*)"$/\1/p' packages/cli/main.blood)
test -n "$version"

build() {
    /kaniko/executor --context "dir://$PWD" --dockerfile docker/builder/Dockerfile --custom-platform linux/amd64 \
        --label "org.opencontainers.image.version=$version" --label "org.opencontainers.image.revision=$GITHUB_SHA" \
        --no-push --tar-path "$image" --destination "ichor-builder:$version"
}

# Sends image files to a registry, and unpacks them.
get_crane() {
    /usr/bin/curl --retry 5 --retry-all-errors -fsSLo /kaniko/crane.tgz "https://github.com/google/go-containerregistry/releases/download/v$CRANE/go-containerregistry_Linux_x86_64.tar.gz"
    echo "$CRANE_SHA256  /kaniko/crane.tgz" | /usr/bin/sha256sum -c
    tar -xzf /kaniko/crane.tgz -C /kaniko crane
}

# `try` uses the files that Kaniko left here, so they must be the ones in the image file.
compare() {
    rm -rf /kaniko/root && mkdir /kaniko/root
    /kaniko/crane export - - < "$image" | /usr/bin/tar -xpf - --numeric-owner -C /kaniko/root
    for d in usr opt etc home sdks app; do
        for root in "" /kaniko/root; do
            (cd "$root/$d" && /usr/bin/find . -xdev ! -path ./hosts ! -path ./hostname ! -path ./resolv.conf ! -path ./mtab -printf '%P %y %m %U:%G %l\n' | LC_ALL=C /usr/bin/sort) > "/kaniko/list${root:+-image}"
        done
        /usr/bin/diff /kaniko/list /kaniko/list-image || { echo "/$d is not the same in the image"; exit 1; }
        /usr/bin/diff -rq --no-dereference -x hosts -x hostname -x resolv.conf -x mtab "/$d" "/kaniko/root/$d" || { echo "/$d is not the same in the image"; exit 1; }
        echo "/$d is the same in the image: $(/usr/bin/wc -l < /kaniko/list) files"
    done
    rm -rf /kaniko/root
}

# The files of the image are in place now. This adds the environment that it sets.
try() {
    tar -xOf "$image" manifest.json > /kaniko/manifest.json
    config=$(/usr/bin/python3 -c 'import json; print(json.load(open("/kaniko/manifest.json"))[0]["Config"])')
    tar -xOf "$image" "$config" > /kaniko/config.json
    found=$(/usr/bin/find / -xdev \( -name '*.tbd' -o -name 'MacOSX*.sdk' -o -name android.jar -o -iname 'kernel32*.lib' -o -iname windows.h \) 2> /dev/null || true)
    test -z "$found" || { echo "these may not be in the image: $found"; exit 1; }
    # The release may not be on GitHub yet, so the new app gets Ichor from a copy.
    rm -rf /kaniko/ichor && mkdir /kaniko/ichor
    tar -cf - --exclude ./.git . | tar -xf - -C /kaniko/ichor
    chmod 755 /kaniko && chmod -R a+rX /kaniko/ichor
    cat > /kaniko/try.sh <<'TRY'
set -eu
cd /kaniko/ichor && git init -q && git add . && git -c user.name=ci -c user.email=ci@example.invalid commit -qm ci && git tag "v$1"
chown -R 1000:1000 /kaniko/ichor # Git reads no repository of somebody else.
test -w /sdks && git config --system safe.directory > /dev/null
cd /app
setpriv --reuid 1000 --regid 1000 --clear-groups env ICHOR_SOURCE=/kaniko/ichor BLOOD_PKG_ALLOW_LOCAL=1 sh -eu -c '
    ichor new trial; cd trial; blood pkg lock
    ichor build linux; ichor build web
    test -s target/ichor/web/surface.wasm'
TRY
    /usr/bin/python3 - "$version" <<'PY'
import json, os, sys
env = dict(e.split("=", 1) for e in json.load(open("/kaniko/config.json"))["config"]["Env"])
os.execve("/bin/sh", ["sh", "/kaniko/try.sh", sys.argv[1]], env)
PY
}

# Kaniko never sees the token: another tool sends the file it made.
publish() {
    test "$GITHUB_REF" = "refs/tags/v$version" || { echo "$GITHUB_REF is not v$version"; exit 1; }
    test -n "${TOKEN:-}" || { echo "the secret DOCKERHUB_TOKEN is not set"; exit 1; }
    export DOCKER_CONFIG=/kaniko/login SSL_CERT_FILE=/etc/ssl/certs/ca-certificates.crt
    trap 'rm -rf /kaniko/login' EXIT
    printf %s "$TOKEN" | /kaniko/crane auth login index.docker.io -u "$IMAGE_USER" --password-stdin
    unset TOKEN
    /kaniko/crane push "$image" "$IMAGE:$version"
    case "$version" in *-*) ;; *) /kaniko/crane tag "$IMAGE:$version" latest;; esac
}

case "$1" in
    build) build; get_crane; compare; try;;
    publish) publish;;
esac

#!/usr/bin/env bash
# Runs only inside disposable distribution containers. No desktop or user profile is mounted.
set -euo pipefail
mode=${1:?build or test}
version=${2:?version}
[[ $version =~ ^[0-9]+\.[0-9]+\.[0-9]+$ && $(uname -m) == x86_64 && -f /.dockerenv ]]
# shellcheck disable=SC1091
source /etc/os-release
export LANG=C.UTF-8 DEBIAN_FRONTEND=noninteractive
id=org.cosmos.Monitor
launcher="/usr/share/applications/$id.desktop"
icon="/usr/share/icons/hicolor/256x256/apps/$id.png"
stage=/tmp/cosmos-stage
case "$ID" in
    arch) file="cosmos-$version-1-x86_64.pkg.tar.zst" ;;
    ubuntu)
        [[ $VERSION_ID == 26.04 ]]
        file="cosmos_${version}-1ubuntu26.04_amd64.deb" ;;
    fedora)
        [[ $VERSION_ID == 43 || $VERSION_ID == 44 ]]
        file="cosmos-$version-1.fc$VERSION_ID.x86_64.rpm" ;;
    *) exit 1 ;;
esac

if [[ $mode == test ]]; then
    # Start from the base image again. Build dependencies must not mask missing runtime libraries.
    case "$ID" in
        arch)
            pacman -Syu --noconfirm
            pacman -U --noconfirm "/input/$file"
            test "$(pacman -Q cosmos)" = "cosmos $version-1" ;;
        ubuntu)
            apt-get update
            apt-get install -y --no-install-recommends "/input/$file"
            test "$(dpkg-query -W -f='${Version}' cosmos)" = "$version-1ubuntu26.04" ;;
        fedora)
            dnf install -y "/input/$file"
            test "$(rpm -q cosmos)" = "${file%.rpm}" ;;
    esac
    test "$(cosmos --version)" = "COSMOS $version"
    grep -Fxq 'Exec=/usr/bin/cosmos' "$launcher"
    grep -Fxq 'X-GNOME-UsesNotifications=true' "$launcher"
    test "$(sed -n 's/^Icon=//p' "$launcher")" = "$icon"
    # Tests run as root. Check desktop users can read the file and verify the 256×256 PNG header.
    [[ -f $icon && -r $icon && $(stat -c %a "$icon") == 644 ]]
    test "$(od -An -N24 -tx1 "$icon" | tr -d '[:space:]')" = 89504e470d0a1a0a0000000d494844520000010000000100
    test -s "/usr/share/mime/packages/$id.xml"
    test -s /usr/share/licenses/cosmos/LICENSE
    test -s /usr/share/licenses/cosmos/font-notices.txt
    mkdir -p /tmp/render/preview
    cd /tmp/render
    cosmos --preview
    test -s preview/overview.png
    test -s preview/security-report.png
    grep -aqF 'UPX!' /usr/bin/cosmos
    case "$ID" in
        arch) pacman -R --noconfirm cosmos ;;
        ubuntu) apt-get remove -y cosmos ;;
        fedora) dnf remove -y --noautoremove cosmos ;;
    esac
    test ! -e /usr/bin/cosmos
    test ! -e "$launcher"
    test ! -e "$icon"
    test ! -e "/usr/share/mime/packages/$id.xml"
    exit 0
fi

[[ $mode == build ]]
case "$ID" in
    arch)
        pacman -Syu --needed --noconfirm base-devel wayland wayland-protocols libxkbcommon cairo \
            pango freetype2 systemd openssl python shared-mime-info desktop-file-utils ;;
    ubuntu)
        apt-get update
        apt-get install -y --no-install-recommends build-essential dpkg-dev pkg-config libsystemd-dev \
            libwayland-dev wayland-protocols libxkbcommon-dev libcairo2-dev libpango1.0-dev \
            libfreetype-dev libssl-dev python3 shared-mime-info desktop-file-utils ;;
    fedora)
        dnf install -y gcc-c++ make tar gzip pkgconf-pkg-config rpm-build redhat-rpm-config \
            wayland-devel wayland-protocols-devel libxkbcommon-devel cairo-devel pango-devel \
            freetype-devel systemd-devel openssl-devel python3 shared-mime-info desktop-file-utils ;;
esac

cd /tmp
tar -xzf "/input/cosmos-$version-source.tar.gz"
cd "cosmos-$version"
native=prototypes/native
make -C "$native" -j2 all
exe=$native/dist/cosmos
test "$("$exe" --version)" = "COSMOS $version"
python3 -B .github/scripts/release.py --linux "$exe" --tag "v$version"
install -Dm755 "$exe" "$stage/usr/bin/cosmos"
install -d "$stage/usr/share/licenses/cosmos"
install -m644 LICENSE "$native"/art/fonts/*.txt "$stage/usr/share/licenses/cosmos/"
# Generate the same icon, MIME definition and launcher as the portable build.
# Copy only the three owned files. The desktop manages its own caches.
XDG_DATA_HOME=/tmp/xdg "$exe" --install-desktop
for path in "applications/$id.desktop" "icons/hicolor/256x256/apps/$id.png" "mime/packages/$id.xml"; do
    install -Dm644 "/tmp/xdg/$path" "$stage/usr/share/$path"
done
entry="$stage$launcher"
# Resolve the packaged icon even when the panel's icon theme cache predates the install.
sed -i -e '/^X-COSMOS-Managed=/d' -e 's|^Exec=.*|Exec=/usr/bin/cosmos|' \
    -e "s|^Icon=.*|Icon=$icon|" "$entry"
desktop-file-validate "$entry"

# Extract shared library requirements before packing removes the ELF sections.
compress_executable() {
    /upx --best --lzma "$stage/usr/bin/cosmos"
    /upx -t "$stage/usr/bin/cosmos"
    test "$("$stage/usr/bin/cosmos" --version)" = "COSMOS $version"
}

case "$ID" in
    arch)
        compress_executable
        useradd -m builder
        install -d -o builder /tmp/pkg
        sed "s/@VERSION@/$version/g" packaging/PKGBUILD.in > /tmp/pkg/PKGBUILD
        cd /tmp/pkg
        runuser -u builder -- env PKGEXT=.pkg.tar.zst PACKAGER="KYAU Labs <git@kyaulabs.com>" \
            makepkg --nodeps --noconfirm
        install -m644 "$file" "/output/$file" ;;
    ubuntu)
        install -d "$stage/DEBIAN" debian "$stage/usr/share/doc/cosmos"
        cat LICENSE "$native/art/fonts/font-notices.txt" > "$stage/usr/share/doc/cosmos/copyright"
        cat > debian/control <<'CONTROL'
Source: cosmos
Maintainer: KYAU Labs <git@kyaulabs.com>

Package: cosmos
Architecture: amd64
Description: Desktop monitor for Arch Linux and Debian servers over SSH
CONTROL
        deps=$(dpkg-shlibdeps -O -e"$stage/usr/bin/cosmos")
        [[ $deps == shlibs:Depends=* ]]
        compress_executable
        cat > "$stage/DEBIAN/control" <<CONTROL
Package: cosmos
Version: $version-1ubuntu26.04
Architecture: amd64
Section: net
Priority: optional
Installed-Size: $(du -sk "$stage/usr" | cut -f1)
Maintainer: KYAU Labs <git@kyaulabs.com>
Homepage: https://github.com/kyaulabs/cosmos
Depends: ${deps#shlibs:Depends=}, systemd, openssh-client, fish, shared-mime-info, hicolor-icon-theme
Description: Desktop monitor for Arch Linux and Debian servers over SSH
 Check systemd services, kernel versions and package updates from GNOME or Plasma.
CONTROL
        dpkg-deb --root-owner-group --build "$stage" "/output/$file" ;;
    fedora)
        "$(rpm --eval '%{_rpmconfigdir}')/elfdeps" --requires "$stage/usr/bin/cosmos" |
            LC_ALL=C sort -u | sed 's/^/Requires: /' > /tmp/cosmos-deps
        grep -q 'libwayland-client' /tmp/cosmos-deps
        compress_executable
        sed -e "s/@VERSION@/$version/g" -e '/^ExclusiveArch:/r /tmp/cosmos-deps' \
            packaging/cosmos.spec.in > /tmp/cosmos.spec
        rpmbuild -bb --define "_topdir /tmp/rpmbuild" --define "_buildhost localhost" /tmp/cosmos.spec
        install -m644 "/tmp/rpmbuild/RPMS/x86_64/$file" "/output/$file" ;;
esac
test -s "/output/$file"

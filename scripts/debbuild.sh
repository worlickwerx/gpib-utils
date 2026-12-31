#!/bin/sh
# Build binary .debs from the current working tree (uncommitted changes
# included) into debbuild/.  Run via "make deb", or directly if the tree
# has not been configured.
#
# Version:  <last tag, or 0.0>+<commits since>.g<sha>[.dirty<UTC timestamp>]
# so every build installs as an upgrade over the one before it.
set -e

die() { echo "debbuild: $*" >&2; exit 1; }

cd "$(dirname "$0")/.."
name=gpib-utils

[ -e .git ] || die "packages can only be built from a git clone"
command -v dpkg-buildpackage >/dev/null || die "dpkg-buildpackage not found"
dpkg-checkbuilddeps debian/control ||
	die "install the build dependencies: sudo apt build-dep ./"

# Changelog identity: the package's maintainer (debian/control), not
# whoever made the commits; DEBFULLNAME and DEBEMAIL override it.
maintainer=$(sed -n 's/^Maintainer: *//p' debian/control | head -n 1)
fullname=${DEBFULLNAME:-${maintainer% <*}}
email=${DEBEMAIL:-$(printf '%s\n' "$maintainer" | sed -n 's/.*<\(.*\)>.*/\1/p')}
if [ -z "$fullname" ] || [ -z "$email" ]; then
	die "no Maintainer: Name <email> in debian/control"
fi

tag=$(git describe --tags --abbrev=0 2>/dev/null || true)
if [ -n "$tag" ]; then
	base=${tag#v}
	count=$(git rev-list --count "$tag..HEAD")
else
	base=0.0
	count=$(git rev-list --count HEAD)
fi
sha=$(git rev-parse --short HEAD)
version="$base+$count.g$sha"
if [ -n "$(git status --porcelain)" ]; then
	version="$version.dirty$(date -u +%Y%m%d%H%M%S)"
fi

# Copy tracked and untracked (not ignored) files, skipping deleted ones.
tree=debbuild/$name-$version
rm -rf debbuild
mkdir -p "$tree"
git ls-files -co --exclude-standard |
	while IFS= read -r f; do [ -e "$f" ] && printf '%s\n' "$f"; done |
	tar -cf - -T - | tar -C "$tree" -xf -

cat >"$tree/debian/changelog" <<EOF
$name ($version) unstable; urgency=low

  * Built from the working tree at $sha.

 -- $fullname <$email>  $(date -R)
EOF

(cd "$tree" && dpkg-buildpackage -b -us -uc) || die "dpkg-buildpackage failed"

echo
for deb in debbuild/*.deb; do echo "debbuild: built $deb"; done
arch=$(dpkg --print-architecture)
echo "debbuild: install with: sudo apt install" \
	"./debbuild/gpib-utils_${version}_$arch.deb" \
	"./debbuild/libvxi11-0_${version}_$arch.deb"

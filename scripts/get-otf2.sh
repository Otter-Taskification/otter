#! /usr/bin/env bash

set -euo pipefail

help()
{
    echo "Install OTF2 in the project tree for easy development"
    echo ""
}

usage()
{
    cat << EOF
usage: $1 [--list|-l] <otf2-version> [<dest-path>]

    --list, -l:  List the URLs used to fetch each source version

examples:

> $1 2.3 build-otf2

<dest-path> defaults to ./build-otf2
EOF
}

get_version_url()
{
    if ! grep "^${1}@" "${2}" | cut -d@ -f2; then
        echo "no url found for version ${1}" >&2
        return 1
    fi
    return 0
}

GIT_ROOT="$(git rev-parse --show-toplevel)"

[[ -z "${GIT_ROOT}" ]] && exit 1

URLFILE="${GIT_ROOT}/.github/ci/static/otf2-urls"

while (( $# > 0 )); do
    if [[ $1 == -- ]]; then
        shift; break
    fi
    if [[ ! $1 == -* ]]; then
        break
    fi
    case "$1" in
        --help|-h)
            help && usage "$0" && exit 0
        ;;
        --list|-l)
            cut -d '@' -f 1 "${URLFILE}"
            exit $?
        ;;
        --url|-u)
            show_url=y; shift
        ;;
        *) echo "unknown option: $1" >&2
            usage "$0" >&2
            exit 1
        ;;
    esac
done

VERSION="${1:-}"
OTF2_INSTALL_PREFIX="$(realpath "${2:-${GIT_ROOT}/build-otf2}")/${VERSION}"

if [[ -z "$VERSION" ]]; then
    echo "missing argument: otf2 version" >&2
    usage "$0" >&2
    exit 2
fi

if [[ "${show_url:-n}" == 'y' ]]; then
    get_version_url "${VERSION}" "${URLFILE}"
    exit $? 
fi

OTF2_URL="$(get_version_url "${VERSION}" "${URLFILE}")"
OTF2_TAR="${OTF2_URL##*/}"
BUILDDIR="$(mktemp -d ${TMP:-/tmp}/build-otf2-${VERSION}-XXXXXX)"
cd "$BUILDDIR" && echo "working in: $PWD"
wget "${OTF2_URL}"
tar -xzf "$OTF2_TAR"
rm "$OTF2_TAR"
OTF2_SRCDIR="${OTF2_TAR%.tar.gz}"
cd "$OTF2_SRCDIR" && echo "working in: $PWD"
PYTHON=: ./configure --prefix="${OTF2_INSTALL_PREFIX}" --enable-static --disable-shared
make
make install


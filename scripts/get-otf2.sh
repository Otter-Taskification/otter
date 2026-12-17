#! /usr/bin/env bash

set -euo pipefail

help()
{
    echo "Download, build and install OTF2 in the project tree for easy development"
    echo ""
}

usage()
{
    cat << EOF
usage: $1 [options] <otf2-version> [<dest-path>]

By default, downloads and extracts the OTF2 source into a temporary directory
and stops.

    --help, -h:  Show this help message
    --list, -l:  List available OTF2 versions
    --url, -u:   Print the download URL for <otf2-version> and exit
    --build:     Configure and build OTF2 after extracting
    --install:   Build and install OTF2 into <dest-path>/<otf2-version> (implies --build)
    --debug:     Configure OTF2 with --enable-debug and install into <dest-path>/<otf2-version>-debug

examples:

> $1 2.3
> $1 --build 2.3
> $1 --install 2.3 build-otf2
> $1 --install --debug 3.2 build-otf2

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

show_url=n
do_build=n
do_install=n
do_debug=n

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
        --build)
            do_build=y; shift
        ;;
        --install)
            do_build=y
            do_install=y
            shift
        ;;
        --debug)
            do_debug=y; shift
        ;;
        *) echo "unknown option: $1" >&2
            usage "$0" >&2
            exit 1
        ;;
    esac
done

VERSION="${1:-}"
INSTALL_SUFFIX="${VERSION}"
if [[ "${do_debug}" == 'y' ]]; then
    INSTALL_SUFFIX="${VERSION}-debug"
fi
OTF2_INSTALL_PREFIX="$(realpath "${2:-${GIT_ROOT}/build-otf2}")/${INSTALL_SUFFIX}"

if [[ -z "$VERSION" ]]; then
    echo "missing argument: otf2 version" >&2
    usage "$0" >&2
    exit 2
fi

if [[ "${show_url}" == 'y' ]]; then
    get_version_url "${VERSION}" "${URLFILE}"
    exit $?
fi

OTF2_URL="$(get_version_url "${VERSION}" "${URLFILE}")"
OTF2_TAR="${OTF2_URL##*/}"
BUILDDIR="$(mktemp -d "${TMP:-/tmp}/build-otf2-${VERSION}-XXXXXX")"
cd "$BUILDDIR" && echo "working in: $PWD"
wget "${OTF2_URL}"
tar --no-same-owner -xzf "$OTF2_TAR"
rm "$OTF2_TAR"
OTF2_SRCDIR="${OTF2_TAR%.tar.gz}"
cd "$OTF2_SRCDIR" && echo "extracted source in: $PWD"

if [[ "${do_build}" == 'y' ]]; then
    configure_flags=(--prefix="${OTF2_INSTALL_PREFIX}" --enable-static --disable-shared)
    if [[ "${do_debug}" == 'y' ]]; then
        configure_flags+=(--enable-debug)
    fi
    PYTHON=: ./configure "${configure_flags[@]}"
    make -j"$(nproc)"
fi

if [[ "${do_install}" == 'y' ]]; then
    make install
    echo "installed OTF2 ${VERSION} to: ${OTF2_INSTALL_PREFIX}"
fi


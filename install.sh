#!/usr/bin/env bash
# Music Box installer for macOS and Linux.
#
#   Install or update:
#     /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/akhatmullin/music-box/main/install.sh)"
#
#   Uninstall:
#     /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/akhatmullin/music-box/main/install.sh)" -- --uninstall
#
# Where it goes (no sudo needed):
#   macOS   ~/Applications/Music Box/      the app and its tracks (visible in Finder)
#           ~/.local/bin/music-box          the command (a link to the app)
#   Linux   ~/.local/bin/music-box          the app itself
#           ~/.local/share/music-box/midi  its tracks
# With --prefix <dir>, any system uses the Linux layout under <dir>.

set -euo pipefail

REPO="akhatmullin/music-box"

# Everything lives in main() so a partially downloaded script never runs.
main() {
    local prefix="${MUSIC_BOX_PREFIX:-}"
    local tag="" action="install" from_source=0

    while [ $# -gt 0 ]; do
        case "$1" in
            --uninstall)   action="uninstall" ;;
            --from-source) from_source=1 ;;
            --version)     shift; tag="${1:-}"; [ -n "$tag" ] || die "--version needs a tag, e.g. v1.2.0" ;;
            --prefix)      shift; prefix="${1:-}"; [ -n "$prefix" ] || die "--prefix needs a directory" ;;
            -h|--help)     usage; exit 0 ;;
            --)            ;;
            *)             die "unknown option: $1 (try --help)" ;;
        esac
        shift
    done

    # LAYOUT=bundle:   app folder (binary + midi/) and a `music-box` link to it
    # LAYOUT=standard: binary is <prefix>/bin/music-box, tracks in <prefix>/share/music-box
    if [ -z "$prefix" ] && [ "$(uname -s)" = Darwin ]; then
        LAYOUT=bundle
        APP_DIR="$HOME/Applications/Music Box"
        APP_BIN="$APP_DIR/music-box"
        BIN_DIR="$HOME/.local/bin"
        DATA_DIR=""
        WHERE="$APP_DIR"
    else
        LAYOUT=standard
        prefix="${prefix:-$HOME/.local}"
        case "$prefix" in /*) ;; *) prefix="$PWD/$prefix" ;; esac
        BIN_DIR="$prefix/bin"
        APP_BIN="$BIN_DIR/music-box"
        DATA_DIR="$prefix/share/music-box"
        APP_DIR=""
        WHERE="$prefix"
    fi
    CMD="$BIN_DIR/music-box"

    if [ "$action" = "uninstall" ]; then
        uninstall
    else
        install "$tag" "$from_source"
    fi
}

usage() {
    cat <<'EOF'
Music Box installer for macOS and Linux.

Usage: install.sh [--uninstall] [--version <tag>] [--from-source] [--prefix <dir>]

  (no options)       install Music Box, or update it to the latest release
  --uninstall        remove Music Box
  --version <tag>    install a specific release, e.g. v1.2.0
  --from-source      build from source instead of downloading a prebuilt binary
  --prefix <dir>     install under <dir>/bin and <dir>/share/music-box
                     (also settable as $MUSIC_BOX_PREFIX)

Default locations (no sudo needed):
  macOS  ~/Applications/Music Box/   app and tracks, plus the command ~/.local/bin/music-box
  Linux  ~/.local/bin/music-box       app, with tracks in ~/.local/share/music-box/midi
EOF
}

# ── output helpers ────────────────────────────────────────────────────────────
if [ -t 1 ]; then
    BOLD=$'\033[1m'; BLUE=$'\033[34m'; GREEN=$'\033[32m'; RED=$'\033[31m'; RESET=$'\033[0m'
else
    BOLD=""; BLUE=""; GREEN=""; RED=""; RESET=""
fi
step() { printf '%s==>%s %s%s%s\n' "$BLUE" "$RESET" "$BOLD" "$*" "$RESET"; }
ok()   { printf '%s✔%s %s\n' "$GREEN" "$RESET" "$*"; }
err()  { printf '%sError:%s %s\n' "$RED" "$RESET" "$*" >&2; }
die()  { err "$*"; exit 1; }
have() { command -v "$1" >/dev/null 2>&1; }

installed_version() {
    if [ -x "$APP_BIN" ]; then
        "$APP_BIN" --version 2>/dev/null | awk '{print $NF}' || true
    fi
}

# Swap folder $1 (staged) into place at $2, keeping the old one until it succeeds.
replace_dir() {
    local new="$1" dest="$2" old="$TMP/previous-$(basename "$2")"
    mkdir -p "$(dirname "$dest")"
    if [ -e "$dest" ]; then mv "$dest" "$old" || die "could not replace $dest"; fi
    if ! mv "$new" "$dest"; then
        [ -e "$old" ] && mv "$old" "$dest"
        die "could not write to $dest"
    fi
}

# True if $1 is a Music Box binary (not a link, not someone else's music-box).
is_our_binary() {
    [ ! -L "$1" ] && [ -f "$1" ] && grep -aq 'FM-synthesized movie, TV and game themes' "$1"
}

# ── platform ──────────────────────────────────────────────────────────────────
asset_name() {
    local os arch
    os="$(uname -s)"; arch="$(uname -m)"
    case "$os" in
        Darwin) echo "music-box-macos-universal.tar.gz" ;;
        Linux)
            case "$arch" in
                x86_64|amd64)  echo "music-box-linux-x86_64.tar.gz" ;;
                aarch64|arm64) echo "music-box-linux-arm64.tar.gz" ;;
                *)             echo "" ;;
            esac ;;
        *) die "unsupported system: $os. On Windows use install.ps1 (see the README)." ;;
    esac
}

sha256_of() {
    if have sha256sum; then sha256sum "$1" | awk '{print $1}'
    else shasum -a 256 "$1" | awk '{print $1}'; fi
}

# ── install / update ──────────────────────────────────────────────────────────
install() {
    local tag="$1" from_source="$2"
    local before; before="$(installed_version)"

    have curl || die "curl is required."
    have tar  || die "tar is required."

    TMP="$(mktemp -d "${TMPDIR:-/tmp}/music-box.XXXXXX")"
    trap 'rm -rf "$TMP"' EXIT

    # These run in $(...) subshells, where bash ignores `set -e` and `die`
    # only leaves the subshell: they report failure through return codes.
    local staged="" rc=0
    if [ "$from_source" = 0 ]; then
        staged="$(download_prebuilt "$tag")" || rc=$?
        if [ "$rc" = 2 ]; then exit 1; fi                      # hard error, already reported
        if [ "$rc" != 0 ]; then
            staged=""
            printf '    No prebuilt binary for this system or release - building from source instead.\n'
        fi
    fi
    if [ -z "$staged" ]; then
        staged="$(build_from_source "$tag")" || exit 1
    fi

    "$staged/music-box" --version >/dev/null 2>&1 || die "the new Music Box binary does not run on this system."

    step "Installing to $WHERE"
    mkdir -p "$BIN_DIR"
    if [ "$LAYOUT" = bundle ]; then
        replace_dir "$staged" "$APP_DIR"
        ln -sfn "$APP_BIN" "$CMD"
    else
        mv "$staged/music-box" "$TMP/music-box.new"
        replace_dir "$staged" "$DATA_DIR"                  # midi/ + docs
        # Same-folder rename: the command is replaced in one step.
        cp "$TMP/music-box.new" "$CMD.new" && chmod 755 "$CMD.new" && mv -f "$CMD.new" "$CMD" \
            || die "could not write $CMD"
    fi

    local after; after="$(installed_version)"
    echo
    if [ -z "$before" ]; then
        ok "Music Box $after installed."
    elif [ "$before" = "$after" ]; then
        ok "Music Box $after reinstalled (already up to date)."
    else
        ok "Music Box updated: $before → $after."
    fi
    next_steps
}

# Prints the staged app folder.
# Returns 1 if no prebuilt binary fits (caller builds from source instead),
# 2 on a real error (message already printed).
download_prebuilt() {
    local tag="$1" asset base
    asset="$(asset_name)"
    [ -n "$asset" ] || return 1

    if [ -n "${MUSIC_BOX_DOWNLOAD_BASE:-}" ]; then base="$MUSIC_BOX_DOWNLOAD_BASE"
    elif [ -n "$tag" ]; then base="https://github.com/$REPO/releases/download/$tag"
    else base="https://github.com/$REPO/releases/latest/download"; fi

    step "Downloading $asset" >&2
    curl -fsSL "$base/$asset" -o "$TMP/$asset" 2>/dev/null || return 1

    if curl -fsSL "$base/SHA256SUMS.txt" -o "$TMP/SHA256SUMS.txt" 2>/dev/null; then
        local want got
        want="$(awk -v a="$asset" '$2 == a || $2 == "*"a {print $1}' "$TMP/SHA256SUMS.txt")"
        got="$(sha256_of "$TMP/$asset")"
        [ -n "$want" ] || { err "no checksum listed for $asset."; return 2; }
        [ "$want" = "$got" ] || { err "checksum mismatch for $asset - the download may be corrupted. Please try again."; return 2; }
        ok "Checksum verified" >&2
    else
        err "could not download SHA256SUMS.txt to verify $asset."; return 2
    fi

    mkdir -p "$TMP/unpack"
    tar -xzf "$TMP/$asset" -C "$TMP/unpack" || { err "could not unpack $asset."; return 2; }
    [ -x "$TMP/unpack/music-box/music-box" ] || { err "unexpected archive layout in $asset."; return 2; }
    echo "$TMP/unpack/music-box"
}

# Prints the staged app folder.
build_from_source() {
    local tag="$1"
    local missing=""
    for t in git cmake c++; do have "$t" || missing="$missing $t"; done
    if [ -n "$missing" ]; then
        local hint=""
        case "$(uname -s)" in
            Darwin) hint="Install the tools with:  xcode-select --install   and   brew install cmake" ;;
            Linux)  hint="e.g. sudo apt install git cmake g++ libasound2-dev" ;;
        esac
        die "building from source needs:$missing. $hint"
    fi

    step "Downloading source${tag:+ ($tag)}" >&2
    local src="${MUSIC_BOX_SOURCE_REPO:-https://github.com/$REPO.git}"
    if [ -n "$tag" ]; then
        git clone --quiet --depth 1 --branch "$tag" "$src" "$TMP/src" >&2 || die "could not download source $tag."
    else
        git clone --quiet --depth 1 "$src" "$TMP/src" >&2 || die "could not download source."
    fi

    step "Building (this takes a minute)" >&2
    cmake -S "$TMP/src" -B "$TMP/build" -DCMAKE_BUILD_TYPE=Release \
          -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >"$TMP/build.log" 2>&1 \
        || { tail -20 "$TMP/build.log" >&2; die "configure failed (log above)."; }
    cmake --build "$TMP/build" --parallel >>"$TMP/build.log" 2>&1 \
        || { tail -20 "$TMP/build.log" >&2; die "build failed (log above)."; }

    mkdir -p "$TMP/stage/music-box"
    cp "$TMP/build/music-box" "$TMP/stage/music-box/" || die "build produced no music-box binary."
    cp -R "$TMP/src/midi" "$TMP/stage/music-box/midi" || die "source has no midi/ folder."
    cp "$TMP/src/README.md" "$TMP/src/TRACKLIST.md" "$TMP/stage/music-box/" 2>/dev/null || true
    echo "$TMP/stage/music-box"
}

next_steps() {
    echo
    case ":$PATH:" in
        *":$BIN_DIR:"*)
            printf '  Start it with:  %smusic-box%s\n' "$BOLD" "$RESET" ;;
        *)
            local rc
            case "${SHELL:-}" in
                */zsh)  rc="$HOME/.zshrc" ;;
                */bash) [ "$(uname -s)" = Darwin ] && rc="$HOME/.bash_profile" || rc="$HOME/.bashrc" ;;
                *)      rc="$HOME/.profile" ;;
            esac
            printf '  Start it now with:  %s%s%s\n\n' "$BOLD" "$CMD" "$RESET"
            printf '  To start it with just %smusic-box%s, add %s to your PATH:\n' "$BOLD" "$RESET" "$BIN_DIR"
            printf '    echo '\''export PATH="%s:$PATH"'\'' >> %s\n' "$BIN_DIR" "$rc"
            printf '  then open a new terminal window.\n' ;;
    esac
    if [ "$LAYOUT" = bundle ]; then
        echo
        printf '  In Finder: your home folder > Applications > Music Box.\n'
        printf '  Double-click %smusic-box%s there to start it in Terminal.\n' "$BOLD" "$RESET"
    fi
    echo
    printf '  Update:     run this installer again\n'
    printf '  Uninstall:  run it with  -- --uninstall\n'
}

# ── uninstall ─────────────────────────────────────────────────────────────────
uninstall() {
    local found=0
    if [ "$LAYOUT" = bundle ]; then
        if [ -L "$CMD" ]; then
            case "$(readlink "$CMD")" in
                "$APP_DIR"/*) rm -f "$CMD"; found=1 ;;
                *) printf '    Leaving %s alone - it was not installed by Music Box.\n' "$CMD" ;;
            esac
        elif [ -e "$CMD" ]; then
            printf '    Leaving %s alone - it was not installed by Music Box.\n' "$CMD"
        fi
        if [ -d "$APP_DIR" ]; then rm -rf "$APP_DIR"; found=1; fi
    else
        if is_our_binary "$CMD"; then
            rm -f "$CMD"; found=1
        elif [ -e "$CMD" ] || [ -L "$CMD" ]; then
            printf '    Leaving %s alone - it was not installed by Music Box.\n' "$CMD"
        fi
        if [ -d "$DATA_DIR" ]; then rm -rf "$DATA_DIR"; found=1; fi
    fi
    if [ "$found" = 1 ]; then
        ok "Music Box uninstalled from $WHERE."
    else
        ok "Music Box is not installed in $WHERE - nothing to remove."
    fi
}

main "$@"

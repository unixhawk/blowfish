#!/usr/bin/env bash
#
# scripts/sync.sh — sync the project to the test host and run
# build/test there. Nothing is compiled on the local machine.
#
# Configuration via environment variables:
#   REMOTE_HOST   (default 192.168.1.10)
#   REMOTE_PORT   (default 2244)
#   REMOTE_USER   (default root)
#   REMOTE_PATH   (default /research/neura-lang)
#   BLOW_SSH_PASS (optional; if set, `sshpass -e` is used)
#
# Options:
#   --dry-run   show what it would do, without changing anything
#   --delete    delete files on the host that do not exist locally (requires --yes)
#   --yes       explicitly confirm the destructive operation
#   --build     run `make` on the host after syncing
#   --test      run `make test` on the host after syncing
#   -h, --help  show this text

set -euo pipefail

HOST="${REMOTE_HOST:-192.168.1.10}"
PORT="${REMOTE_PORT:-2244}"
REMOTE_USER="${REMOTE_USER:-root}"
REMOTE_PATH="${REMOTE_PATH:-/research/neura-lang}"

DRY=0
DELETE=0
CONFIRM=0
DO_BUILD=0
DO_TEST=0

if [[ -t 1 ]]; then
    C_OK=$'\033[32m'; C_ERR=$'\033[31m'; C_DIM=$'\033[2m'; C_OFF=$'\033[0m'
else
    C_OK=''; C_ERR=''; C_DIM=''; C_OFF=''
fi

say()  { printf '%s==>%s %s\n' "$C_DIM" "$C_OFF" "$*"; }
ok()   { printf '%s ok %s %s\n' "$C_OK" "$C_OFF" "$*"; }
die()  { printf '%serror:%s %s\n' "$C_ERR" "$C_OFF" "$*" >&2; exit 2; }

usage() {
    sed -n '2,21p' "$0" | sed 's/^# \{0,1\}//'
}

while (($# > 0)); do
    case "$1" in
        --dry-run) DRY=1 ;;
        --delete)  DELETE=1 ;;
        --yes)     CONFIRM=1 ;;
        --build)   DO_BUILD=1 ;;
        --test)    DO_TEST=1 ;;
        -h|--help) usage; exit 0 ;;
        *)         die "unknown option: $1" ;;
    esac
    shift
done

if [[ -z "$REMOTE_PATH" || "$REMOTE_PATH" == "/" ]]; then
    die "REMOTE_PATH invalid: '$REMOTE_PATH'"
fi

if ((DELETE)) && ((!CONFIRM)); then
    die "--delete requires --yes (it is a destructive operation)"
fi

command -v rsync >/dev/null || die "rsync is missing"
command -v ssh   >/dev/null || die "ssh is missing"

if [[ ! -f Makefile ]]; then
    die "run from the project root (Makefile is missing)"
fi

SSH_CMD=(ssh -p "$PORT")
RSYNC_SHELL="ssh -p $PORT"

if [[ -n "${BLOW_SSH_PASS:-}" ]]; then
    command -v sshpass >/dev/null || die "BLOW_SSH_PASS is set, but sshpass is not installed"
    export SSHPASS="$BLOW_SSH_PASS"
    SSH_CMD=(sshpass -e ssh -p "$PORT")
    RSYNC_SHELL="sshpass -e ssh -p $PORT"
fi

remote() {
    "${SSH_CMD[@]}" "$REMOTE_USER@$HOST" "$@"
}

RSYNC_ARGS=(-az -e "$RSYNC_SHELL"
            --exclude '.git/'
            --exclude 'blow'
            --exclude 'blow-*'
            --exclude '*.o'
            --exclude '*.neb'
            --exclude '*.native.c'
            --exclude '*.native.bridge.c'
            --exclude '*.native.so'
            --exclude 'TESTING.md'
            --exclude '.env'
            --exclude '.env.*'
            --exclude '*.local.md'
            --exclude '__pycache__/')
((DRY)) && RSYNC_ARGS+=(-n)
((DELETE)) && RSYNC_ARGS+=(--delete)

say "syncing ./ -> ${REMOTE_USER}@${HOST}:${REMOTE_PATH}/"
rsync "${RSYNC_ARGS[@]}" ./ "${REMOTE_USER}@${HOST}:${REMOTE_PATH}/"

if ((DRY)); then
    ((DO_BUILD)) && say "[dry] make in $REMOTE_PATH"
    ((DO_TEST))  && say "[dry] make test in $REMOTE_PATH"
    exit 0
fi

if ((DO_BUILD)); then
    say "build on host"
    remote "cd '$REMOTE_PATH' && make"
    ok "build"
fi

if ((DO_TEST)); then
    say "tests on host"
    remote "cd '$REMOTE_PATH' && make test"
    ok "tests"
fi

ok "done"

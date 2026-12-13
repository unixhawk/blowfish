#!/usr/bin/env bash
#
# scripts/sync.sh — sincronizează proiectul pe hostul de test și rulează
# build/test acolo. Nimic nu se compilează pe mașina locală.
#
# Configurare prin variabile de mediu:
#   REMOTE_HOST   (implicit 192.168.1.10)
#   REMOTE_PORT   (implicit 2244)
#   REMOTE_USER   (implicit root)
#   REMOTE_PATH   (implicit /research/neura-lang)
#   BLOW_SSH_PASS (opțional; dacă e setat, se folosește `sshpass -e`)
#
# Opțiuni:
#   --dry-run   arată ce ar face, fără să modifice nimic
#   --delete    șterge pe host fișierele care nu există local (cere --yes)
#   --yes       confirmă explicit operația distructivă
#   --build     rulează `make` pe host după sincronizare
#   --test      rulează `make test` pe host după sincronizare
#   -h, --help  afișează acest text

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
die()  { printf '%seroare:%s %s\n' "$C_ERR" "$C_OFF" "$*" >&2; exit 2; }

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
        *)         die "opțiune necunoscută: $1" ;;
    esac
    shift
done

if [[ -z "$REMOTE_PATH" || "$REMOTE_PATH" == "/" ]]; then
    die "REMOTE_PATH invalid: '$REMOTE_PATH'"
fi

if ((DELETE)) && ((!CONFIRM)); then
    die "--delete cere --yes (este o operație distructivă)"
fi

command -v rsync >/dev/null || die "rsync lipsește"
command -v ssh   >/dev/null || die "ssh lipsește"

if [[ ! -f Makefile ]]; then
    die "rulează din rădăcina proiectului (lipsește Makefile)"
fi

SSH_CMD=(ssh -p "$PORT")
RSYNC_SHELL="ssh -p $PORT"

if [[ -n "${BLOW_SSH_PASS:-}" ]]; then
    command -v sshpass >/dev/null || die "BLOW_SSH_PASS e setat, dar sshpass nu e instalat"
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
            --exclude '*.o'
            --exclude '*.neb'
            --exclude '__pycache__/')
((DRY)) && RSYNC_ARGS+=(-n)
((DELETE)) && RSYNC_ARGS+=(--delete)

say "sincronizez ./ -> ${REMOTE_USER}@${HOST}:${REMOTE_PATH}/"
rsync "${RSYNC_ARGS[@]}" ./ "${REMOTE_USER}@${HOST}:${REMOTE_PATH}/"

if ((DRY)); then
    ((DO_BUILD)) && say "[dry] make în $REMOTE_PATH"
    ((DO_TEST))  && say "[dry] make test în $REMOTE_PATH"
    exit 0
fi

if ((DO_BUILD)); then
    say "build pe host"
    remote "cd '$REMOTE_PATH' && make"
    ok "build"
fi

if ((DO_TEST)); then
    say "teste pe host"
    remote "cd '$REMOTE_PATH' && make test"
    ok "teste"
fi

ok "gata"

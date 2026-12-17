#!/usr/bin/env bash
# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License

if [ -n "${NO_COLOR:-}" ]; then
    ANI_COLOR=0
elif [ -t 1 ] || [ -n "${FORCE_COLOR:-}" ] || [ -n "${CLICOLOR_FORCE:-}" ]; then
    ANI_COLOR=1
else
    ANI_COLOR=0
fi

if [ "$ANI_COLOR" -eq 1 ]; then
    C_RESET=$'\033[0m'
    C_BOLD=$'\033[1m'
    C_DIM=$'\033[2m'
    C_RED=$'\033[31m'
    C_GREEN=$'\033[32m'
    C_YELLOW=$'\033[33m'
    C_BLUE=$'\033[34m'
    C_MAGENTA=$'\033[35m'
    C_CYAN=$'\033[36m'
else
    C_RESET=''
    C_BOLD=''
    C_DIM=''
    C_RED=''
    C_GREEN=''
    C_YELLOW=''
    C_BLUE=''
    C_MAGENTA=''
    C_CYAN=''
fi

case "${LC_ALL:-${LC_CTYPE:-${LANG:-}}}" in
    *[Uu][Tt][Ff]-8*|*[Uu][Tt][Ff]8*)
        S_OK='✔'
        S_FAIL='✖'
        S_WARN='!'
        S_ARROW='➜'
        S_DOT='•'
        S_LINE='━━'
        ;;
    *)
        S_OK='OK'
        S_FAIL='ERR'
        S_WARN='WARN'
        S_ARROW='==>'
        S_DOT='-'
        S_LINE='--'
        ;;
esac

ani_banner() {
    local title="$1"
    local subtitle="${2:-}"
    local i
    printf '\n%s%s%s%s%s %s%s%s\n' "$C_BOLD" "$C_CYAN" "$S_LINE" "$S_LINE" "$C_RESET" "$C_BOLD" "$title" "$C_RESET"
    if [ -n "$subtitle" ]; then
        printf '  %s%s%s\n' "$C_DIM" "$subtitle" "$C_RESET"
    fi
    printf '%s' "$C_DIM"
    for ((i = 0; i < 30; i++)); do
        printf '%s' "$S_LINE"
    done
    printf '%s\n' "$C_RESET"
}

ani_section() {
    printf '\n%s%s %s%s\n' "$C_CYAN$C_BOLD" "$S_DOT" "$1" "$C_RESET"
}

ani_heading() {
    local title="$1"
    local detail="${2:-}"
    printf '\n%s%s%s %s%s%s' "$C_CYAN$C_BOLD" "$S_ARROW" "$C_RESET" "$C_BOLD$title" "$C_RESET" ""
    if [ -n "$detail" ]; then
        printf ' %s%s%s' "$C_DIM" "$detail" "$C_RESET"
    fi
    printf '\n'
}

ani_kv() {
    printf '  %s%-16s%s %s\n' "$C_DIM" "$1" "$C_RESET" "$2"
}

ani_ok() {
    local label="$1"
    local detail="${2:-ok}"
    printf '  %s%s%s %-34s %s%s%s\n' "$C_GREEN" "$S_OK" "$C_RESET" "$label" "$C_DIM" "$detail" "$C_RESET"
}

ani_fail() {
    local label="$1"
    local detail="${2:-failed}"
    printf '  %s%s%s %-34s %s%s%s\n' "$C_RED$C_BOLD" "$S_FAIL" "$C_RESET" "$label" "$C_RED" "$detail" "$C_RESET"
}

ani_warn() {
    local label="$1"
    local detail="${2:-}"
    printf '  %s%s%s %-34s %s%s%s\n' "$C_YELLOW" "$S_WARN" "$C_RESET" "$label" "$C_YELLOW" "$detail" "$C_RESET"
}

ani_error() {
    printf '%s%s%s %s%s\n' "$C_RED$C_BOLD" "$S_FAIL" "$C_RESET" "$C_RED" "$*$C_RESET" >&2
}

ani_success() {
    printf '\n%s%s%s %s%s\n' "$C_GREEN$C_BOLD" "$S_OK" "$C_RESET" "$C_GREEN" "$*$C_RESET"
}

ani_help_item() {
    printf '  %s%-26s%s %s\n' "$C_GREEN" "$1" "$C_RESET" "$2"
}

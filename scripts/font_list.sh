# Copyright (c) 2026 Mahadi Bin Iqbal
# islammdmahadi943@gmail.com
# MIT License
#
# Shared POSIX shell helpers for FontList.txt and the bundled font aliases.

FONT_LIST_BUILTIN_NAMES="latin cyrillic russian turkish bangla bengali hindi devanagari arabic urdu cjk japanese korean chinese"
FONT_LIST_BUILTIN_FILES="NotoSans-Regular.ttf NotoSansBengali-Regular.ttf NotoSansDevanagari-Regular.ttf NotoSansArabic-Regular.ttf NotoNastaliqUrdu-Regular.ttf NotoSansCJK-Regular.ttc"

font_trim() {
    printf '%s' "$1" | sed 's/^[[:space:]]*//;s/[[:space:]]*$//'
}

font_lower() {
    printf '%s' "$1" | tr 'A-Z' 'a-z'
}

font_is_builtin_name() {
    case " $FONT_LIST_BUILTIN_NAMES " in
        *" $1 "*) return 0 ;;
    esac
    return 1
}

font_is_builtin_file() {
    base=$(basename "$1")
    case " $FONT_LIST_BUILTIN_FILES " in
        *" $base "*) return 0 ;;
    esac
    return 1
}

font_find_file_case() {
    dir=$1
    wanted=$(font_lower "$(font_trim "$2")")
    [ -d "$dir" ] || return 1
    for path in "$dir"/*; do
        [ -f "$path" ] || continue
        base=$(basename "$path")
        stem=${base%.*}
        if [ "$(font_lower "$base")" = "$wanted" ] || [ "$(font_lower "$stem")" = "$wanted" ]; then
            printf '%s\n' "$path"
            return 0
        fi
    done
    return 1
}

font_list_ensure() {
    list=$1
    if [ ! -f "$list" ]; then
        mkdir -p "$(dirname "$list")"
        {
            printf '# android-native-imgui font list\n'
            printf '# Format: name = path\n'
            printf '# Paths are relative to the project root; font files live under assets/fonts/.\n'
            printf '# Use: ImFont *font = ani::font::get("name");\n'
        } > "$list"
    fi
}

font_list_lookup_path() {
    list=$1
    wanted=$(font_lower "$(font_trim "$2")")
    [ -f "$list" ] || return 1
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*) continue ;;
        esac
        case "$line" in
            *=*) ;;
            *) continue ;;
        esac
        lname=$(font_lower "$(font_trim "${line%%=*}")")
        if [ "$lname" = "$wanted" ]; then
            font_trim "${line#*=}"
            return 0
        fi
    done < "$list"
    return 1
}

font_list_name_for_path() {
    list=$1
    wanted=$(font_trim "$2")
    wanted_base=$(basename "$wanted")
    [ -f "$list" ] || return 1
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*) continue ;;
        esac
        case "$line" in
            *=*) ;;
            *) continue ;;
        esac
        lname=$(font_trim "${line%%=*}")
        lpath=$(font_trim "${line#*=}")
        if [ "$lpath" = "$wanted" ] || [ "$(basename "$lpath")" = "$wanted_base" ]; then
            font_lower "$lname"
            return 0
        fi
    done < "$list"
    return 1
}

font_list_has_name() {
    font_list_lookup_path "$1" "$2" >/dev/null 2>&1
}

font_list_set() {
    list=$1
    name=$(font_lower "$(font_trim "$2")")
    value=$(font_trim "$3")
    font_list_ensure "$list"
    tmp="${list}.tmp.$$"
    written=0
    : > "$tmp"
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        case "$line" in
            *=*) ;;
            *)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        lname=$(font_lower "$(font_trim "${line%%=*}")")
        if [ "$lname" = "$name" ]; then
            if [ "$written" -eq 0 ]; then
                printf '%s = %s\n' "$name" "$value" >> "$tmp"
                written=1
            fi
        else
            printf '%s\n' "$line" >> "$tmp"
        fi
    done < "$list"
    if [ "$written" -eq 0 ]; then
        printf '%s = %s\n' "$name" "$value" >> "$tmp"
    fi
    mv "$tmp" "$list"
}

font_list_remove() {
    list=$1
    name=$(font_lower "$(font_trim "$2")")
    [ -f "$list" ] || return 0
    tmp="${list}.tmp.$$"
    removed=0
    : > "$tmp"
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        case "$line" in
            *=*) ;;
            *)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        lname=$(font_lower "$(font_trim "${line%%=*}")")
        if [ "$lname" = "$name" ]; then
            removed=1
        else
            printf '%s\n' "$line" >> "$tmp"
        fi
    done < "$list"
    mv "$tmp" "$list"
    [ "$removed" -eq 1 ]
}

font_list_replace_path() {
    list=$1
    old_path=$(font_trim "$2")
    new_path=$(font_trim "$3")
    [ -f "$list" ] || return 0
    tmp="${list}.tmp.$$"
    : > "$tmp"
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        case "$line" in
            *=*) ;;
            *)
                printf '%s\n' "$line" >> "$tmp"
                continue
                ;;
        esac
        lname=$(font_trim "${line%%=*}")
        lpath=$(font_trim "${line#*=}")
        if [ "$lpath" = "$old_path" ]; then
            printf '%s = %s\n' "$lname" "$new_path" >> "$tmp"
        else
            printf '%s\n' "$line" >> "$tmp"
        fi
    done < "$list"
    mv "$tmp" "$list"
}

font_list_references_path() {
    list=$1
    wanted=$(font_trim "$2")
    [ -f "$list" ] || return 1
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*) continue ;;
        esac
        case "$line" in
            *=*) ;;
            *) continue ;;
        esac
        lpath=$(font_trim "${line#*=}")
        if [ "$lpath" = "$wanted" ]; then
            return 0
        fi
    done < "$list"
    return 1
}

font_list_names() {
    list=$1
    [ -f "$list" ] || return 0
    while IFS= read -r line || [ -n "$line" ]; do
        case "$line" in
            ""|\#*) continue ;;
        esac
        case "$line" in
            *=*) ;;
            *) continue ;;
        esac
        lname=$(font_lower "$(font_trim "${line%%=*}")")
        [ -n "$lname" ] && printf '%s\n' "$lname"
    done < "$list"
}

font_resolve_manifest_path() {
    root=$1
    raw=$(font_trim "$2")
    case "$raw" in
        \"*\") raw=${raw#\"}; raw=${raw%\"} ;;
        \'*\') raw=${raw#\'}; raw=${raw%\'} ;;
    esac
    [ -n "$raw" ] || return 1
    case "$raw" in
        /*)
            if [ -f "$raw" ]; then
                printf '%s\n' "$raw"
                return 0
            fi
            rel=${raw#/}
            ;;
        *)
            rel=$raw
            ;;
    esac
    if [ -f "$root/$rel" ]; then
        printf '%s\n' "$root/$rel"
        return 0
    fi
    case "$rel" in
        assets/font/*)
            alt="assets/fonts/${rel#assets/font/}"
            if [ -f "$root/$alt" ]; then
                printf '%s\n' "$root/$alt"
                return 0
            fi
            ;;
        assets/fonts/*)
            alt="assets/font/${rel#assets/fonts/}"
            if [ -f "$root/$alt" ]; then
                printf '%s\n' "$root/$alt"
                return 0
            fi
            ;;
    esac
    base=$(basename "$rel")
    for dir in assets/fonts assets/font; do
        if [ -f "$root/$dir/$base" ]; then
            printf '%s\n' "$root/$dir/$base"
            return 0
        fi
    done
    return 1
}

font_builtin_file() {
    case "$1" in
        latin|cyrillic|russian|turkish) printf '%s\n' 'NotoSans-Regular.ttf' ;;
        bangla|bengali) printf '%s\n' 'NotoSansBengali-Regular.ttf' ;;
        hindi|devanagari) printf '%s\n' 'NotoSansDevanagari-Regular.ttf' ;;
        arabic) printf '%s\n' 'NotoSansArabic-Regular.ttf' ;;
        urdu) printf '%s\n' 'NotoNastaliqUrdu-Regular.ttf' ;;
        cjk|japanese|korean|chinese) printf '%s\n' 'NotoSansCJK-Regular.ttc' ;;
        *) return 1 ;;
    esac
}

font_builtin_face() {
    name=$(font_lower "$1")
    base=$(basename "$2")
    face=0
    case "$name" in
        korean)
            if [ "$base" = 'NotoSansCJK-Regular.ttc' ]; then
                face=1
            fi
            ;;
        chinese)
            if [ "$base" = 'NotoSansCJK-Regular.ttc' ]; then
                face=2
            fi
            ;;
    esac
    printf '%s\n' "$face"
}

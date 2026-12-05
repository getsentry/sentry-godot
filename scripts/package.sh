#!/usr/bin/env bash
#
# Assemble the Sentry Godot packages (addon, demo project, and component zips)
# by zipping a prebuilt source tree. Run with --help for usage.

set -euo pipefail

usage() {
    cat <<'EOF' >&2
Usage: package.sh [options]

Assemble the packages from a source tree that contains the demo project and the
built addon (addons/sentry/):
  <name>-<version>.zip                 addon only (addons/sentry/), without components
  <name>-demo-project-<version>.zip    demo project bundled with the addon
  <name>-<component>-<cversion>.zip    one zip per component in packaging/components.yaml,
                                       unzipped over a project to install it

The addon zip lists the components in addons/sentry/components/index.json; each
component zip holds a record of what it installs,
addons/sentry/components/<component>.json.
Optional components with no files in the tree are skipped, such as the crash
reporter when not downloaded (see scripts/download-crash-reporter.sh).

Options:
  --source <dir>     Tree with addons/ and the demo project (default: project)
  --output <dir>     Directory to write the zips into (default: out)
  --name <name>      Archive base name (default: sentry-godot)
  --version <ver>    Version tag used in filenames, e.g. 2.0.0+abc1234
                     (default: <VERSION from ./SConstruct>+<git short sha>)
  --base-url <url>   Where the index says the component zips are downloaded from,
                     e.g. http://localhost:8000 to test against a local server
                     (default: the GitHub release of the version)
  --allow-missing    Skip required components with no files in the tree instead
                     of failing, as in a tree built for one platform
  -h, --help         Show this help
EOF
    exit "$1"
}

# Holds the index and the component records. Godot ignores it, so it is never exported.
COMPONENTS_DIR="addons/sentry/components"

RELEASE_REPO_URL="https://github.com/getsentry/sentry-godot"

# Paths dropped from the demo-project zip (in addition to the component files).
DEMO_EXCLUDE_PATTERNS=(
    "project.godot"       # re-added sanitized after zipping
    "test/*"              # test suites and harness
    ".*"                  # top-level dotfiles (.godot cache, .vscode, .zed, etc.)
    "android/*"           # Godot Android build template (regenerated on export)
    "addons/gdUnit4/*"    # test framework
    "reports/*"           # local test reports
    "export_presets.cfg"  # local export config
)

# Usage: abort <message> [exit-code]
abort() {
    echo "Error: $1" >&2
    exit "${2:-1}"
}

# Usage: make_zip <zipfile> <items...>
#   zipfile  archive to create (replacing any existing file)
#   items    paths and zip flags (e.g. -i/-x globs) passed through to zip
# Runs from $SOURCE so paths are stored tree-relative. Aborts on zip error.
make_zip() {
    local zipfile="$1"; shift
    rm -f "$zipfile"
    local rc=0
    ( cd "$SOURCE" && zip -qr "$zipfile" "$@" ) || rc=$?
    if [[ $rc -ne 0 ]]; then
        abort "zip failed with code $rc ($zipfile)" "$rc"
    fi
}

# Usage: stage_file <zipfile> <src-file> <dest-path>
#   zipfile    archive to append to
#   src-file   file to add (may live outside $SOURCE)
#   dest-path  path it is stored under inside the archive
# Staged via a temp tree so zip records <dest-path> verbatim.
stage_file() {
    local zipfile="$1" src="$2" dest="$3"
    local stage; stage="$(mktemp -d)"

    local rc=0
    {
        mkdir -p "$stage/$(dirname "$dest")" &&
            cp "$src" "$stage/$dest" &&
            ( cd "$stage" && zip -q "$zipfile" "$dest" )
    } || rc=$?

    rm -rf "$stage"

    if [[ $rc -ne 0 ]]; then
        abort "failed to stage $dest into $zipfile (code $rc)" "$rc"
    fi
}

# Usage: sha256 <file>
sha256() {
    if command -v sha256sum > /dev/null; then
        sha256sum "$1" | cut -d ' ' -f 1
    else
        shasum -a 256 "$1" | cut -d ' ' -f 1
    fi
}

# Usage: package_component <meta>
#   meta  the component's entry from $COMPONENTS_FILE, as JSON
# Writes <name>-<id>-<version>.zip with the files and the record, and appends
# the component's index entry to INDEX_ENTRIES.
package_component() {
    local meta="$1"
    local id required version_file pattern patterns=()
    id="$(jq -r '.id' <<< "$meta")"
    # The record is named after the id, and index.json is taken.
    [[ "$id" != "index" ]] || abort "component id \"index\" is reserved"
    required="$(jq -r '.required // false' <<< "$meta")"
    version_file="$(jq -r '.version_file // empty' <<< "$meta")"
    while IFS= read -r pattern; do
        patterns+=("$pattern")
    done < <(jq -r '.patterns[]' <<< "$meta")

    local version="$VERSION"
    if [[ -n "$version_file" ]]; then
        version="$(grep '^version=' "$REPO_ROOT/$version_file" | cut -d '=' -f 2 || true)"
        [[ -n "$version" ]] || abort "version missing in $version_file"
    fi

    local asset="${NAME}-${id}-${version}.zip"
    local zipfile="$OUT_ABS/$asset"

    # Without directory entries, the entries at this point are exactly the component's files.
    make_zip "$zipfile" -D addons -i "${patterns[@]}"
    # When no file matches, zip writes an empty archive, which unzip rejects.
    if ! unzip -Z1 "$zipfile" > "$WORK/$id.files" 2> /dev/null; then
        rm -f "$zipfile" "$WORK/$id.files"
        if [[ "$required" == "true" && "$ALLOW_MISSING" != "true" ]]; then
            abort "no files for required component $id in $SOURCE (pass --allow-missing to skip it)"
        fi
        echo "Warning: no files for component $id in $SOURCE; skipping" >&2
        return
    fi

    # The record says what the zip installs: its version, and the files a later
    # update or removal has to delete.
    jq -n \
        --argjson meta "$meta" \
        --arg version "$version" \
        --rawfile files "$WORK/$id.files" \
        '{
            id: $meta.id,
            title: $meta.title,
            description: $meta.description,
            kind: $meta.kind,
            version: $version,
            files: ($files | split("\n") | map(select(. != "")))
        }' > "$WORK/$id.record.json"
    stage_file "$zipfile" "$WORK/$id.record.json" "$COMPONENTS_DIR/$id.json"

    # GitHub release asset URLs encode '+' in the build metadata.
    local url="${BASE_URL:-$RELEASE_REPO_URL/releases/download/${VERSION%%+*}}/${asset//+/%2B}"

    # Write the component's entry for index.json: the record plus how to download it.
    jq \
        --argjson meta "$meta" \
        --arg url "$url" \
        --argjson size "$(wc -c < "$zipfile")" \
        --arg sha256 "$(sha256 "$zipfile")" \
        '{
            id,
            title,
            description,
            kind,
            version,
            required: ($meta.required // false),
            url: $url,
            size: $size,
            sha256: $sha256,
            files
        }' "$WORK/$id.record.json" > "$WORK/$id.index.json"
    INDEX_ENTRIES+=("$WORK/$id.index.json")

    echo "Wrote $zipfile"
}

# Usage: assert_no_component_files <zipfile>
# Aborts if the archive holds a file that belongs to a component.
assert_no_component_files() {
    local leaked
    leaked="$(unzip -Z1 "$1" | sort | comm -12 - "$WORK/all.files")"
    if [[ -n "$leaked" ]]; then
        abort "$1 contains component files:"$'\n'"$leaked"
    fi
}

# Usage: stage_index <zipfile>
stage_index() {
    stage_file "$1" "$WORK/index.json" "$COMPONENTS_DIR/index.json"
    stage_file "$1" "$WORK/.gdignore" "$COMPONENTS_DIR/.gdignore"
}

# --- Parse arguments ---

SOURCE="project"
OUTPUT="out"
NAME="sentry-godot"
VERSION=""
BASE_URL=""
ALLOW_MISSING="false"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --source) SOURCE="${2%/}"; shift 2;;
        --output) OUTPUT="${2%/}"; shift 2;;
        --name) NAME="$2"; shift 2;;
        --version) VERSION="$2"; shift 2;;
        --base-url) BASE_URL="${2%/}"; shift 2;;
        --allow-missing) ALLOW_MISSING="true"; shift;;
        -h|--help) usage 0;;
        -*) echo "Unknown option: $1" >&2; usage 1;;
        *) echo "Unexpected argument: $1" >&2; usage 1;;
    esac
done

mkdir -p "$OUTPUT"
OUT_ABS="$(cd "$OUTPUT" && pwd)"

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

command -v jq > /dev/null || abort "jq is required"
command -v yq > /dev/null || abort "yq is required"

# --- Resolve version ---

# Default version tag is "<SConstruct VERSION>+<git short sha>".
if [[ -z "$VERSION" ]]; then
    sconstruct="$REPO_ROOT/SConstruct"
    ver=""
    [[ -f "$sconstruct" ]] && ver="$(grep '^VERSION =' "$sconstruct" | cut -d '"' -f 2)"
    sha="$(git -C "$REPO_ROOT" rev-parse --short HEAD 2>/dev/null || true)"
    if [[ -z "$ver" || -z "$sha" ]]; then
        abort "could not derive version tag; pass --version <version>+<sha>"
    fi
    VERSION="${ver}+${sha}"
fi

# --- Prepare addon ---

if [[ ! -d "$SOURCE/addons" ]]; then
    abort "addons not found in source tree: $SOURCE/addons"
fi

# Bundled into the addon and demo zips.
LICENSE_ABS="$REPO_ROOT/LICENSE.md"
if [[ ! -f "$LICENSE_ABS" ]]; then
    abort "LICENSE not found: $LICENSE_ABS"
fi

# Fix crash handler permissions;
# workaround for https://github.com/actions/upload-artifact/issues/38
if [[ -d "$SOURCE/addons/sentry/bin" ]]; then
    find "$SOURCE/addons/sentry/bin/" \( -name "crashpad_handler" -o -name "sentry-crash" \) -exec chmod 755 "{}" \;
fi

# --- Component packages ---

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

COMPONENTS_FILE="$WORK/components.json"
yq -o=json '.' "$REPO_ROOT/packaging/components.yaml" > "$COMPONENTS_FILE"

INDEX_ENTRIES=()

COMPONENTS=()
while IFS= read -r meta; do
    COMPONENTS+=("$meta")
done < <(jq -c '.[]' "$COMPONENTS_FILE")
for meta in "${COMPONENTS[@]}"; do
    package_component "$meta"
done

[[ ${#INDEX_ENTRIES[@]} -gt 0 ]] || abort "no component files found in $SOURCE"

cat "$WORK"/*.files | sort > "$WORK/all.files"
duplicates="$(uniq -d "$WORK/all.files")"
if [[ -n "$duplicates" ]]; then
    abort "files belong to more than one component:"$'\n'"$duplicates"
fi

jq -s '{components: .}' "${INDEX_ENTRIES[@]}" > "$WORK/index.json"
: > "$WORK/.gdignore"

COMPONENT_PATTERNS=("$COMPONENTS_DIR/*")
while IFS= read -r pattern; do
    COMPONENT_PATTERNS+=("$pattern")
done < <(jq -r '.[].patterns[]' "$COMPONENTS_FILE")

# --- Addon package ---

zipfile="$OUT_ABS/${NAME}-${VERSION}.zip"
make_zip "$zipfile" addons/sentry -x "${COMPONENT_PATTERNS[@]}"
assert_no_component_files "$zipfile"
stage_file "$zipfile" "$LICENSE_ABS" "addons/sentry/LICENSE.md"
stage_index "$zipfile"
echo "Wrote $zipfile"

# --- Demo project package ---

if [[ ! -f "$SOURCE/project.godot" ]]; then
    abort "project.godot not found in source tree: $SOURCE"
fi

zipfile="$OUT_ABS/${NAME}-demo-project-${VERSION}.zip"
make_zip "$zipfile" . -x "${DEMO_EXCLUDE_PATTERNS[@]}" "${COMPONENT_PATTERNS[@]}"
assert_no_component_files "$zipfile"

# Sanitize project.godot: drop [editor_plugins]/[gdunit4] sections, clear DSN.
awk '/^\[editor_plugins\]/ { skip=1; next } /^\[gdunit4\]/ { skip=1; next } /^\[/ { skip=0 } !skip' \
    "$SOURCE/project.godot" | sed '/^options\/dsn=/d' > "$WORK/project.godot"
( cd "$WORK" && zip -q "$zipfile" project.godot )

# Include LICENSE.md at the project root for the demo and in addons/sentry/
# so the addon remains licensed if copied out of the demo project.
stage_file "$zipfile" "$LICENSE_ABS" "LICENSE.md"
stage_file "$zipfile" "$LICENSE_ABS" "addons/sentry/LICENSE.md"
stage_index "$zipfile"

echo "Wrote $zipfile"

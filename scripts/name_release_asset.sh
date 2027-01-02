#!/usr/bin/env bash
# Keep the download path ASCII and set a bilingual display label.
set -euo pipefail
tag="$1"
asset="$2"
label="Плагин тут / Plugin here ${tag#v}.zip"
api="repos/$GITHUB_REPOSITORY/releases"
id="$(gh api "$api/tags/$tag" | jq -er --arg name "$asset" '.assets[] | select(.name==$name) | .id')"
details="$(gh api --method PATCH "$api/assets/$id" -f label="$label")"
jq -e --arg label "$label" --arg name "$asset" '.label==$label and .name==$name' <<<"$details" >/dev/null
printf '%s\n' "$details"

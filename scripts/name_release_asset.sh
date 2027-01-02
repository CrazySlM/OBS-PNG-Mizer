#!/usr/bin/env bash
# GitHub may sanitize Unicode asset filenames. Always retain the exact label.
set -euo pipefail
tag="$1"
asset="$2"
label="Плагин в этом архиве ${tag#v}.zip"
api="repos/$GITHUB_REPOSITORY/releases"
id="$(gh api "$api/tags/$tag" | jq -er --arg name "$asset" '.assets[] | select(.name==$name) | .id')"
# Attempt the exact requested download name without uploading another binary.
if details="$(gh api --method PATCH "$api/assets/$id" -f name="$label" -f label="$label")"; then
  if jq -e --arg name "$label" '.name==$name and .label==$name' <<<"$details" >/dev/null; then
    printf '%s\n' "$details"
    exit 0
  fi
fi
echo "GitHub did not accept the Unicode filename; retaining the safe filename and exact visible label." >&2
details="$(gh api --method PATCH "$api/assets/$id" -f name="$asset" -f label="$label")"
jq -e --arg label "$label" --arg name "$asset" '.label==$label and .name==$name' <<<"$details" >/dev/null
printf '%s\n' "$details"

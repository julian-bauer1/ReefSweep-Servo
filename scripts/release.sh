#!/usr/bin/env bash
# Git Bash. First release: git am ...patch && bash scripts/release.sh COM5
# Later releases: bash scripts/release.sh COM5 /path/to/next.patch
set -euo pipefail
port="${1:-COM5}"
patch="${2:-}"
if (( $# > 2 )) || [[ ! "$port" =~ ^COM[0-9]+$ && "$port" != "--build-only" ]]; then
  echo "Usage: bash scripts/release.sh COM5|--build-only [file.patch]" >&2
  exit 2
fi
root="$(git rev-parse --show-toplevel)"
if [[ "$(git branch --show-current)" != main || -n "$(git status --porcelain --untracked-files=no)" ]]; then
  echo "Bitte auf main wechseln und lokale Änderungen zuerst sichern." >&2
  exit 1
fi
for op in rebase-apply rebase-merge MERGE_HEAD CHERRY_PICK_HEAD REVERT_HEAD; do
  if [[ -e "$(git rev-parse --git-path "$op")" ]]; then
    echo "Git-Vorgang noch offen ($op)." >&2; exit 1
  fi
done
if [[ -n "$patch" ]]; then
  [[ -f "$patch" ]] || { echo "Patch fehlt: $patch" >&2; exit 1; }
  git am -- "$patch"
fi
cd "$root"
version=$(sed -nE 's/^#define RS_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"[[:space:]]*$/\1/p' src/version.h)
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "Keine eindeutige Firmwareversion" >&2; exit 1; }
tag="v$version"
if git show-ref --verify --quiet "refs/tags/$tag"; then
  [[ "$(git rev-parse "$tag^{commit}")" == "$(git rev-parse HEAD)" ]] || {
    echo "$tag gehört zu einem anderen Commit. Kein Überschreiben." >&2; exit 1
  }
else
  git tag -a "$tag" -m "ReefSweep Servo $version"
fi
# No force. Publish both refs together or fail before PlatformIO starts.
git push --atomic origin refs/heads/main:refs/heads/main "refs/tags/$tag:refs/tags/$tag"
bash scripts/pio.sh run -e d1_mini
[[ "$port" == "--build-only" ]] && exit 0
ports=$(bash scripts/pio.sh device list)
if ! grep -Eiq "^$port([[:space:]]|$)" <<<"$ports"; then
  printf '%s\n%s\n' "$port nicht gefunden. Verfügbare Ports:" "$ports" >&2
  exit 1
fi
if ! bash scripts/pio.sh run -e d1_mini -t upload --upload-port "$port"; then
  echo "Upload fehlgeschlagen. Bei Zugriff verweigert alle Monitore für $port schließen." >&2
  echo "Danach ohne git am erneut ausführen: bash scripts/release.sh $port" >&2
  exit 1
fi
bash scripts/pio.sh device monitor -p "$port" -b 115200

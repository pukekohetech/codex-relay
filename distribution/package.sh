#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
stage=$(mktemp -d)
name=Codex-Relay-Omarchy
out=$stage/$name
mkdir -p "$out"/{app,source}
cp -r CMakeLists.txt LICENSE src tests bin share "$out/source/"
find "$out/source" -type f -name "*.pyc" -delete
mkdir "$out/pukekohetech.relay"
cp -r manifest.json BarWidget.qml i18n "$out/pukekohetech.relay/"
cp LICENSE "$out/"
cp distribution/{README.md,install.sh} "$out/"
cp build/codex-relay "$out/app/"
sed -i "s|(../preview.png)|(preview.png)|" "$out/README.md"
export HOME="$stage/demo"
export XDG_CONFIG_HOME="$HOME/.config" XDG_STATE_HOME="$HOME/.local/state" XDG_CACHE_HOME="$HOME/.cache"
mkdir -p "$HOME"
job=$(python3 - <<'PY'
from pathlib import Path
import hashlib
prompt="Build a searchable book catalogue with keyboard navigation and add tests."
job=Path.home()/'Bookshop'/'.codex-relay'/hashlib.sha256(prompt.encode()).hexdigest()[:16]
for state in ('ready','doing','blocked','done'):
    (job/'board'/state).mkdir(parents=True)
for ticket in ('done/T000-1-plan.md','done/T001-1-build.md','ready/T001-2-review.md','ready/T002-1-verify.md'):
    (job/'board'/ticket).touch()
(job/'PROJECT.md').write_text('# Goal\n'+prompt)
print(job)
PY
)
QT_QPA_PLATFORM=offscreen QT_QUICK_BACKEND=software OMARCHY_LOOK_SCREENSHOT="$out/preview.png" "$out/app/codex-relay" --load "$job"
test -s "$out/preview.png"
(cd "$out"; find . -type f ! -name SHA256SUMS -print0 | sort -z | xargs -0 sha256sum >SHA256SUMS)
(cd "$stage"; zip -Xqr "$name.zip" "$name" -x '*/__pycache__/*' '*.pyc')
cp "$stage/$name.zip" "../$name.zip"
echo "$out"

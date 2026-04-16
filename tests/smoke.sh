#!/usr/bin/env sh
set -eu

ROOT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
PROJECT_DIR=/tmp/test-project

rm -rf "$PROJECT_DIR"
"$ROOT_DIR/techc" init "$PROJECT_DIR" --yes >/dev/null

mkdir -p "$PROJECT_DIR/public/assets"
printf 'nested asset\n' > "$PROJECT_DIR/public/assets/nested.txt"

(
  cd "$PROJECT_DIR"
  "$ROOT_DIR/techc" build >/dev/null
  test -f build/index.html
  test -f build/app.js
  test -f build/app.wasm
  test -f build/styles.css
  test -f build/assets/nested.txt
  grep -q 'counter-container' build/index.html
  grep -q 'data-techc-on-click="increment"' build/index.html
  grep -q 'script src="app.js"' build/index.html
  grep -q 'window.TechC.onPrint' build/app.js
  grep -q 'js_set_text' build/app.js
  grep -q 'bindEvents' build/app.js
  ! grep -q 'c-output' build/index.html
  "$ROOT_DIR/techc" compile src/app.techc -o build/compile.html >/dev/null
  test -f build/compile.html
  grep -q 'data-techc-on-click="increment"' build/compile.html
)

printf 'TechC smoke test passed.\n'

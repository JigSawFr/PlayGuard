#!/usr/bin/env bash
# Lints .github/workflows with zizmor (run by workflows-lint.yml and by hand):
#   tools/lint_workflows.sh            offline audits only
#   GH_TOKEN=… tools/lint_workflows.sh online audits too (known vulnerable
#                                      actions, impostor commits, stale pins)
#
# build.yml's `container.credentials` is an expression that yields the whole
# object (an empty one without the Docker Hub secrets), which zizmor's schema
# rejects: the file would be skipped. The lint reads a copy where that one
# line is a literal empty object; every other line is audited as written.
set -euo pipefail
cd "$(dirname "$0")/.."

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mkdir -p "$tmp/.github"
cp -r .github/workflows "$tmp/.github/workflows"
sed -i -E 's/^([[:space:]]*credentials:) \$\{\{.*\}\}[[:space:]]*$/\1 {}/' "$tmp/.github/workflows/build.yml"
if grep -qE '^[[:space:]]*credentials: \$\{\{' "$tmp/.github/workflows/build.yml"; then
  echo "lint_workflows: a credentials expression is still there" >&2
  exit 1
fi
[ -f .github/zizmor.yml ] && cp .github/zizmor.yml "$tmp/.github/zizmor.yml"

if ! command -v zizmor > /dev/null; then
  python3 -m pip install --quiet --target "$tmp/zizmor" -r tools/zizmor-requirements.txt
  PATH="$tmp/zizmor/bin:$PATH"
fi

args=(--no-progress --strict-collection --min-severity low)
[ -n "${GH_TOKEN:-}" ] || args+=(--offline)
[ -z "${GITHUB_ACTIONS:-}" ] || args+=(--format github)
cd "$tmp"
zizmor "${args[@]}" .github/workflows

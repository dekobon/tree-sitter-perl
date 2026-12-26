#!/usr/bin/env bash
set -euo pipefail

# npm can interpret pending/name.tgz as a GitHub owner/repository pair.
npm publish ./pending/*.tgz --ignore-scripts "$@"

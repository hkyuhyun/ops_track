#!/usr/bin/env bash
set -euo pipefail

if [[ -f Apache.tar.gz && ! -f Apache.log ]]; then
  tar -xzf Apache.tar.gz
fi

if [[ ! -f Apache.log ]]; then
  echo "Apache.log not found. Place Apache.log or Apache.tar.gz in this directory." >&2
  exit 1
fi

head -n 100 Apache.log > sample_apache.log
echo "Created sample_apache.log from first 100 lines of Apache.log"

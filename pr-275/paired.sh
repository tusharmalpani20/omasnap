#!/usr/bin/env bash
# Use the two probe binaries built by run.sh copied to probe-before and probe-after.
set -euo pipefail
cd "$(dirname "$0")"
echo "revision,run,mode,edits,base_replay_ops,log_bytes,glibc_bytes,cpu_median_us,cpu_p95_us"
for sample in 1 2 3 4; do
  order=(before after)
  if (( sample % 2 == 0 )); then order=(after before); fi
  for n in 100 2000; do
    for revision in "${order[@]}"; do
      echo -n "$revision,$sample,"
      "./probe-$revision" through "$n"
    done
  done
done

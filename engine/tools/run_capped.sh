#!/bin/bash

if [ "$#" -lt 3 ]; then
    echo "usage: run_capped.sh MEMORY_LIMIT_MB TIME_LIMIT_SECONDS command [arguments]"
    exit 2
fi

memory_limit=$1
time_limit=$2
shift 2

"$@" &
process_id=$!
peak=0
start_time=$(date +%s)
reason=""

while kill -0 "$process_id" 2>/dev/null; do
    rss_kb=$(ps -o rss= -p "$process_id" 2>/dev/null | tr -d ' ')
    if [ -n "$rss_kb" ]; then
        rss_mb=$((rss_kb / 1024))
        if [ "$rss_mb" -gt "$peak" ]; then
            peak=$rss_mb
        fi
        if [ "$rss_mb" -gt "$memory_limit" ]; then
            kill -9 "$process_id" 2>/dev/null
            reason="memory limit of ${memory_limit} MB reached"
            break
        fi
    fi
    now=$(date +%s)
    if [ $((now - start_time)) -gt "$time_limit" ]; then
        kill -9 "$process_id" 2>/dev/null
        reason="time limit of ${time_limit} s reached"
        break
    fi
    sleep 0.1
done

wait "$process_id" 2>/dev/null
exit_code=$?
elapsed=$(( $(date +%s) - start_time ))

if [ -n "$reason" ]; then
    echo "STOPPED: $reason (peak ${peak} MB, ${elapsed} s)"
    exit 137
fi
echo "finished: exit ${exit_code}, peak ${peak} MB, ${elapsed} s"
exit $exit_code

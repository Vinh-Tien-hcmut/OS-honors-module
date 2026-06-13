#!/usr/bin/env bash
set -euo pipefail

mkdir -p logs metrics obj
make all

datasets=(
  "data/dataset1_basic.csv|Basic 2-txn deadlock|logs/sim1.log|metrics/metrics1.csv|"
  "data/dataset2_threeway.csv|3-way cycle|logs/sim2.log|metrics/metrics2.csv|"
  "data/dataset3_nodeadlock.csv|No-deadlock baseline|logs/sim3.log|metrics/metrics3.csv|"
  "data/dataset4_fiveway.csv|5-way cycle|logs/sim4.log|metrics/metrics4.csv|"
  "data/dataset5_cycle10.csv|10-way single cycle|logs/sim5.log|metrics/metrics5.csv|"
  "data/dataset6_multi_cycle20.csv|20 txns - 4 independent cycles|logs/sim6.log|metrics/metrics6.csv|"
  "data/dataset7_mixed20.csv|20 txns - mixed workload|logs/sim7.log|metrics/metrics7.csv|"
  "data/dataset8_cycle15.csv|15-way single cycle|logs/sim8.log|metrics/metrics8.csv|"
  "data/dataset9_cascading20.csv|20 txns - cascading deadlocks|logs/sim9.log|metrics/metrics9.csv|"
  "data/dataset10_cycles30.csv|30 txns - 6 independent cycles|logs/sim10.log|metrics/metrics10.csv|"
  "data/dataset11_heavy30.csv|30 txns - heavy mixed workload|logs/sim11.log|metrics/metrics11.csv|"
  "data/dataset12_random20.csv|20 txns - random interleaved|logs/sim12.log|metrics/metrics12.csv|"
  "data/dataset13_partial8.csv|8 txns - partial deadlock|logs/sim13.log|metrics/metrics13.csv|"
  "data/dataset14_star12.csv|12 txns - star topology|logs/sim14.log|metrics/metrics14.csv|"
  "data/dataset15_cycles25.csv|25 txns - 5 independent cycles|logs/sim15.log|metrics/metrics15.csv|"
  "data/dataset16_queue20.csv|20 txns - hotspot queue stress|logs/sim16.log|metrics/metrics16.csv|"
  "data/dataset17_chain20.csv|20 txns - chain wait no cycle|logs/sim17.log|metrics/metrics17.csv|"
  "data/dataset18_cycles40.csv|40 txns - 8 independent cycles|logs/sim18.log|metrics/metrics18.csv|"
  "data/dataset19_repeat25.csv|25 txns - 3 repeated cycles|logs/sim19.log|metrics/metrics19.csv|"
  "data/dataset20_cycles50.csv|50 txns - 10 independent cycles|logs/sim20.log|metrics/metrics20.csv|"
  "data/dataset21_priority_victim.csv|Priority victim policy|logs/sim21.log|metrics/metrics21.csv|configs/dataset21_priorities.csv"
  "data/dataset22_rollback_then_commit.csv|Rollback then commit|logs/sim22.log|metrics/metrics22.csv|"
  "data/dataset23_starvation.csv|Priority starvation stress|logs/sim23.log|metrics/metrics23.csv|configs/dataset23_priorities.csv"
  "data/dataset24_fifo_queue.csv|FIFO wait queue|logs/sim24.log|metrics/metrics24.csv|"
  "data/dataset25_multi_deadlock_simultaneous.csv|Multiple deadlocks|logs/sim25.log|metrics/metrics25.csv|"
  "data/dataset26_tiebreak_victim.csv|Deterministic victim tie-break|logs/sim26.log|metrics/metrics26.csv|"
  "data/dataset27_chain64.csv|64-resource chain no cycle|logs/sim27.log|metrics/metrics27.csv|"
  "data/dataset28_wait_not_deadlock.csv|Wait without deadlock|logs/sim28.log|metrics/metrics28.csv|"
)

idx=1
for item in "${datasets[@]}"; do
  IFS='|' read -r csv name log metrics_csv priority_config <<< "$item"
  printf '\n[%02d] %s\n' "$idx" "$name"
  if [[ -n "$priority_config" ]]; then
    ./deadlock_sim "$csv" "$log" "$metrics_csv" "$priority_config"
  else
    ./deadlock_sim "$csv" "$log" "$metrics_csv"
  fi
  test -s "$log"
  test -s "$metrics_csv"
  idx=$((idx + 1))
done

printf '\nAll done. Logs: ./logs   Metrics: ./metrics\n'

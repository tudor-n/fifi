#!/bin/bash
# usage: ./run_checks.sh [first_index]   - prints only pairs that touch or overlap
cd "$(dirname "$0")"
names=(chassis wheels motors tcst casters battery pico powerboard imu bms switch straps orings brackets shelves deck charger tubs outer phase2 dispframe headmounts chin)
P=$(python3 -c "
import re;s=open('check_fit.scad').read();m=re.search(r'P = \[(.*?)\];',s,re.S).group(1)
print(' '.join('%s,%s'%t for t in re.findall(r'\[(\d+),(\d+)\]',m)))")
i=0; for pr in $P; do a=${pr%,*}; b=${pr#*,};
  if [ $i -ge ${1:-0} ]; then
    out=$(openscad -o /tmp/fifi_check_$i.stl -D pair=$i -D '$fn=24' check_fit.scad 2>&1)
    if ! echo "$out" | grep -q "empty"; then echo "$i ${names[$a]} x ${names[$b]}: touch/overlap (see /tmp/fifi_check_$i.stl)"; fi
  fi; i=$((i+1)); done; echo "checked $i pairs"

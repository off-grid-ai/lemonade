#!/usr/bin/env bash
# check-clip.sh <clip> <width> <height> <frames>: right size, moving, no garbled frame (a garbled one jumps far from the next).
n=$(ffprobe -v error -count_packets -show_entries stream=width,height,nb_read_packets -of csv=p=0 "$1" | tr -d '\r')
d=$(ffmpeg -nostdin -v error -i "$1" -vf "signalstats,metadata=print:key=lavfi.signalstats.YDIF:file=-" -f null - | sed -n 's/.*YDIF=//p' | tail -n +2)
max=$(echo "$d" | sort -g | tail -n 1); mean=$(echo "$d" | awk '{s+=$1}END{print s/NR}')
[[ "$n" == "$2,$3,$4"* ]] && awk "BEGIN{exit !($mean>0.02 && $max<8)}" && { echo "ok clip $n, frame change mean $mean, biggest $max"; exit 0; }
echo "FAILED clip $n, frame change mean $mean, biggest $max"; exit 1

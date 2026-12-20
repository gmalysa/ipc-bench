#!/bin/bash

TRIALS=10

for size in 64 128 256 512 1024 2048 4096 8192; do
	for mode in m p t x c; do
		rm -r mode_${mode}
		mkdir mode_${mode}
		echo "size: ${size} mode: ${mode}"
		for iter in $(seq 1 1 ${TRIALS}); do
			./ipc-bench -c ipc_bench -p 0 -i 10000 -n ${size} -m ${mode} -f mode_${mode}
		done
	done
	./save_results.sh ${size} ryzen-single
done

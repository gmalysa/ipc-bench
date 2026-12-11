#!/bin/bash

if [[ -z "$1" ]]; then
	echo "Missing argument size, the size name prefix to use for data"
	exit
fi

size=$1
nfs_stem=/opt/nfs
dest_stem=.

for leaf in mode_m mode_p mode_t mode_x; do
	mkdir -p ${dest_stem}/${size}/${leaf}
	mv ${nfs_stem}/${leaf}/* ${dest_stem}/${size}/${leaf}
done

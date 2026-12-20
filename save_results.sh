#!/bin/bash

if [[ -z "$1" ]]; then
	echo "Missing argument size, the size name prefix to use for data"
	exit
fi

if [[ -z "$2" ]]; then
	echo "Missing argument data set name"
	exit
fi

size=$1
setname=$2

src_stem=/home/greg/git/ipc_profile
dest_stem=/home/greg/git/ipc_profile/data/${setname}

for leaf in mode_m mode_p mode_t mode_x mode_c; do
	mkdir -p ${dest_stem}/${size}/${leaf}
	mv ${src_stem}/${leaf}/* ${dest_stem}/${size}/${leaf}
done

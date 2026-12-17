#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <tee_client_api.h>
#include "bench_pta.h"

#include <linux/perf_event.h>
#include <sys/syscall.h>

#define DEFAULT_ITERATIONS 1000

// Not the pTA
#define BENCH_TA_UUID { 0x5b0b19fc, 0x0d20, 0x4365, \
	{0x8a, 0x75, 0x2a, 0xf8, 0x6b, 0xd6, 0xd7, 0x86 } }

struct perf_read_format {
	uint64_t value;
	uint64_t time_enabled;
};

static struct perf_read_format inst[2];
static struct perf_read_format cycles[2];
static struct timespec times[2];
static int fd[2];

static size_t iterations = DEFAULT_ITERATIONS;

void perf_init(void) {
	struct perf_event_attr attr;

	memset(&attr, 0, sizeof(attr));
	attr.type = PERF_TYPE_HARDWARE;
	attr.config = PERF_COUNT_HW_CPU_CYCLES;
	attr.size = PERF_ATTR_SIZE_VER5;
	attr.read_format = PERF_FORMAT_TOTAL_TIME_ENABLED;
	attr.exclude_kernel = 0;
	attr.exclude_hv = 0;
	attr.disabled = 0;
	attr.inherit = 1;

	fd[0] = syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
	if (fd[0] < 0) {
		printf("failed to create perf event for cpu cycles\n");
		exit(1);
	}

	attr.config = PERF_COUNT_HW_INSTRUCTIONS;
	fd[1] = syscall(SYS_perf_event_open, &attr, 0, -1, -1, 0);
	if (fd[1] < 0) {
		printf("failed to create perf event for instructions\n");
		exit(1);
	}
}

void perf_start(void) {
	read(fd[0], &cycles[0], sizeof(cycles[0]));
	read(fd[1], &inst[0], sizeof(inst[0]));
	clock_gettime(CLOCK_MONOTONIC, &times[0]);
}

void perf_finish(void) {
	read(fd[0], &cycles[1], sizeof(cycles[1]));
	read(fd[1], &inst[1], sizeof(inst[1]));
	clock_gettime(CLOCK_MONOTONIC, &times[1]);
}

uint64_t get_ts(struct timespec *ts) {
	return ts->tv_sec * 1000000000 + ts->tv_nsec;
}

void perf_summary(void) {
	printf("iterations %zu\n", iterations);
	printf("cycles %zu, instructions %zu\n", cycles[1].value - cycles[0].value,
		inst[1].value - inst[0].value);
	printf("time %zu\n", get_ts(&times[1]) - get_ts(&times[0]));
}

void usage(void) {
	printf("\n");
	printf("  ./optee-bench [opts]\n");
	printf("\n");
	printf(" -h               Show this help\n");
	printf(" -i [num]         Run for num iterations (default: 1000)\n");
	printf(" -t               Use the TA (default: use pTA)\n");
	printf("\n");
	exit(1);
}

int main(int argc, char **argv) {
	TEEC_UUID ta_uuid = BENCH_TA_UUID;
	TEEC_UUID pta_uuid = PTA_BENCH_UUID;
	int use_pta = 1;
	TEEC_Context ctx;
	TEEC_Session session;
	TEEC_Result res;
	TEEC_Operation op;
	uint32_t origin;
	int ret = 0;
	size_t i;
	int opt;

	while ((opt = getopt(argc, argv, "thi:")) != -1) {
		switch (opt) {
		case 'h':
			usage();
			break;
		case 'i':
			iterations = strtoul(optarg, NULL, 0);
			break;
		case 't':
			use_pta = 0;
			break;
		}
	}

	perf_init();

	res = TEEC_InitializeContext(NULL, &ctx);
	if (TEEC_SUCCESS != res) {
		printf("Failed initialize TEE Client context\n");
		ret = 3;
		goto done;
	}

	res = TEEC_OpenSession(&ctx, &session, (use_pta ? &pta_uuid : &ta_uuid),
		TEEC_LOGIN_PUBLIC, NULL, NULL, &origin);
	if (TEEC_SUCCESS != res) {
		printf("Failed to open TA session\n");
		ret = 1;
		goto finalize;
	}

	perf_start();

	for (i = 0; i < iterations; ++i) {
		memset(&op, 0, sizeof(op));
		res = TEEC_InvokeCommand(&session, 0, &op, &origin);
		if (TEEC_SUCCESS != res) {
			printf("Command error\n");
			ret = 2;
			goto cleanup;
		}
	}

	perf_finish();
	perf_summary();
	return 0;

cleanup:
	TEEC_CloseSession(&session);
finalize:
	TEEC_FinalizeContext(&ctx);
done:
	return ret;
}

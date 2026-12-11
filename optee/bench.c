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

#define ITERATIONS 100000

struct perf_read_format {
	uint64_t value;
	uint64_t time_enabled;
};

static struct perf_read_format inst[2];
static struct perf_read_format cycles[2];
static struct timespec times[2];
static int fd[2];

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
	printf("iterations %u\n", ITERATIONS);
	printf("cycles %zu, instructions %zu\n", cycles[1].value - cycles[0].value,
		inst[1].value - inst[0].value);
	printf("time %zu\n", get_ts(&times[1]) - get_ts(&times[0]));
}

int main(int argc, char **argv) {
	TEEC_UUID uuid = PTA_BENCH_UUID;
	TEEC_Context ctx;
	TEEC_Session session;
	TEEC_Result res;
	TEEC_Operation op;
	uint32_t origin;
	int ret = 0;
	size_t i;

	perf_init();

	res = TEEC_InitializeContext(NULL, &ctx);
	if (TEEC_SUCCESS != res) {
		printf("Failed initialize TEE Client context\n");
		ret = 3;
		goto done;
	}

	res = TEEC_OpenSession(&ctx, &session, &uuid, TEEC_LOGIN_PUBLIC, NULL, NULL, &origin);
	if (TEEC_SUCCESS != res) {
		printf("Failed to open TA session\n");
		ret = 1;
		goto finalize;
	}

	perf_start();

	for (i = 0; i < ITERATIONS; ++i) {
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

#include <kernel/pseudo_ta.h>
#include "bench_pta.h"

#define PTA_NAME "simple_bench.pta"

static TEE_Result bench_invoke(void *session __unused, uint32_t cmd __unused,
	uint32_t param_types __unused, TEE_Param params[TEE_NUM_PARAMS] __unused)
{
	return TEE_SUCCESS;
}

pseudo_ta_register(
	.uuid = PTA_BENCH_UUID,
	.name = PTA_NAME,
	.flags = PTA_DEFAULT_FLAGS,
	.invoke_command_entry_point = bench_invoke
);

#include <tee_internal_api.h>

TEE_Result TA_CreateEntryPoint(void) {
	return TEE_SUCCESS;
}

void TA_DestroyEntryPoint(void) {}

TEE_Result TA_OpenSessionEntryPoint(uint32_t pt __unused,
	TEE_Param params[TEE_NUM_PARAMS] __unused, void **session __unused)
{
	return TEE_SUCCESS;
}

void TA_CloseSessionEntryPoint(void *session __unused) {}

TEE_Result TA_InvokeCommandEntryPoint(void *session __unused, uint32_t cmd __unused,
	uint32_t pt, TEE_Param params[TEE_NUM_PARAMS] __unused)
{
	return TEE_SUCCESS;
}

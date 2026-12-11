#ifndef __USER_TA_HEADER_DEFINES_H
#define __USER_TA_HEADER_DEFINES_H

#define TA_UUID { 0x5b0b19fc, 0x0d20, 0x4365, \
	{0x8a, 0x75, 0x2a, 0xf8, 0x6b, 0xd6, 0xd7, 0x86 } }

#define TA_FLAGS TA_FLAG_SINGLE_INSTANCE

#define TA_STACK_SIZE (4 * 1024)
#define TA_DATA_SIZE (4 * 1024)

#endif

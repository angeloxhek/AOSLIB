/* Declarations for the vfs_test_* helpers defined in mock_aos.c. */
#ifndef MOCK_AOS_H
#define MOCK_AOS_H

#include <stdint.h>

/* Register an in-memory file; returns 0+ index or -1. */
int vfs_test_register_file(const char* path, const uint8_t* data, uint64_t size);
void vfs_test_clear(void);

#endif /* MOCK_AOS_H */

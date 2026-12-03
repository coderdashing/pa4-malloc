#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "vmlib.h"

#define NUM_VARS   12
#define FREE_COUNT 6

static unsigned char pattern_for(size_t id) {
    return (unsigned char)((id * 37 + 13) & 0xFF);
}

static void check_payload(void *ptr, size_t size, unsigned char expected) {
    unsigned char *bytes = (unsigned char *)ptr;
    for (size_t i = 0; i < size; i++) {
        assert(bytes[i] == expected);
    }
}

static void shuffle(size_t *arr, size_t n, unsigned int seed) {
    if (n < 2) return;
    srand(seed);
    for (size_t i = n - 1; i > 0; i--) {
        size_t j = (size_t)rand() % (i + 1);
        size_t tmp = arr[i];
        arr[i] = arr[j];
        arr[j] = tmp;
    }
}

/*
 * Calls vmfree(ptr) while capturing stderr.
 * expect_error == 1: asserts exact "free: invalid pointer\n" on stderr.
 * expect_error == 0: asserts nothing is written to stderr.
 */
static void check_vmfree(void *ptr, int expect_error) {
    int pipefd[2];
    assert(pipe(pipefd) == 0);

    fflush(stderr);
    int saved_stderr = dup(STDERR_FILENO);
    assert(saved_stderr != -1);
    assert(dup2(pipefd[1], STDERR_FILENO) != -1);
    close(pipefd[1]);

    vmfree(ptr);
    fflush(stderr);

    assert(dup2(saved_stderr, STDERR_FILENO) != -1);
    close(saved_stderr);

    char buf[128];
    size_t total = 0;
    ssize_t n;
    while (total < sizeof(buf) - 1 &&
           (n = read(pipefd[0], buf + total, sizeof(buf) - 1 - total)) > 0) {
        total += (size_t)n;
    }
    buf[total] = '\0';
    close(pipefd[0]);

    if (expect_error) {
        assert(strcmp(buf, "free: invalid pointer\n") == 0);
    } else {
        assert(total == 0);
    }
}

int main(int argc, char **argv) {
    size_t heap_len   = (argc > 1) ? strtoul(argv[1], NULL, 10) : 4096;
    unsigned int seed = (argc > 2) ? (unsigned int)strtoul(argv[2], NULL, 10) : 1;

    size_t sizes[NUM_VARS] = {
        16, 7, 32, 13, 48, 17,
        64, 25, 96, 53, 128, 77
    };

    void *ptrs[NUM_VARS] = {0};
    int alive[NUM_VARS]  = {0};
    size_t order[NUM_VARS];

    vminit(heap_len);

    // Check vmfree(NULL) before any allocations
    check_vmfree(NULL, 1);

    // 1. Allocate all variables and write unique byte patterns
    for (size_t i = 0; i < NUM_VARS; i++) {
        ptrs[i] = vmalloc(sizes[i]);
        assert(ptrs[i] != NULL);
        memset(ptrs[i], pattern_for(i), sizes[i]);
        alive[i] = 1;
        order[i] = i;
    }

    // 2. Shuffle indices and free FREE_COUNT valid blocks (must NOT print error)
    shuffle(order, NUM_VARS, seed);
    printf("[firstfit] heap=%zu seed=%u | freeing %d indices:",
           heap_len, seed, FREE_COUNT);
    for (size_t k = 0; k < FREE_COUNT; k++) {
        size_t idx = order[k];
        printf(" %zu", idx);
        check_vmfree(ptrs[idx], 0);
        ptrs[idx] = NULL;
        alive[idx] = 0;
    }
    printf("\n");

    // Check vmfree(NULL) again mid-run (proves it isn't hardcoded to run once)
    check_vmfree(NULL, 1);

    // 3. Verify all remaining live variables were not corrupted
    for (size_t i = 0; i < NUM_VARS; i++) {
        if (alive[i]) {
            check_payload(ptrs[i], sizes[i], pattern_for(i));
        }
    }

    // 4. Reallocate into freed holes
    size_t realloc_sizes[FREE_COUNT] = { 16, 19, 32, 45, 64, 11 };
    for (size_t k = 0; k < FREE_COUNT; k++) {
        size_t idx = order[k];
        sizes[idx] = realloc_sizes[k];
        ptrs[idx] = vmalloc(sizes[idx]);
        assert(ptrs[idx] != NULL);
        memset(ptrs[idx], pattern_for(idx + 100), sizes[idx]);
        alive[idx] = 1;
    }

    // 5. Verify all live variables
    for (size_t i = 0; i < NUM_VARS; i++) {
        unsigned char expected = pattern_for(i);
        for (size_t k = 0; k < FREE_COUNT; k++) {
            if (order[k] == i) {
                expected = pattern_for(i + 100);
                break;
            }
        }
        check_payload(ptrs[i], sizes[i], expected);
    }

    // 6. Clean up (valid frees must remain silent on stderr)
    for (size_t i = 0; i < NUM_VARS; i++) {
        check_vmfree(ptrs[i], 0);
    }
    check_vmfree(NULL, 1);
    vmdestroy();

    printf("[firstfit] PASS (heap=%zu, seed=%u)\n", heap_len, seed);
    return 0;
}

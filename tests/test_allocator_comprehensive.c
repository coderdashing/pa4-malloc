#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "vmlib.h"

#define MAX_BLOCKS   512
#define CHURN_CYCLES 25

/* Deterministic non-zero byte fingerprint per allocation ID */
static unsigned char pattern_for(size_t id) {
    return (unsigned char)((id * 41u + 19u) & 0xFFu);
}

/* Fill requested payload bytes without touching alignment padding */
static void fill_payload(void *ptr, size_t size, size_t id) {
    if (ptr != NULL && size > 0) {
        memset(ptr, pattern_for(id), size);
    }
}

/* Verify that every byte in the requested payload matches its fingerprint */
static void verify_payload(const void *ptr, size_t size, size_t id) {
    assert(ptr != NULL);
    const unsigned char *bytes = (const unsigned char *)ptr;
    unsigned char expected = pattern_for(id);
    for (size_t i = 0; i < size; i++) {
        assert(bytes[i] == expected);
    }
}

/* Reproducible Fisher-Yates shuffle */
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
 * Captures stderr during a single vmfree() call:
 * - If expect_error == 1 (NULL): requires exact "free: invalid pointer\n"
 * - If expect_error == 0 (valid ptr): requires completely silent stderr
 */
static void checked_vmfree(void *ptr, int expect_error) {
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

/*
 * Fills the entire managed heap with blocks of `req_size` until vmalloc returns NULL.
 * Returns the number of blocks that fit.
 */
static size_t fill_heap_uniform(void **ptrs, size_t max_n, size_t req_size, size_t id_offset) {
    size_t count = 0;
    while (count < max_n) {
        void *p = vmalloc(req_size);
        if (p == NULL) {
            break;
        }
        ptrs[count] = p;
        fill_payload(p, req_size, id_offset + count);
        count++;
    }
    return count;
}

int main(int argc, char **argv) {
    /*
     * Optional CLI args:
     *   argv[1]: heap size in bytes (default 4096; pass small values like 64 or 256 to test tight heaps)
     *   argv[2]: PRNG seed for randomized free/realloc order (default 42)
     */
    size_t heap_len   = (argc > 1) ? strtoul(argv[1], NULL, 10) : 4096;
    unsigned int seed = (argc > 2) ? (unsigned int)strtoul(argv[2], NULL, 10) : 42;

    printf("[comprehensive] Starting tests (requested heap=%zu, seed=%u)\n",
           heap_len, seed);

    /* =========================================================================
     * TEST 1: Empty / Zero-Size Heap & Pre-Initialization Edge Cases
     * ========================================================================= */
    assert(vmalloc(0) == NULL);
    checked_vmfree(NULL, 1);

    /* Initialize the single contiguous heap region for this run */
    vminit(heap_len);

    /* Zero-byte and impossibly oversized requests must fail cleanly with NULL */
    assert(vmalloc(0) == NULL);
    assert(vmalloc(heap_len + 4096) == NULL);
    assert(vmalloc((size_t)-1) == NULL); /* Overflow guard check */
    checked_vmfree(NULL, 1);

    /* =========================================================================
     * TEST 2: Limited Heap Exhaustion, Out-of-Space NULL, & Same-Size Reuse
     * ========================================================================= */
    void *ptrs[MAX_BLOCKS] = {0};
    size_t sizes[MAX_BLOCKS] = {0};
    const size_t base_req = 21; /* Non-multiple of 8/16 and non-power of 2 */

    size_t baseline_cap = fill_heap_uniform(ptrs, MAX_BLOCKS, base_req, 0);
    assert(baseline_cap >= 1);

    /* Heap is now full: an additional request must return NULL without corrupting live data */
    assert(vmalloc(base_req) == NULL);
    for (size_t i = 0; i < baseline_cap; i++) {
        verify_payload(ptrs[i], base_req, i);
    }

    /* Free one middle block while the rest of the heap is full, then re-request the exact same size */
    size_t victim = baseline_cap / 2;
    checked_vmfree(ptrs[victim], 0);
    ptrs[victim] = NULL;

    /* vmfree(NULL) mid-run must still emit the exact stderr message without disturbing neighbors */
    checked_vmfree(NULL, 1);

    void *reused = vmalloc(base_req);
    assert(reused != NULL);
    ptrs[victim] = reused;
    fill_payload(ptrs[victim], base_req, 999);

    for (size_t i = 0; i < baseline_cap; i++) {
        size_t expected_id = (i == victim) ? 999 : i;
        verify_payload(ptrs[i], base_req, expected_id);
    }

    /* Free everything to reset the heap */
    for (size_t i = 0; i < baseline_cap; i++) {
        checked_vmfree(ptrs[i], 0);
        ptrs[i] = NULL;
    }

    /* =========================================================================
     * TEST 3: Custom-Heap Memory Leak & Coalescing Verification Across Churn
     * =========================================================================
     * If blocks leak (fail to coalesce or fail to return to free lists/bins),
     * the maximum number of uniform blocks or a single large block will shrink.
     */
    size_t order[MAX_BLOCKS];
    for (size_t cycle = 0; cycle < CHURN_CYCLES; cycle++) {
        size_t count = 0;

        /* Allocate mixed sizes (multiples of 16, non-multiples of 16, powers of 2, off-by-one boundaries) */
        size_t probe_sizes[] = { 1, 7, 15, 16, 17, 24, 31, 32, 33, 48, 64, 65, 96, 128, 129, 256 };
        size_t num_probes = sizeof(probe_sizes) / sizeof(probe_sizes[0]);

        for (size_t p = 0; p < num_probes && count < MAX_BLOCKS; p++) {
            void *blk = vmalloc(probe_sizes[p]);
            if (blk == NULL) {
                break; /* Stop gracefully if the user passed a very small limited heap */
            }
            ptrs[count] = blk;
            sizes[count] = probe_sizes[p];
            fill_payload(blk, sizes[count], cycle * 100 + count);
            order[count] = count;
            count++;
        }

        /* Shuffle and free half of the blocks in random order */
        shuffle(order, count, seed + (unsigned int)cycle);
        size_t half = count / 2;
        for (size_t k = 0; k < half; k++) {
            size_t idx = order[k];
            checked_vmfree(ptrs[idx], 0);
            ptrs[idx] = NULL;
        }

        /* Verify surviving blocks were not overwritten during splitting/freeing */
        for (size_t k = half; k < count; k++) {
            size_t idx = order[k];
            verify_payload(ptrs[idx], sizes[idx], cycle * 100 + idx);
        }

        /* Reallocate into freed holes with varied sizes */
        for (size_t k = 0; k < half; k++) {
            size_t idx = order[k];
            size_t new_sz = (sizes[idx] > 8) ? (sizes[idx] - 3) : 8;
            void *blk = vmalloc(new_sz);
            if (blk != NULL) {
                ptrs[idx] = blk;
                sizes[idx] = new_sz;
                fill_payload(blk, new_sz, cycle * 100 + idx + 50);
            }
        }

        /* Verify all live blocks, then free all of them */
        for (size_t i = 0; i < count; i++) {
            if (ptrs[i] != NULL) {
                checked_vmfree(ptrs[i], 0);
                ptrs[i] = NULL;
            }
        }
    }

    /* Confirm full heap capacity was recovered with zero internal heap leaks */
    size_t post_churn_cap = fill_heap_uniform(ptrs, MAX_BLOCKS, base_req, 5000);
    assert(post_churn_cap == baseline_cap);

    for (size_t i = 0; i < post_churn_cap; i++) {
        verify_payload(ptrs[i], base_req, 5000 + i);
        checked_vmfree(ptrs[i], 0);
        ptrs[i] = NULL;
    }

    checked_vmfree(NULL, 1);
    vmdestroy();

    printf("[comprehensive] PASS (baseline_cap=%zu, post_churn_cap=%zu)\n",
           baseline_cap, post_churn_cap);
    return 0;
}

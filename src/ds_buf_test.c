#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "ds_buf.h"

#define ASSERT(cond,...)    do { \
  if (!((cond))) { \
    printf ("%s:%i [%s()]: ", __FILE__, __LINE__, __func__); \
    printf (__VA_ARGS__); \
    printf ("\n"); \
    goto cleanup; \
  } \
} while (0)

// Check capacity, used length and contents in one go. Prints the reason for
// any mismatch.
static bool check_state (ds_buf_t *buf, size_t cap,
                         const void *expected, size_t len)
{
  bool error = true;
  void *data = NULL;
  size_t data_len = SIZE_MAX;
  size_t tmp = 0;

  ASSERT ((tmp = ds_buf_capacity (buf)) == cap,
          "Expected capacity %zu, got %zu", cap, tmp);
  ASSERT ((tmp = ds_buf_used (buf)) == len,
          "Expected used %zu, got %zu", len, tmp);
  ASSERT (ds_buf_get (buf, &data, &data_len), "Failed to get data");
  ASSERT (data_len == len, "Expected length %zu, got %zu", len, data_len);
  if (len) {
    ASSERT (data != NULL, "Got NULL data with length %zu", len);
    ASSERT (memcmp (data, expected, len) == 0, "Data mismatch");
  }

  error = false;
cleanup:
  return !error;
}

// Call check_state() and report the line of the caller on failure.
#define CHECK_STATE(buf, cap, expected, len) \
  ASSERT (check_state (buf, cap, expected, len), "Unexpected buffer state")

static bool basic_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  size_t tmp = 0;

  ASSERT (buf = ds_buf_new (5), "Failed to create new ds_buf_t instance");
  CHECK_STATE (buf, 5, "", 0);

  ASSERT ((tmp = ds_buf_store (buf, "012", 3)) == 3,
          "Expected 3, got %zu", tmp);
  ASSERT ((tmp = ds_buf_store (buf, "012", 3)) == 0,
          "Expected overrun to return 0, got %zu", tmp);
  CHECK_STATE (buf, 5, "012", 3);

  ASSERT ((tmp = ds_buf_expand (buf, 5)) == 10, "Expected 10, got %zu", tmp);
  CHECK_STATE (buf, 10, "012", 3);

  ASSERT ((tmp = ds_buf_store (buf, "3456789", 7)) == 10,
          "Expected 10, got %zu", tmp);
  CHECK_STATE (buf, 10, "0123456789", 10);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool new_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  static const size_t sizes[] = { 1, 2, 16, 4096, 1024 * 1024 };

  ASSERT ((buf = ds_buf_new (0)) == NULL, "Zero capacity must fail");

  // Far more than can be allocated. SIZE_MAX itself is avoided because
  // valgrind reports it as a "fishy" argument to malloc().
  ASSERT ((buf = ds_buf_new (SIZE_MAX / 2)) == NULL,
          "Impossible allocation must fail");

  for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
    ASSERT (buf = ds_buf_new (sizes[i]), "Failed to create %zu", sizes[i]);
    CHECK_STATE (buf, sizes[i], "", 0);
    ds_buf_del (buf);
    buf = NULL;
  }

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool boundary_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  size_t tmp = 0;

  ASSERT (buf = ds_buf_new (4), "Failed to create buffer");

  // One byte too many into an empty buffer.
  ASSERT ((tmp = ds_buf_store (buf, "abcde", 5)) == 0,
          "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 4, "", 0);

  // Fill to exactly capacity, one byte at a time.
  for (size_t i = 0; i < 4; i++) {
    ASSERT ((tmp = ds_buf_store (buf, &"abcd"[i], 1)) == i + 1,
            "Expected %zu, got %zu", i + 1, tmp);
  }
  CHECK_STATE (buf, 4, "abcd", 4);

  ASSERT ((tmp = ds_buf_store (buf, "e", 1)) == 0, "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 4, "abcd", 4);

  // A zero length is an error, as is NULL data.
  ASSERT ((tmp = ds_buf_store (buf, "e", 0)) == 0, "Expected 0, got %zu", tmp);
  ASSERT ((tmp = ds_buf_store (buf, NULL, 0)) == 0, "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 4, "abcd", 4);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool overflow_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  size_t tmp = 0;
  void *before = NULL;
  void *after = NULL;
  size_t len = 0;

  ASSERT (buf = ds_buf_new (8), "Failed to create buffer");
  ASSERT (ds_buf_store (buf, "abc", 3) == 3, "Failed to store");

  // used + data_len wraps around size_t. A naive bounds check accepts these.
  ASSERT ((tmp = ds_buf_store (buf, "x", SIZE_MAX)) == 0,
          "Expected 0, got %zu", tmp);
  ASSERT ((tmp = ds_buf_store (buf, "x", SIZE_MAX - 2)) == 0,
          "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 8, "abc", 3);

  ASSERT (ds_buf_get (buf, &before, &len), "Failed to get data");

  // capacity + additional_capacity wraps around size_t.
  ASSERT ((tmp = ds_buf_expand (buf, SIZE_MAX)) == 0,
          "Expected 0, got %zu", tmp);
  ASSERT ((tmp = ds_buf_expand (buf, SIZE_MAX - 7)) == 0,
          "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 8, "abc", 3);

  // No wrap, but the allocation cannot succeed.
  ASSERT ((tmp = ds_buf_expand (buf, SIZE_MAX / 2 - 16)) == 0,
          "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, 8, "abc", 3);

  // Unchanged includes the data not having moved.
  ASSERT (ds_buf_get (buf, &after, &len), "Failed to get data");
  ASSERT (after == before, "Data moved on failed expand");

  // The buffer must still be usable after all those failures.
  ASSERT ((tmp = ds_buf_store (buf, "defgh", 5)) == 8,
          "Expected 8, got %zu", tmp);
  CHECK_STATE (buf, 8, "abcdefgh", 8);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool reset_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  size_t tmp = 0;

  ASSERT (buf = ds_buf_new (6), "Failed to create buffer");

  ds_buf_reset (buf);
  CHECK_STATE (buf, 6, "", 0);

  ASSERT (ds_buf_store (buf, "abcdef", 6) == 6, "Failed to store");
  ds_buf_reset (buf);
  CHECK_STATE (buf, 6, "", 0);

  // The full capacity is available again, starting at the beginning.
  ASSERT ((tmp = ds_buf_store (buf, "UVWXYZ", 6)) == 6,
          "Expected 6, got %zu", tmp);
  CHECK_STATE (buf, 6, "UVWXYZ", 6);

  // Reset keeps an expanded capacity.
  ASSERT (ds_buf_expand (buf, 4) == 10, "Failed to expand");
  ds_buf_reset (buf);
  ds_buf_reset (buf);
  CHECK_STATE (buf, 10, "", 0);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool expand_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  size_t tmp = 0;
  size_t cap = 1;
  unsigned char expected[4096];
  size_t used = 0;

  ASSERT (buf = ds_buf_new (cap), "Failed to create buffer");

  // Expanding by zero is an error.
  ASSERT ((tmp = ds_buf_expand (buf, 0)) == 0, "Expected 0, got %zu", tmp);
  CHECK_STATE (buf, cap, "", 0);

  // Grow repeatedly, which is likely to move the underlying allocation, and
  // check that earlier data survives each time.
  for (size_t step = 1; used + step <= sizeof expected; step = step * 2 + 1) {
    if (used + step > cap) {
      size_t extra = used + step - cap;
      ASSERT ((tmp = ds_buf_expand (buf, extra)) == cap + extra,
              "Expected %zu, got %zu", cap + extra, tmp);
      cap += extra;
      CHECK_STATE (buf, cap, expected, used);
    }
    memset (&expected[used], (int)step & 0xff, step);
    ASSERT ((tmp = ds_buf_store (buf, &expected[used], step)) == used + step,
            "Expected %zu, got %zu", used + step, tmp);
    used += step;
    CHECK_STATE (buf, cap, expected, used);
  }

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool binary_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  unsigned char src[256];
  unsigned char expected[256];

  for (size_t i = 0; i < sizeof src; i++)
    src[i] = expected[i] = (unsigned char)i;

  ASSERT (buf = ds_buf_new (sizeof src), "Failed to create buffer");
  ASSERT (ds_buf_store (buf, src, sizeof src) == sizeof src,
          "Failed to store");

  // The buffer must hold a copy, not a reference to the caller's memory.
  memset (src, 0xaa, sizeof src);
  CHECK_STATE (buf, sizeof expected, expected, sizeof expected);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool independence_test (void)
{
  bool error = true;
  ds_buf_t *a = NULL;
  ds_buf_t *b = NULL;

  ASSERT (a = ds_buf_new (4), "Failed to create first buffer");
  ASSERT (b = ds_buf_new (8), "Failed to create second buffer");

  ASSERT (ds_buf_store (a, "aaaa", 4) == 4, "Failed to store");
  ASSERT (ds_buf_store (b, "bbbb", 4) == 4, "Failed to store");
  CHECK_STATE (a, 4, "aaaa", 4);
  CHECK_STATE (b, 8, "bbbb", 4);

  ds_buf_reset (a);
  ASSERT (ds_buf_expand (a, 4) == 8, "Failed to expand");
  CHECK_STATE (b, 8, "bbbb", 4);

  ds_buf_del (a);
  a = NULL;
  CHECK_STATE (b, 8, "bbbb", 4);

  error = false;
cleanup:
  ds_buf_del (a);
  ds_buf_del (b);
  return !error;
}

// Pointers from _get() stay valid across _store() and _reset(), and may be
// passed back to _store().
static bool pointer_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  void *data = NULL;
  void *again = NULL;
  const char *old = NULL;
  size_t len = 0;
  size_t tmp = 0;

  ASSERT (buf = ds_buf_new (16), "Failed to create buffer");
  ASSERT (ds_buf_store (buf, "abcd", 4) == 4, "Failed to store");
  ASSERT (ds_buf_get (buf, &data, &len), "Failed to get data");
  old = data;

  // Append the buffer's own contents to itself.
  ASSERT ((tmp = ds_buf_store (buf, old, 4)) == 8, "Expected 8, got %zu", tmp);
  CHECK_STATE (buf, 16, "abcdabcd", 8);
  ASSERT (ds_buf_get (buf, &again, &len), "Failed to get data");
  ASSERT (again == data, "Data moved on store");

  ds_buf_reset (buf);
  ASSERT (ds_buf_get (buf, &again, &len), "Failed to get data");
  ASSERT (again == data, "Data moved on reset");

  // Source and destination are the same address.
  ASSERT ((tmp = ds_buf_store (buf, old, 8)) == 8, "Expected 8, got %zu", tmp);
  CHECK_STATE (buf, 16, "abcdabcd", 8);

  // Drop the first two bytes. Source and destination partly overlap, which
  // memcpy() does not allow.
  ds_buf_reset (buf);
  ASSERT ((tmp = ds_buf_store (buf, old + 2, 6)) == 6,
          "Expected 6, got %zu", tmp);
  CHECK_STATE (buf, 16, "cdabcd", 6);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

static bool bad_args_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  void *data = NULL;
  size_t len = 0;
  size_t tmp = 0;

  // NULL instance.
  ds_buf_del (NULL);
  ds_buf_reset (NULL);
  ASSERT ((tmp = ds_buf_store (NULL, "a", 1)) == 0, "Got %zu", tmp);
  ASSERT ((tmp = ds_buf_capacity (NULL)) == 0, "Got %zu", tmp);
  ASSERT ((tmp = ds_buf_used (NULL)) == 0, "Got %zu", tmp);
  ASSERT ((tmp = ds_buf_expand (NULL, 1)) == 0, "Got %zu", tmp);
  ASSERT (!ds_buf_get (NULL, &data, &len), "get(NULL buf) succeeded");

  // NULL data and output parameters.
  ASSERT (buf = ds_buf_new (4), "Failed to create buffer");
  ASSERT (ds_buf_store (buf, "ab", 2) == 2, "Failed to store");
  ASSERT ((tmp = ds_buf_store (buf, NULL, 1)) == 0, "Got %zu", tmp);
  ASSERT (!ds_buf_get (buf, NULL, &len), "get(NULL dst) succeeded");
  ASSERT (!ds_buf_get (buf, &data, NULL), "get(NULL dst_len) succeeded");
  CHECK_STATE (buf, 4, "ab", 2);

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

// Small deterministic generator so that any failure is reproducible.
static uint32_t next_rand (uint32_t *state)
{
  *state = *state * 1664525u + 1013904223u;
  return *state >> 16;
}

// Perform random operations and compare against a simple model after each.
static bool random_test (void)
{
  bool error = true;
  ds_buf_t *buf = NULL;
  static unsigned char model[8192];
  unsigned char chunk[64];
  uint32_t state = 12345;
  size_t cap = 16;
  size_t used = 0;
  size_t op = 0;

  ASSERT (buf = ds_buf_new (cap), "Failed to create buffer");

  for (op = 0; op < 20000; op++) {
    uint32_t choice = next_rand (&state) % 100;

    if (choice < 80) {
      size_t len = 1 + next_rand (&state) % sizeof chunk;
      for (size_t i = 0; i < len; i++)
        chunk[i] = (unsigned char)next_rand (&state);

      size_t expected = len <= cap - used ? used + len : 0;
      size_t got = ds_buf_store (buf, chunk, len);
      ASSERT (got == expected, "op %zu: store expected %zu, got %zu",
              op, expected, got);
      if (expected) {
        memcpy (&model[used], chunk, len);
        used = expected;
      }
    } else if (choice < 95) {
      size_t extra = 1 + next_rand (&state) % 32;
      if (cap + extra <= sizeof model) {
        size_t got = ds_buf_expand (buf, extra);
        ASSERT (got == cap + extra, "op %zu: expand expected %zu, got %zu",
                op, cap + extra, got);
        cap += extra;
      }
    } else {
      ds_buf_reset (buf);
      used = 0;
    }

    ASSERT (check_state (buf, cap, model, used), "Failed at op %zu", op);
  }

  error = false;
cleanup:
  ds_buf_del (buf);
  return !error;
}

int main (void)
{
  static const struct {
    const char *name;
    bool (*fptr) (void);
  } tests[] = {
#define TEST(x) { #x, x }

    TEST(basic_test),
    TEST(new_test),
    TEST(boundary_test),
    TEST(overflow_test),
    TEST(reset_test),
    TEST(expand_test),
    TEST(binary_test),
    TEST(independence_test),
    TEST(pointer_test),
    TEST(bad_args_test),
    TEST(random_test),

#undef TEST
  };
  static const size_t ntests = sizeof tests / sizeof tests[0];

  int nfails = 0;

  for (size_t i=0; i < ntests; i++) {
    // Printed and flushed first so that a crash identifies the test.
    printf ("%zu: %20s: ", i, tests[i].name);
    fflush (stdout);
    const char *msg = tests[i].fptr () ? "PASSED" : (nfails++, "FAILED");
    printf ("%s\n", msg);
  }

  return nfails;
}


#ifndef H_DS_BUF
#define H_DS_BUF

#include <stdlib.h>
#include <stdbool.h>

// Provide an expandable buffer for raw bytes. It stores a capacity (how many
// bytes it has allocated) and a count of the number of bytes that are used in
// that capacity.
//
// Any attempt to create a capacity of zero results in an error.
typedef struct ds_buf_t ds_buf_t;

#ifdef __cplusplus
extern "C" {
#endif

  // Create a new buffer with specified capacity. Capacity must be non-zero. On
  // any failure NULL is returned.
  ds_buf_t *ds_buf_new (size_t initial_capacity);

  // Free the specified ds_buf_t instance. All data is freed, and any references
  // that was previously acquired with _get() are invalid when this call
  // returns. Passing NULL as the instance is harmless.
  void ds_buf_del (ds_buf_t *buf);

  // Clear the buffer so that future _store()s will start storing from the
  // beginning of the buffer. Capacity is unchanged. Pointers returned by _get()
  // are not invalidated. Passing NULL as the instance is harmless.
  void ds_buf_reset (ds_buf_t *buf);

  // Append more data to the ds_buf_t instance. The total amount of bytes used
  // is returned. If the extra data to be stored would exceed the capacity, zero
  // is returned. It is permitted to pass, as data, a non-invalidated address
  // returned from a previous call to _get().
  //
  // All the input parameters are mandatory and may not be NULL or zero.
  //
  // The capacity itself is not changed automatically. Pointers returned by
  // _get() are not invalidated.
  size_t ds_buf_store (ds_buf_t *buf, const void *data, size_t data_len);

  // Get the total capacity of this ds_buf_t instance. Zero is returned on
  // error.
  size_t ds_buf_capacity (const ds_buf_t *buf);

  // Get the used length of the ds_buf_t instance. This is how many bytes are
  // actually stored. On error zero is returned.
  size_t ds_buf_used (const ds_buf_t *buf);

  // Expand the capacity of the ds_buf_t instance. The capacity is increased by
  // the specified additional_capacity, which must be non-zero. On success, the
  // new capacity is returned. On error zero is returned and the ds_buf_t
  // instance is unchanged.
  //
  // **WARNING**: This operation can invalidate any pointers returned in a
  // _get() call.
  size_t ds_buf_expand (ds_buf_t *buf, size_t additional_capacity);

  // Get a pointer and length to the stored data. None of the parameters are
  // optional and all have to be non-zero. On error false is returned. On
  // success dst is populated with a pointer to the data and the length of the
  // data is stored in dst_len.
  //
  // The caller MUST NOT access the returned address beyond the length returned.
  // The length returned may be zero in cases when no data was stored in the
  // buffer.
  // Example:
  //  char *msg;
  //  size_t msglen;
  //  ds_buf_t *buf;
  //  ...
  //  ds_buf_get (buf, &msg, &msglen);
  bool ds_buf_get (const ds_buf_t *buf, void **dst, size_t *dst_len);

#ifdef __cplusplus
};
#endif


#endif



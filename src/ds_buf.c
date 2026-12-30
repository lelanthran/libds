
#include <string.h>
#include <stdint.h>

#include "ds_buf.h"


struct ds_buf_t {
  uint8_t *buf;
  size_t capacity;
  size_t used;
};

ds_buf_t *ds_buf_new (size_t initial_capacity)
{
  ds_buf_t *ret = NULL;

  if (!(ret = calloc (1, sizeof *ret))  ||
      !(ret->capacity = initial_capacity) ||
      !(ret->buf = malloc (ret->capacity))) {
    ds_buf_del (ret);
    return NULL;
  }
  return ret;
}

void ds_buf_del (ds_buf_t *buf)
{
  if (!buf)
    return;

  free (buf->buf);
  free (buf);
}

void ds_buf_reset (ds_buf_t *buf)
{
  if (buf)
    buf->used = 0;
}

size_t ds_buf_store (ds_buf_t *buf, const void *data, size_t data_len)
{
  if (!buf || !data || !data_len ||
      ((buf->used + data_len) < buf->used) ||
      ((buf->used + data_len) < data_len) ||
      ((buf->used + data_len) > buf->capacity))
    return 0;

  memmove (&buf->buf[buf->used], data, data_len);
  buf->used += data_len;

  return buf->used;
}

size_t ds_buf_capacity (const ds_buf_t *buf)
{
  return buf ? buf->capacity : 0;
}

size_t ds_buf_used (const ds_buf_t *buf)
{
  return buf ? buf->used : 0;
}

size_t ds_buf_expand (ds_buf_t *buf, size_t additional_capacity)
{
  uint8_t *tmp = NULL;
  if (!buf || !additional_capacity ||
      ((buf->capacity + additional_capacity) < buf->capacity) ||
      ((buf->capacity + additional_capacity) < additional_capacity))
    return 0;

  if (!(tmp = realloc (buf->buf, buf->capacity + additional_capacity)))
    return 0;

  buf->buf = tmp;
  buf->capacity += additional_capacity;
  return buf->capacity;
}


bool ds_buf_get (const ds_buf_t *buf, void **dst, size_t *dst_len)
{
  if (!buf || !dst || !dst_len)
    return false;

  uint8_t **d = (void *)dst;
  *d = buf->buf;
  *dst_len = buf->used;

  return true;
}



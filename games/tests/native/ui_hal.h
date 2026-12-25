/* ui_hal.h -- the rest of the HAL for test_ui.c. */
uint32_t hal_crypto_random(char *out, uint32_t out_len) {
  rnd_fill((char *)out, out_len); return 0;
}
uint32_t hal_kv_get(const char *key, uint32_t key_len, char *val_buf, uint32_t val_buf_len) {
  for (int i = 0; i < nkv; i++)
    if (strlen(kv[i].k) == key_len && !memcmp(kv[i].k, key, key_len)) { uint32_t n = (uint32_t)kv[i].n < val_buf_len ? (uint32_t)kv[i].n : val_buf_len; memcpy(val_buf, kv[i].v, n); return n; }
  return 0;
}
int32_t hal_kv_set(const char *key, uint32_t key_len, const char *val, uint32_t val_len) {
  int i = 0;
  while (i < nkv && !(strlen(kv[i].k) == key_len && !memcmp(kv[i].k, key, key_len))) i++;
  if (i == nkv) nkv++;
  if (nkv > 60 || val_len >= sizeof kv[0].v) abort();
  memcpy(kv[i].k, key, key_len); kv[i].k[key_len] = 0;
  memcpy(kv[i].v, val, val_len); kv[i].n = (int)val_len;
  return 0;
}
int32_t hal_kv_delete(const char *key, uint32_t key_len) {
  int i = 0;
  while (i < nkv && !(strlen(kv[i].k) == key_len && !memcmp(kv[i].k, key, key_len))) i++;
  if (i == nkv) nkv++;
  if (nkv > 60 || 0 >= sizeof kv[0].v) abort();
  memcpy(kv[i].k, key, key_len); kv[i].k[key_len] = 0;
  memcpy(kv[i].v, "", 0); kv[i].n = (int)0;
  return 0;
}
uint32_t hal_msg_recv(char *buf, uint32_t buf_len) {
  (void)buf_len; if (!have) return 0; have = 0; strcpy(buf, box); return (uint32_t)strlen(box);
}
int32_t hal_event_subscribe(const char *topic, uint32_t topic_len) {
  (void)topic; (void)topic_len; return 0;
}
uint32_t hal_event_available(void) {
   return 0;
}
uint32_t hal_event_recv(char *topic_buf, uint32_t topic_buf_len, char *data_buf, uint32_t data_buf_len) {
  (void)topic_buf; (void)topic_buf_len; (void)data_buf; (void)data_buf_len; return 0;
}
int32_t hal_xprs_send(const char *json, uint32_t json_len, char *id_out, uint32_t id_cap) {
  static unsigned k; (void)json; (void)json_len; snprintf(id_out, id_cap, "%06x", ++k * 7919u & 0xffffff); return 0;
}
uint32_t hal_i18n_get(const char *key, uint32_t key_len, char *out, uint32_t out_cap) {
  (void)key; (void)key_len; (void)out; (void)out_cap; return 0;
}

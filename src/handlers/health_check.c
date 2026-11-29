#include "civetweb.h"
#include "string.h"
#include "cJSON.h"
#include "stdio.h"
#include "time.h"
#include "services/db_health/db_health.h"
#include "http/http.h"

#define SERVICE_NAME "dogs-api"
#define VERSION "0.1.0"

int health_handler(struct mg_connection *conn, void *ignored)
{
  (void)ignored;

  time_t now = time(NULL);
  int db_up = db_health_status() == DB_STATUS_UP;

  cJSON *json = cJSON_CreateObject();
  cJSON_AddStringToObject(json, "app", SERVICE_NAME);
  cJSON_AddStringToObject(json, "version", VERSION);
  cJSON_AddBoolToObject(json, "db_status", db_up);
  cJSON_AddNumberToObject(json, "timestamp", (double)now);

  char *str = cJSON_PrintUnformatted(json);
  if (!str)
  {
    cJSON_Delete(json);
    return http_send_json_error(conn, 500, "Failed to serialize health status.", NULL);
  }

  size_t len = strlen(str);

  if (db_up)
  {
    mg_send_http_ok(conn, "application/json", (long long)len);
  }
  else
  {
    // Same body as the 200 path, honest 503 status code. The status line
    // (client's HTTP version + standard reason phrase) is produced by
    // civetweb, mirroring the 200 path via mg_send_http_ok().
    char len_buf[32];
    snprintf(len_buf, sizeof(len_buf), "%llu", (unsigned long long)len);
    mg_response_header_start(conn, 503);
    mg_response_header_add(conn, "Content-Type", "application/json", -1);
    mg_response_header_add(conn, "Content-Length", len_buf, -1);
    mg_response_header_send(conn);
  }

  mg_write(conn, str, len);

  cJSON_free(str);
  cJSON_Delete(json);

  return db_up ? 200 : 503;
}

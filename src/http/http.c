#include "civetweb.h"
#include "cJSON.h"
#include "logging/logging.h"
#include "http/http.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static struct mg_context *ctx = NULL;

int http_send_json_error(struct mg_connection *conn,
                         int status,
                         const char *message,
                         const char *extra_header)
{
  static const char fallback_body[] = "{\"error\":\"Internal server error.\"}";
  char *body = NULL;
  const char *send_body = fallback_body;
  size_t body_len = strlen(fallback_body);

  cJSON *json = cJSON_CreateObject();
  if (json)
  {
    cJSON_AddStringToObject(json, "error", message ? message : "");
    body = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);

    if (body)
    {
      send_body = body;
      body_len = strlen(body);
    }
  }

  // 32 bytes fit the decimal form of any 64-bit length.
  char len_buf[32];
  snprintf(len_buf, sizeof(len_buf), "%llu", (unsigned long long)body_len);

  // The status line (client's HTTP version + standard reason phrase) and the
  // Date/Connection headers are produced by civetweb itself, exactly like for
  // the 200 responses via mg_send_http_ok().
  mg_response_header_start(conn, status);
  mg_response_header_add(conn, "Content-Type", "application/json", -1);
  mg_response_header_add(conn, "Content-Length", len_buf, -1);

  if (extra_header)
  {
    // extra_header is a full "Name: value" line; the buffered response API
    // takes the name and the value separately.
    const char *sep = strchr(extra_header, ':');
    if (sep)
    {
      char name[64];
      size_t name_len = (size_t)(sep - extra_header);
      const char *value = sep + 1;
      while (*value == ' ' || *value == '\t')
      {
        value++;
      }
      if (name_len >= sizeof(name))
      {
        name_len = sizeof(name) - 1;
      }
      memcpy(name, extra_header, name_len);
      name[name_len] = '\0';
      mg_response_header_add(conn, name, value, -1);
    }
  }

  mg_response_header_send(conn);
  mg_write(conn, send_body, body_len);

  if (body)
  {
    cJSON_free(body);
  }

  return status;
}

// Record the monotonic start time of the request so that end_request_callback
// can report the latency. Returns 0: civetweb must still process the request.
static int begin_request_callback(struct mg_connection *conn)
{
  struct timespec *start = malloc(sizeof(*start));
  if (start)
  {
    clock_gettime(CLOCK_MONOTONIC, start);
    mg_set_user_connection_data(conn, start);
  }
  return 0;
}

// Runs once per processed request: log one line with method, path, status,
// latency in ms and client IP.
static void end_request_callback(const struct mg_connection *conn, int reply_status_code)
{
  long long latency_ms = 0;
  void *data = mg_get_user_connection_data(conn);

  if (data)
  {
    struct timespec *start = data;
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    latency_ms = (now.tv_sec - start->tv_sec) * 1000LL + (now.tv_nsec - start->tv_nsec) / 1000000LL;
    free(start);
    mg_set_user_connection_data(conn, NULL);
  }

  const struct mg_request_info *req = mg_get_request_info(conn);
  const char *method = (req && req->request_method) ? req->request_method : "?";
  const char *path = (req && req->local_uri) ? req->local_uri : "?";
  const char *client_ip = (req && req->remote_addr[0] != '\0') ? req->remote_addr : "unknown";

  log_msg(LOG_INFO, "[HTTP] %s %s %d %lldms %s", method, path, reply_status_code, latency_ms, client_ip);
}

// Free a start record left behind by a request that was aborted before
// end_request_callback ran (e.g. the connection was torn down by mg_stop while
// a request was in flight). This must live in the connection_close callback:
// civetweb resets the per-connection user data *after* calling
// connection_close and *before* calling connection_closed (see
// close_connection in civetweb.c), so connection_closed would always observe
// NULL and the record would leak.
static void connection_close_callback(const struct mg_connection *conn)
{
  void *data = mg_get_user_connection_data(conn);
  if (data)
  {
    free(data);
    mg_set_user_connection_data(conn, NULL);
  }
}

// Intercept every civetweb-internal error response and send it as
// {"error": "<message>"} with Content-Type: application/json. The status code
// stays unchanged; returning 0 tells civetweb not to send its default body.
static int http_error_callback(struct mg_connection *conn, int status, const char *errmsg)
{
  http_send_json_error(conn, status, errmsg, NULL);
  return 0;
}

struct mg_context *http_server_start(const char *port)
{
  struct mg_callbacks callbacks = {0};
  callbacks.begin_request = begin_request_callback;
  callbacks.end_request = end_request_callback;
  callbacks.http_error = http_error_callback;
  callbacks.connection_close = connection_close_callback;

  mg_init_library(0);

  const char *options[] = {"listening_ports", port, NULL};

  ctx = mg_start(&callbacks, NULL, options);

  if (ctx == NULL)
  {
    log_msg(LOG_ERROR, "[HTTP] Failed to start CivetWeb server.");
    return NULL;
  }

  return ctx;
}

void http_server_stop(void)
{
  if (!ctx)
  {
    log_msg(LOG_ERROR, "[HTTP] Expected a running server to stop, but got null pointer.");
    return;
  }

  mg_stop(ctx);
  mg_exit_library();
  log_msg(LOG_INFO, "[HTTP] Server stopped");
}

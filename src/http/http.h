#pragma once

#include "civetweb.h"

struct mg_context *http_server_start(const char *port);

void http_server_stop(void);

// Send an error response with a JSON body of the form {"error": "<message>"} and
// Content-Type: application/json. extra_header is an optional full "Name: value"
// header line (e.g. "Allow: GET") or NULL. Returns the HTTP status code.
int http_send_json_error(struct mg_connection *conn,
                         int status,
                         const char *message,
                         const char *extra_header);

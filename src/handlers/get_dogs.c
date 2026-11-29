#include "civetweb.h"
#include "string.h"
#include "db/db.h"
#include "cJSON.h"
#include "stdlib.h"
#include "services/dog_service/dog_service.h"
#include "helpers/uuid/uuid.h"
#include "http/http.h"

#define DEFAULT_CURSOR_STR "00000000-0000-0000-0000-000000000000"

int get_all_dogs_handler(struct mg_connection *conn, const struct mg_request_info *request)
{
  const char *query_string = request->query_string;
  size_t query_string_len;
  if (query_string)
  {
    query_string_len = strlen(query_string);
  }

  int limit = DOGS_DEFAULT_LIMIT;
  char *next_cursor = DEFAULT_CURSOR_STR;

  if (query_string)
  {
    char limit_str[16];
    char next_cursor_str[37];
    limit_str[0] = '\0';
    next_cursor_str[0] = '\0';

    mg_get_var(query_string, query_string_len, "limit", limit_str, sizeof(limit_str));
    mg_get_var(query_string, query_string_len, "next_cursor", next_cursor_str, sizeof(next_cursor_str));

    if (strlen(next_cursor_str) > 0)
    {
      if (!is_valid_uuid(next_cursor_str))
      {
        return http_send_json_error(conn, 400, "Invalid next_cursor format.", NULL);
      }

      next_cursor = next_cursor_str;
    }

    if (strlen(limit_str) > 0)
    {
      limit = dog_service_resolve_limit(limit_str);
    }
  }

  PGconn *db_conn = db_pool_acquire();
  if (!db_conn)
  {
    return http_send_json_error(conn, 503, "DB connection couldn't established.", NULL);
  }
  Dog **dogs;
  long long total = 0;
  GetDogsByQueryStatus status = get_dogs_by_query(db_conn, next_cursor, limit, &dogs, &total);

  // Release db connection
  db_pool_release(db_conn);

  if (status == GET_DOGS_BY_QUERY_ERROR)
  {
    return http_send_json_error(conn, 500, "Error retrieving dogs.", NULL);
  }

  size_t count = 0;
  cJSON *json = dog_service_build_list_response(dogs, total, &count);

  char *str = cJSON_PrintUnformatted(json);
  if (!str)
  {
    cJSON_Delete(json);
    return http_send_json_error(conn, 500, "Failed to serialize dog data.", NULL);
  }

  size_t body_len = strlen(str);
  mg_send_http_ok(conn, "application/json", (long long)body_len);
  mg_write(conn, str, body_len);

  // free the json string and json object
  cJSON_free(str);
  cJSON_Delete(json);
  return 200;
}

int get_dog_by_id_handler(struct mg_connection *conn, const struct mg_request_info *request)
{
  const char *uri = request->local_uri;
  const char *prefix = "/api/dogs/";
  size_t prefix_len = strlen(prefix);
  const char *dog_id = uri + prefix_len;
  if (!dog_id || strlen(dog_id) == 0)
  {
    return http_send_json_error(conn, 400, "Bad request", NULL);
  }

  if (!is_valid_uuid(dog_id))
  {
    return http_send_json_error(conn, 400, "Invalid dog_id format.", NULL);
  }

  PGconn *db_conn = db_pool_acquire();
  if (!db_conn)
  {
    return http_send_json_error(conn, 503, "DB connection couldn't established.", NULL);
  }

  Dog *dog;
  GetDogStatus status = get_dog_by_id(db_conn, dog_id, &dog);

  // Release db connection
  db_pool_release(db_conn);

  if (status == GET_DOG_ERROR)
  {
    return http_send_json_error(conn, 500, "Error retrieving dog by id.", NULL);
  }

  if (status == GET_DOG_NOT_FOUND)
  {
    return http_send_json_error(conn, 404, "Dog not found.", NULL);
  }

  cJSON *json = dog_to_json(dog);
  dog_free(dog);

  char *json_str = cJSON_PrintUnformatted(json);
  cJSON_Delete(json);

  if (!json_str)
  {
    return http_send_json_error(conn, 500, "Failed to serialize dog data.", NULL);
  }

  size_t json_str_len = strlen(json_str);
  mg_send_http_ok(conn, "application/json", (long long)json_str_len);
  mg_write(conn, json_str, json_str_len);
  free(json_str);

  return 200;
}

int dogs_dispatcher_handler(struct mg_connection *conn, void *ignored)
{
  (void)ignored;

  const struct mg_request_info *req = mg_get_request_info(conn);
  const char *uri = req->local_uri;
  const char *method = req->request_method;

  const int is_dogs_collection = strcmp(uri, "/api/dogs") == 0;
  const int is_dogs_item = strncmp(uri, "/api/dogs/", 10) == 0 && strlen(uri) > 10;

  if (is_dogs_collection || is_dogs_item)
  {
    if (strcmp(method, "GET") != 0)
    {
      return http_send_json_error(conn, 405, "Method not allowed.", "Allow: GET");
    }

    if (is_dogs_collection)
    {
      return get_all_dogs_handler(conn, req);
    }

    return get_dog_by_id_handler(conn, req);
  }

  return http_send_json_error(conn, 404, "Not found.", NULL);
}

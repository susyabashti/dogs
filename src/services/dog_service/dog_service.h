#pragma once

#include "db/db.h"
#include "cJSON.h"
#include <stddef.h>

// Pagination limits for /api/dogs
#define DOGS_DEFAULT_LIMIT 10
#define DOGS_MAX_LIMIT 25

typedef struct
{
  char *id;
  char *breed;
  char *country_origin;
  char *fur_color;
  char *eye_colors;
  char *character_traits;
  char *common_health_problems;
  int min_height;
  int max_height;
  int min_longevity;
  int max_longevity;
  time_t created_at;
} Dog;

Dog *dog_new(const char *id,
             const char *breed,
             const char *country_origin,
             const char *fur_color,
             const char *eye_colors,
             int min_height,
             int max_height,
             int min_longevity,
             int max_longevity,
             const char *character_traits,
             const char *common_health_problems,
             time_t created_at);

void dog_free(Dog *d);

typedef enum
{
  DOG_PARSE_OK = 0,
  DOG_PARSE_ERROR
} DogParseStatus;

// Convert the raw column strings of the `dogs` table (in schema column order)
// into a heap-allocated Dog. Returns NULL and sets *out_status to
// DOG_PARSE_ERROR when any field is NULL (NULL column or column-count drift
// from SELECT *), a numeric field is not a valid int, or created_at does not
// parse with "%Y-%m-%d %H:%M:%S" (a trailing timestamptz fraction/offset such
// as "... 12:00:00.123456+00" is tolerated). On success *out_status is
// DOG_PARSE_OK and the caller owns the Dog (free it with dog_free).
Dog *dog_from_fields(const char *id,
                     const char *breed,
                     const char *country_origin,
                     const char *fur_color,
                     const char *eye_colors,
                     const char *min_height_str,
                     const char *max_height_str,
                     const char *min_longevity_str,
                     const char *max_longevity_str,
                     const char *character_traits,
                     const char *common_health_problems,
                     const char *created_at_str,
                     DogParseStatus *out_status);

void register_dog_service_prepared_statements(void);

cJSON *dog_to_json(Dog *dog);

// Resolve the effective page size from a raw 'limit' query parameter.
// NULL/empty/non-positive/invalid input falls back to DOGS_DEFAULT_LIMIT;
// values above DOGS_MAX_LIMIT are capped at DOGS_MAX_LIMIT.
int dog_service_resolve_limit(const char *limit_str);

// Build the /api/dogs list response object:
// { data: [...], count: N, next_cursor: "...", total: M }.
// total is the collection size, independent of the page, and is emitted LAST
// so the existing data/count/next_cursor fields stay byte-identical.
// Consumes the NULL-terminated dog list (frees every Dog and the array itself).
// Pass NULL for an empty page. *out_count (optional) receives the number of dogs.
cJSON *dog_service_build_list_response(Dog **dogs, long long total, size_t *out_count);

typedef enum
{
  GET_DOGS_BY_QUERY_OK = 0,
  GET_DOGS_BY_QUERY_EMPTY,
  GET_DOGS_BY_QUERY_ERROR
} GetDogsByQueryStatus;

// Page query and COUNT(*) run on the same pooled connection. On OK/EMPTY,
// *out_dogs is the NULL-terminated list (NULL when empty) and *out_total the
// collection size; on ERROR *out_dogs is NULL and *out_total is 0.
GetDogsByQueryStatus
get_dogs_by_query(PGconn *db_conn, const char *next_cursor, int limit, Dog ***out_dogs, long long *out_total);

typedef enum
{
  GET_DOG_OK = 0,
  GET_DOG_NOT_FOUND,
  GET_DOG_ERROR
} GetDogStatus;

GetDogStatus get_dog_by_id(PGconn *db_conn, const char *dog_id, Dog **dog_out);
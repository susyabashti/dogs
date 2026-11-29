#include "pthread.h"
#include "unistd.h"
#include "db_health.h"
#include "db/db.h"
#include "logging/logging.h"

#define UPDATE_INTERVAL_SECONDS 30

static DBStatus cached_status = DB_STATUS_DOWN;
static pthread_mutex_t status_mutex = PTHREAD_MUTEX_INITIALIZER;

static void update_db_status(void)
{
  DBStatus status = DB_STATUS_DOWN;
  PGconn *conn = db_pool_acquire();
  if (!conn)
  {
    log_msg(LOG_WARN, "[DB] Health check: pool acquire timed out; marking DB down.");
  }
  else
  {
    PGresult *res = PQexec(conn, "SELECT 1");
    if (res && PQresultStatus(res) == PGRES_TUPLES_OK)
    {
      status = DB_STATUS_UP;
    }
    else
    {
      log_msg(LOG_WARN, "[DB] Health check: SELECT 1 failed: %s", PQerrorMessage(conn));
      // The database just failed a real round-trip: the other connections
      // sitting idle in the pool are suspect (e.g. postgres restarted).
      // Drop them now so the next tick re-establishes a fresh connection
      // instead of burning one dead pooled connection per tick. Our own
      // (dead) connection is dropped by db_pool_release() below; connections
      // held by in-flight requests are dropped on their release.
      db_pool_reset();
    }
    if (res)
      PQclear(res);
    db_pool_release(conn);
  }

  pthread_mutex_lock(&status_mutex);
  cached_status = status;
  pthread_mutex_unlock(&status_mutex);
}

static void *db_health_thread(void *arg)
{
  (void)arg;
  while (1)
  {
    update_db_status();
    sleep(UPDATE_INTERVAL_SECONDS);
  }
  return NULL;
}

void db_health_init(void)
{
  pthread_t tid;
  pthread_create(&tid, NULL, db_health_thread, NULL);
  pthread_detach(tid);
}

DBStatus db_health_status(void)
{
  pthread_mutex_lock(&status_mutex);
  int status = cached_status;
  pthread_mutex_unlock(&status_mutex);
  return status;
}

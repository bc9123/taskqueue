#include "SqliteStorage.h"
#include "../utils/Logger.h"
#include "../utils/Utils.h"
#include <stdexcept>

SqliteStorage::SqliteStorage(const std::string& db_path)
  : db_path_(db_path), db_(nullptr)
{
  int rc = sqlite3_open(db_path_.c_str(), &db_);
  if (rc != SQLITE_OK) {
    std::string error = "Failed to open database: " + std::string(sqlite3_errmsg(db_));
    Logger::LOG_ERROR(error);
    throw std::runtime_error(error);
  }
  initialize_database();
  prepare_statements();
}

SqliteStorage::~SqliteStorage()
{
  finalize_statements();
  if (db_) {
    sqlite3_close(db_);
    db_ = nullptr;
  }
}

void SqliteStorage::prepare_statements()
{
  auto prepare = [&](const char* sql, sqlite3_stmt** stmt) {
    int rc = sqlite3_prepare_v2(db_, sql, -1, stmt, nullptr);
    if (rc != SQLITE_OK) {
      throw std::runtime_error("Failed to prepare statement: " +
        std::string(sqlite3_errmsg(db_)));
    }
    };

  prepare(
    "SELECT id, type, payload, priority, status, retry_count, max_retries, created_at, updated_at "
    "FROM jobs WHERE id = ?;",
    &m_stmt_get_job
  );

  prepare(
    "INSERT INTO jobs (id, type, payload, priority, status, retry_count, max_retries, created_at, updated_at) "
    "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?);",
    &m_stmt_add_job
  );

  prepare(
    "UPDATE jobs "
    "SET type = ?, payload = ?, priority = ?, status = ?, retry_count = ?, max_retries = ?, updated_at = ? "
    "WHERE id = ?;",
    &m_stmt_update_job
  );

  prepare(
    "SELECT id, type, payload, priority, status, retry_count, max_retries, created_at, updated_at "
    "FROM jobs WHERE status = 'PENDING';",
    &m_stmt_load_pending
  );

  prepare(
    "DELETE FROM jobs WHERE id = ?;",
    &m_stmt_delete_job
  );

  prepare(
    "SELECT status, COUNT(*) FROM jobs GROUP BY status;",
    &m_stmt_get_metrics
  );
}

void SqliteStorage::finalize_statements()
{
  auto finalize = [](sqlite3_stmt*& stmt) {
    if (stmt) {
      sqlite3_finalize(stmt);
      stmt = nullptr;
    }
    };

  finalize(m_stmt_get_job);
  finalize(m_stmt_add_job);
  finalize(m_stmt_update_job);
  finalize(m_stmt_load_pending);
  finalize(m_stmt_delete_job);
  finalize(m_stmt_get_metrics);
}

void SqliteStorage::initialize_database()
{
  char* err_msg = nullptr;

  int rc = sqlite3_exec(db_, "PRAGMA journal_mode=WAL;", NULL, NULL, &err_msg);
  if (rc != SQLITE_OK) {
    std::string error(err_msg);
    sqlite3_free(err_msg);
    throw std::runtime_error("Failed to enable WAL mode: " + error);
  }
  sqlite3_free(err_msg);

  rc = sqlite3_exec(db_, "PRAGMA synchronous=NORMAL;", NULL, NULL, &err_msg);
  if (rc != SQLITE_OK) {
    std::string error(err_msg);
    sqlite3_free(err_msg);
    throw std::runtime_error("Failed to set synchronous=NORMAL: " + error);
  }
  sqlite3_free(err_msg);

  const char* create_table_sql = R"(
        CREATE TABLE IF NOT EXISTS jobs (
            id TEXT PRIMARY KEY,
            type TEXT NOT NULL,
            payload TEXT,
            priority INTEGER DEFAULT 0,
            status TEXT DEFAULT 'PENDING',
            retry_count INTEGER DEFAULT 0,
            max_retries INTEGER DEFAULT 3,
            created_at INTEGER,
            updated_at INTEGER
        );
    )";

  rc = sqlite3_exec(db_, create_table_sql, NULL, NULL, &err_msg);
  if (rc != SQLITE_OK) {
    std::string error(err_msg);
    sqlite3_free(err_msg);
    throw std::runtime_error("Failed to create table: " + error);
  }
  sqlite3_free(err_msg);
}

std::optional<Job> SqliteStorage::get_job(const std::string& id)
{
  std::lock_guard<std::mutex> lock(m_mutex);

  sqlite3_reset(m_stmt_get_job);
  sqlite3_bind_text(m_stmt_get_job, 1, id.c_str(), id.length(), SQLITE_STATIC);

  int rc = sqlite3_step(m_stmt_get_job);
  if (rc == SQLITE_ROW) {
    Job job;
    auto id_text = sqlite3_column_text(m_stmt_get_job, 0);
    job.id = id_text ? reinterpret_cast<const char*>(id_text) : "";
    auto type_text = sqlite3_column_text(m_stmt_get_job, 1);
    job.type = type_text ? reinterpret_cast<const char*>(type_text) : "";
    auto payload_text = sqlite3_column_text(m_stmt_get_job, 2);
    job.payload = payload_text ? reinterpret_cast<const char*>(payload_text) : "";
    job.priority = sqlite3_column_int(m_stmt_get_job, 3);
    auto status_text = sqlite3_column_text(m_stmt_get_job, 4);
    job.status = status_text ? Utils::string_to_status(reinterpret_cast<const char*>(status_text)) : JobStatus::PENDING;
    job.retry_count = sqlite3_column_int(m_stmt_get_job, 5);
    job.max_retries = sqlite3_column_int(m_stmt_get_job, 6);
    job.created_at = sqlite3_column_int64(m_stmt_get_job, 7);
    job.updated_at = sqlite3_column_int64(m_stmt_get_job, 8);
    return job;
  }
  else if (rc == SQLITE_DONE) {
    return std::nullopt;
  }
  else {
    throw std::runtime_error("Failed to get job: " + std::string(sqlite3_errmsg(db_)));
  }
}

void SqliteStorage::add_job(const Job& job)
{
  std::lock_guard<std::mutex> lock(m_mutex);

  std::string status_str = Utils::status_to_string(job.status);
  sqlite3_reset(m_stmt_add_job);
  sqlite3_bind_text(m_stmt_add_job, 1, job.id.c_str(), job.id.length(), SQLITE_STATIC);
  sqlite3_bind_text(m_stmt_add_job, 2, job.type.c_str(), job.type.length(), SQLITE_STATIC);
  sqlite3_bind_text(m_stmt_add_job, 3, job.payload.c_str(), job.payload.length(), SQLITE_STATIC);
  sqlite3_bind_int(m_stmt_add_job, 4, job.priority);
  sqlite3_bind_text(m_stmt_add_job, 5, status_str.c_str(), status_str.length(), SQLITE_TRANSIENT);
  sqlite3_bind_int(m_stmt_add_job, 6, job.retry_count);
  sqlite3_bind_int(m_stmt_add_job, 7, job.max_retries);
  sqlite3_bind_int64(m_stmt_add_job, 8, job.created_at);
  sqlite3_bind_int64(m_stmt_add_job, 9, job.updated_at);

  int rc = sqlite3_step(m_stmt_add_job);
  if (rc != SQLITE_DONE) {
    throw std::runtime_error("Failed to insert job: " + std::string(sqlite3_errmsg(db_)));
  }
}

void SqliteStorage::update_job(const Job& job)
{
  std::lock_guard<std::mutex> lock(m_mutex);

  std::string status_str = Utils::status_to_string(job.status);
  sqlite3_reset(m_stmt_update_job);
  sqlite3_bind_text(m_stmt_update_job, 1, job.type.c_str(), job.type.length(), SQLITE_STATIC);
  sqlite3_bind_text(m_stmt_update_job, 2, job.payload.c_str(), job.payload.length(), SQLITE_STATIC);
  sqlite3_bind_int(m_stmt_update_job, 3, job.priority);
  sqlite3_bind_text(m_stmt_update_job, 4, status_str.c_str(), status_str.length(), SQLITE_TRANSIENT);
  sqlite3_bind_int(m_stmt_update_job, 5, job.retry_count);
  sqlite3_bind_int(m_stmt_update_job, 6, job.max_retries);
  sqlite3_bind_int64(m_stmt_update_job, 7, job.updated_at);
  sqlite3_bind_text(m_stmt_update_job, 8, job.id.c_str(), job.id.length(), SQLITE_STATIC);

  int rc = sqlite3_step(m_stmt_update_job);
  if (rc != SQLITE_DONE) {
    throw std::runtime_error("Failed to update job: " + std::string(sqlite3_errmsg(db_)));
  }
}

std::vector<Job> SqliteStorage::load_pending_jobs()
{
  std::lock_guard<std::mutex> lock(m_mutex);

  std::vector<Job> jobs;
  sqlite3_reset(m_stmt_load_pending);

  int rc;
  while ((rc = sqlite3_step(m_stmt_load_pending)) == SQLITE_ROW) {
    Job job;
    auto id_text = sqlite3_column_text(m_stmt_load_pending, 0);
    job.id = id_text ? reinterpret_cast<const char*>(id_text) : "";
    auto type_text = sqlite3_column_text(m_stmt_load_pending, 1);
    job.type = type_text ? reinterpret_cast<const char*>(type_text) : "";
    auto payload_text = sqlite3_column_text(m_stmt_load_pending, 2);
    job.payload = payload_text ? reinterpret_cast<const char*>(payload_text) : "";
    job.priority = sqlite3_column_int(m_stmt_load_pending, 3);
    auto status_text = sqlite3_column_text(m_stmt_load_pending, 4);
    job.status = status_text ? Utils::string_to_status(reinterpret_cast<const char*>(status_text)) : JobStatus::PENDING;
    job.retry_count = sqlite3_column_int(m_stmt_load_pending, 5);
    job.max_retries = sqlite3_column_int(m_stmt_load_pending, 6);
    job.created_at = sqlite3_column_int64(m_stmt_load_pending, 7);
    job.updated_at = sqlite3_column_int64(m_stmt_load_pending, 8);
    jobs.push_back(job);
  }

  if (rc != SQLITE_DONE) {
    throw std::runtime_error("Failed to load pending jobs: " + std::string(sqlite3_errmsg(db_)));
  }

  return jobs;
}

void SqliteStorage::delete_job(const std::string& id)
{
  std::lock_guard<std::mutex> lock(m_mutex);

  sqlite3_reset(m_stmt_delete_job);
  sqlite3_bind_text(m_stmt_delete_job, 1, id.c_str(), id.length(), SQLITE_STATIC);

  int rc = sqlite3_step(m_stmt_delete_job);
  if (rc != SQLITE_DONE) {
    throw std::runtime_error("Failed to delete job: " + std::string(sqlite3_errmsg(db_)));
  }
}

std::map<std::string, int> SqliteStorage::get_metrics()
{
  std::lock_guard<std::mutex> lock(m_mutex);

  std::map<std::string, int> metrics;
  sqlite3_reset(m_stmt_get_metrics);

  int rc;
  while ((rc = sqlite3_step(m_stmt_get_metrics)) == SQLITE_ROW) {
    auto status_text = sqlite3_column_text(m_stmt_get_metrics, 0);
    std::string status_str = status_text ? reinterpret_cast<const char*>(status_text) : "";
    int count = sqlite3_column_int(m_stmt_get_metrics, 1);
    metrics[status_str] = count;
  }

  if (rc != SQLITE_DONE) {
    throw std::runtime_error("Failed to get metrics: " + std::string(sqlite3_errmsg(db_)));
  }

  return metrics;
}
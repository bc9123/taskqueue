#pragma once
#include "IJobStorage.h"
#include "../../../sqlite3.h"
#include <string>
#include <map>
#include <mutex>

class SqliteStorage : public IJobStorage
{
public:
  SqliteStorage(const std::string& db_path);
  ~SqliteStorage() override;
  std::optional<Job> get_job(const std::string& id) override;
  void add_job(const Job& job) override;
  std::vector<Job> load_pending_jobs() override;
  void update_job(const Job& job) override;
  void delete_job(const std::string& id) override;
  std::map<std::string, int> get_metrics() override;
private:
  void initialize_database();
  void prepare_statements();
  void finalize_statements();
  std::string db_path_;
  sqlite3* db_;
  std::mutex  m_mutex;
  sqlite3_stmt* m_stmt_get_job = nullptr;
  sqlite3_stmt* m_stmt_add_job = nullptr;
  sqlite3_stmt* m_stmt_update_job = nullptr;
  sqlite3_stmt* m_stmt_load_pending = nullptr;
  sqlite3_stmt* m_stmt_delete_job = nullptr;
  sqlite3_stmt* m_stmt_get_metrics = nullptr;
};
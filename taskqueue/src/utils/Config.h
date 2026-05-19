#pragma once
#include "json.hpp"
#include <string>

class Config {
public:
  Config(const Config&) = delete;
  Config& operator=(const Config&) = delete;
  Config(Config&&) = delete;
  Config& operator=(Config&&) = delete;

  static Config& get_instance()
  {
    static Config instance;
    return instance;
  }

  void load(const std::string& path);

  int get_port() const;
  int get_thread_count() const;
  int get_job_timeout_milliseconds() const;
  std::string get_db_path() const;
  std::string get_log_file() const;
  std::string get_log_level() const;

private:
  Config() = default;
  ~Config() = default;

  nlohmann::json m_config;
  bool m_loaded = false;
};
#include "Config.h"
#include "Logger.h"
#include "json.hpp"
#include <fstream>

using json = nlohmann::json;

void Config::load(const std::string& path)
{
  try
  {
    std::ifstream config_file(path);
    if (!config_file.is_open()) {
      LOG_WARN("Failed to open config file: " + path);
      m_config["port"] = 9000;
      m_config["threadCount"] = 4;
      m_config["jobTimeoutSeconds"] = 30;
      m_config["dbPath"] = "jobs.db";
      m_config["logFile"] = "daemon.log";
      m_config["logLevel"] = "INFO";
      m_loaded = true;
      return;
    }
    m_config = nlohmann::json::parse(config_file);
    m_loaded = true;
  }
  catch (const std::exception& e)
  {
    LOG_ERROR("Error loading config file: " + std::string(e.what()));
    m_loaded = false;
  }
}

int Config::get_port() const {
  return m_config.value("port", 9000);
}

int Config::get_thread_count() const {
  return m_config.value("threadCount", 4);
}

int Config::get_job_timeout_milliseconds() const {
  return m_config.value("jobTimeoutSeconds", 30) * 1000;
}

std::string Config::get_data_dir() const {
  return m_config.value("dataDir", "./jobs-data");
}

int Config::get_wal_batch_size() const {
  return m_config.value("walBatchSize", 32);
}

std::string Config::get_log_file() const {
  return m_config.value("logFile", std::string("daemon.log"));
}

std::string Config::get_log_level() const {
  return m_config.value("logLevel", std::string("INFO"));
}
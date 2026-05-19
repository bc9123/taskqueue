#pragma once
#include <string>
#include <mutex>
#include <fstream>

enum class Level
{
  DEBUG,
  INFO,
  WARNING,
  ERR,
  CRITICAL
};

class Logger
{
public:
  Logger(const Logger&) = delete;
  Logger& operator=(const Logger&) = delete;
  Logger(Logger&&) = delete;
  Logger& operator=(Logger&&) = delete;
  static Logger& getInstance()
  {
    static Logger instance;
    return instance;
  }
  void log(Level level, const std::string& msg);
  void set_level(Level level) { m_level = level; }
  void set_log_file(const std::string& path);
  std::string level_to_string(Level level);
private:
  Logger() = default;
  ~Logger() = default;
  std::mutex mtx;
  Level m_level = Level::DEBUG;
  std::ofstream m_file;
  bool m_file_open = false;
};

#define LOG_INFO(msg)     Logger::getInstance().log(Level::INFO, msg)
#define LOG_WARN(msg)     Logger::getInstance().log(Level::WARNING, msg)
#define LOG_ERROR(msg)    Logger::getInstance().log(Level::ERR, msg)
#define LOG_DEBUG(msg)    Logger::getInstance().log(Level::DEBUG, msg)
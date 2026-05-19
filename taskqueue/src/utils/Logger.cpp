#include "Logger.h"
#include <chrono>
#include <sstream>
#include <iomanip>
#include <ctime>
#include <iostream>

void Logger::log(Level level, const std::string& msg)
{
  if (level < m_level) return;
  std::lock_guard<std::mutex> lock(mtx);
  auto now = std::chrono::system_clock::now();
  std::time_t rawTime = std::chrono::system_clock::to_time_t(now);
  std::tm timeInfo = {};
  localtime_s(&timeInfo, &rawTime);
  std::stringstream ss;
  ss << std::put_time(&timeInfo, "%Y-%m-%d %H:%M:%S");
  std::cout << "[" << ss.str() << "]" << "[" << level_to_string(level) << "] " << msg << std::endl;
  if (m_file_open && m_file.is_open()) {
    m_file << "[" << ss.str() << "] [" << level_to_string(level) << "] " << msg << "\n";
    m_file.flush();
  }
}

void Logger::set_log_file(const std::string& path) {
  std::lock_guard<std::mutex> lock(mtx);
  m_file.open(path, std::ios::app);
  m_file_open = m_file.is_open();
}

std::string Logger::level_to_string(Level level)
{
  switch (level)
  {
  case Level::DEBUG:    return "DEBUG";
  case Level::INFO:     return "INFO";
  case Level::WARNING:  return "WARNING";
  case Level::ERR:      return "ERROR";
  case Level::CRITICAL: return "CRITICAL";
  default:              return "UNKNOWN";
  }
}
#pragma once
#include "Job.h"
#include <string>
#include <unordered_map>
#include <functional>
#include <atomic>
#include <memory>

class Dispatcher {
public:
  using CancelToken = std::shared_ptr<std::atomic<bool>>;
  using JobHandler = std::function<void(const Job&, CancelToken)>;
  void register_handler(const std::string& type, JobHandler handler);
  void dispatch(const Job& job, CancelToken cancel);
private:
  std::unordered_map<std::string, JobHandler> m_registry;
};
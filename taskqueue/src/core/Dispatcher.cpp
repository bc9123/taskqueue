#include "Dispatcher.h"
#include "Job.h"
#include "../utils/Logger.h"

void Dispatcher::register_handler(const std::string& type, JobHandler handler)
{
  m_registry[type] = handler;
}

void Dispatcher::dispatch(const Job& job, CancelToken cancel)
{
  auto it = m_registry.find(job.type);
  if (it != m_registry.end()) {
    it->second(job, cancel);
  }
  else {
    throw std::runtime_error("No handler registered for job type: " + job.type);
		Logger::LOG_ERROR("No handler registered for job type: " + job.type);
  }
}
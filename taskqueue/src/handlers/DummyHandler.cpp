#include "DummyHandler.h"
#include "../utils/Logger.h"
#include <chrono>
#include <thread>

void dummy_handler(const Job& job, Dispatcher::CancelToken cancel)
{
  LOG_INFO("Processing job with ID: " + job.id + " and type: " + job.type);
  for (int i = 0; i < 10; i++)
  {
    if (cancel->load()) {
      LOG_WARN("Job cancelled/timed out during execution: " + job.id);
      return;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }

  LOG_INFO("Finished processing job with ID: " + job.id);
}
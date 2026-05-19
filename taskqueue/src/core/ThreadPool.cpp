#include "ThreadPool.h"
#include "Job.h"
#include "../utils/Logger.h"
#include <chrono>
#include <thread>
#include <future>

ThreadPool::ThreadPool(int num_threads, Queue& queue, Dispatcher& dispatcher,
  IJobStorage& storage, int time_out_milliseconds)
  : m_queue(queue), m_dispatcher(dispatcher), m_storage(storage),
  m_thread_count(num_threads), m_time_out_milliseconds(time_out_milliseconds)
{
  m_threads.reserve(num_threads);
}

ThreadPool::~ThreadPool()
{
  stop();
}

void ThreadPool::start()
{
  if (m_pool_running) return;
  m_pool_running = true;
  m_worker_running.store(true);
  for (size_t i = 0; i < m_thread_count; ++i) {
    m_threads.emplace_back(&ThreadPool::worker_loop, this);
  }
}

void ThreadPool::stop()
{
  if (!m_pool_running) return;
  m_pool_running = false;
  m_worker_running.store(false);
  {
    std::lock_guard<std::mutex> lock(m_tokens_mutex);
    for (auto& [id, token] : m_active_tokens)
      token->store(true);
    m_active_tokens.clear();
  }

  m_queue.shutdown();
  for (auto& thread : m_threads) {
    if (thread.joinable()) thread.join();
  }
  m_threads.clear();
}

void ThreadPool::worker_loop()
{
  while (m_worker_running.load())
  {
    Job job;
    if (!m_queue.pop(job)) break;
    if (job.status == JobStatus::REVOKED) continue;
    job.status = JobStatus::STARTED;
    m_storage.update_job(job);

    auto cancel_token = std::make_shared<std::atomic<bool>>(false);
    {
      std::lock_guard<std::mutex> lock(m_tokens_mutex);
      m_active_tokens[job.id] = cancel_token;
    }

    try
    {
      auto future = std::async(std::launch::async,
        [job, cancel_token, this]() {
          m_dispatcher.dispatch(job, cancel_token);
        });

      if (future.wait_for(std::chrono::milliseconds(m_time_out_milliseconds)) != std::future_status::ready)
      {
        cancel_token->store(true);
        future = {};
        job.status = JobStatus::TIMEOUT;
        job.updated_at = Utils::get_current_time_stamp();
        m_storage.update_job(job);
        LOG_WARN("Job timed out: " + job.id);
      }
      else
      {
        future.get();
        job.status = JobStatus::SUCCESS;
        job.updated_at = Utils::get_current_time_stamp();
        m_storage.update_job(job);
      }
    }
    catch (const std::exception& e)
    {
      job.retry_count++;
      if (job.retry_count < job.max_retries)
      {
        std::this_thread::sleep_for(
          std::chrono::milliseconds((1 << job.retry_count) * 1000));
        job.status = JobStatus::RETRYING;
        job.updated_at = Utils::get_current_time_stamp();
        m_storage.update_job(job);
        m_queue.push(job);
      }
      else
      {
        job.status = JobStatus::FAILURE;
        job.updated_at = Utils::get_current_time_stamp();
        m_storage.update_job(job);
        LOG_ERROR("Job failed: " + job.id + " - " + std::string(e.what()));
      }
    }
    {
      std::lock_guard<std::mutex> lock(m_tokens_mutex);
      m_active_tokens.erase(job.id);
    }
  }
}
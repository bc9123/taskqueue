#pragma once
#include "Queue.h"
#include "Dispatcher.h"
#include "IJobStorage.h"
#include <thread>
#include <vector>
#include <atomic>
#include <memory>
#include <mutex>
#include <unordered_map>

class ThreadPool
{
public:
  ThreadPool(int num_threads, Queue& queue, Dispatcher& dispatcher, IJobStorage& storage, int time_out_milliseconds);
  ~ThreadPool();

  void start();
  void stop();
private:
  void worker_loop();

  std::vector<std::thread>    m_threads;
  Queue& m_queue;
  Dispatcher& m_dispatcher;
  IJobStorage& m_storage;
  int                         m_thread_count;
  int                         m_time_out_milliseconds;
  bool                        m_pool_running{ false };
  std::atomic<bool>           m_worker_running{ true };
  std::mutex                                                      m_tokens_mutex;
  std::unordered_map<std::string, Dispatcher::CancelToken>        m_active_tokens;
};
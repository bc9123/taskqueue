#include <gtest/gtest.h>
#include "Queue.h"
#include "Dispatcher.h"
#include "ThreadPool.h"
#include "SqliteStorage.h"
#include "DummyHandler.h"
#include <filesystem>
#include <chrono>
#include <thread>

static JobStatus wait_for_terminal(SqliteStorage& storage, const std::string& id,
  int timeout_ms = 3000)
{
  auto deadline = std::chrono::steady_clock::now() +
    std::chrono::milliseconds(timeout_ms);
  while (std::chrono::steady_clock::now() < deadline)
  {
    auto job = storage.get_job(id);
    if (job)
    {
      auto s = job->status;
      if (s == JobStatus::SUCCESS ||
        s == JobStatus::FAILURE ||
        s == JobStatus::TIMEOUT ||
        s == JobStatus::REVOKED)
        return s;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
  }
  return JobStatus::PENDING;
}

class IntegrationTest : public ::testing::Test
{
protected:
  std::string      db_path;
  SqliteStorage* storage = nullptr;
  Queue* queue = nullptr;
  Dispatcher* dispatcher = nullptr;
  ThreadPool* pool = nullptr;

  void SetUp() override
  {
    db_path = "integration_test_" +
      std::to_string(Utils::get_current_time_stamp()) + ".db";
    storage = new SqliteStorage(db_path);
    queue = new Queue();
    dispatcher = new Dispatcher();
    pool = new ThreadPool(2, *queue, *dispatcher, *storage, 2000);
    pool->start();
  }

  void TearDown() override
  {
    pool->stop();
    delete pool;
    delete dispatcher;
    delete queue;
    delete storage;
    std::filesystem::remove(db_path);
  }
};

TEST_F(IntegrationTest, SubmitJobReachesSuccess)
{
  dispatcher->register_handler("dummy", dummy_handler);

  Job job = Job::create("dummy", "{}", 0, 3);
  storage->add_job(job);
  queue->push(job);

  auto status = wait_for_terminal(*storage, job.id);
  EXPECT_EQ(status, JobStatus::SUCCESS);
}

TEST_F(IntegrationTest, UnknownJobTypeReachesFailure)
{
  Job job = Job::create("unknown_type", "{}", 0, 1);
  storage->add_job(job);
  queue->push(job);

  auto status = wait_for_terminal(*storage, job.id);
  EXPECT_EQ(status, JobStatus::FAILURE);
}

TEST_F(IntegrationTest, CancelledJobIsSkipped)
{
  dispatcher->register_handler("dummy", dummy_handler);

  bool block = true;
  dispatcher->register_handler("blocker", [&](const Job&, Dispatcher::CancelToken cancel) {
    while (block && !cancel->load())
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    });

  for (int i = 0; i < 2; i++) {
    Job blocker = Job::create("blocker", "{}", 0, 1);
    storage->add_job(blocker);
    queue->push(blocker);
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(100));

  Job job = Job::create("dummy", "{}", 0, 3);
  storage->add_job(job);
  queue->push(job);

  job.status = JobStatus::REVOKED;
  job.updated_at = Utils::get_current_time_stamp();
  storage->update_job(job);
  block = false;
  auto status = wait_for_terminal(*storage, job.id);
  EXPECT_EQ(status, JobStatus::REVOKED);
}

TEST_F(IntegrationTest, FailingJobReachesFailureAfterRetries)
{
  dispatcher->register_handler("always_fail", [](const Job&, Dispatcher::CancelToken) {
    throw std::runtime_error("intentional failure");
    });

  Job job = Job::create("always_fail", "{}", 0, 3);
  storage->add_job(job);
  queue->push(job);
  auto status = wait_for_terminal(*storage, job.id, 15000);
  EXPECT_EQ(status, JobStatus::FAILURE);
}

TEST_F(IntegrationTest, SlowJobReachesTimeout)
{
  dispatcher->register_handler("slow", [](const Job&, Dispatcher::CancelToken cancel) {
    for (int i = 0; i < 200; i++) {
      if (cancel->load()) return;
      std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    });

  Job job = Job::create("slow", "{}", 0, 1);
  storage->add_job(job);
  queue->push(job);

  auto status = wait_for_terminal(*storage, job.id, 3000);
  EXPECT_EQ(status, JobStatus::TIMEOUT);
}
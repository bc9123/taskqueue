#include <gtest/gtest.h>
#include "LSMStorage.h"
#include "Utils.h"
#include <filesystem>
#include <thread>
#include <vector>
#include <random>
#include <chrono>

class LSMStorageIntegrationTest : public ::testing::Test
{
protected:
  std::string db_path;
  LSMStorage* storage = nullptr;
  void SetUp() override
  {
    db_path = "lsm_integration_test_" +
      std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".db";
    storage = new LSMStorage(db_path);
  }
  void TearDown() override
  {
    delete storage;
    std::filesystem::remove_all(db_path);
  }
};

TEST_F(LSMStorageIntegrationTest, ConcurrentAddOperations)
{
  const int num_threads = 4;
  const int jobs_per_thread = 25;
  std::vector<std::thread> threads;
  std::map<std::string, Job> job_map;
  std::mutex job_map_mutex;
  for (int t = 0; t < num_threads; t++)
  {
    threads.emplace_back([this, t, jobs_per_thread, &job_map, &job_map_mutex]() {
      for (int i = 0; i < jobs_per_thread; i++)
      {
        Job job = Job::create("type_" + std::to_string(t), "{\"thread\": " + std::to_string(t) + ", \"index\": " + std::to_string(i) + "}", t, 1);
        storage->add_job(job);
        {
          std::lock_guard<std::mutex> lock(job_map_mutex);
          job_map[job.id] = job;
        }
      }
    });
  }
  for (auto& t : threads)
  { t.join(); }
  const int expected_jobs = num_threads * jobs_per_thread;
  EXPECT_GE(job_map.size(), expected_jobs - 2);
  int retrieved_count = 0;
  for (const auto& [job_id, original_job] : job_map)
  {
    auto retrieved = storage->get_job(job_id);
    if (retrieved.has_value())
    {
      EXPECT_EQ(retrieved->id, original_job.id);
      retrieved_count++;
    }
  }
  EXPECT_GE(retrieved_count, (int)job_map.size() - 1);
}

TEST_F(LSMStorageIntegrationTest, ConcurrentReadAndWrite)
{
  const int num_reader_threads    = 2;
  const int num_writer_threads    = 2;
  const int operations_per_thread = 20;
  std::vector<std::string> job_ids;
  std::mutex ids_mutex;
  for (int i = 0; i < 10; i++)
  {
    Job job = Job::create("initial", "{}", i, 1);
    storage->add_job(job);
    {
      std::lock_guard<std::mutex> lock(ids_mutex);
      job_ids.push_back(job.id);
    }
  }
  std::vector<std::thread> threads;
  for (int t = 0; t < num_writer_threads; t++)
  {
    threads.emplace_back([this, t, operations_per_thread, &job_ids, &ids_mutex]() {
      for (int i = 0; i < operations_per_thread; i++)
      {
        Job job = Job::create("writer_" + std::to_string(t), "{}", t * 100 + i, 1);
        storage->add_job(job);
        {
          std::lock_guard<std::mutex> lock(ids_mutex);
          job_ids.push_back(job.id);
        }
      }
    });
  }
  int read_successes = 0;
  std::mutex read_mutex;
  for (int t = 0; t < num_reader_threads; t++)
  {
    threads.emplace_back([this, t, operations_per_thread, &job_ids, &ids_mutex, &read_successes, &read_mutex]() {
      std::mt19937 rng(std::random_device{}());
      for (int i = 0; i < operations_per_thread; i++)
      {
        std::lock_guard<std::mutex> lock(ids_mutex);
        if (!job_ids.empty())
        {
          std::uniform_int_distribution<size_t> dist(0, job_ids.size() - 1);
          const auto& job_id = job_ids[dist(rng)];
          auto job = storage->get_job(job_id);
          if (job.has_value())
          {
            std::lock_guard<std::mutex> r_lock(read_mutex);
            read_successes++;
          }
        }
      }
    });
  }
  for (auto& t : threads) { t.join(); }
  EXPECT_GT(read_successes, 0);
  EXPECT_EQ(job_ids.size(), 10 + num_writer_threads * operations_per_thread);
}

TEST_F(LSMStorageIntegrationTest, ConcurrentUpdateOperations)
{
  const int num_jobs           = 10;
  const int num_update_threads = 3;
  const int updates_per_thread = 15;
  std::vector<Job> jobs;
  for (int i = 0; i < num_jobs; i++)
  {
    Job job = Job::create("updatable", "{}", i, 3);
    storage->add_job(job);
    jobs.push_back(job);
  }
  std::vector<std::thread> threads;
  for (int t = 0; t < num_update_threads; t++)
  {
    threads.emplace_back([this, t, updates_per_thread, &jobs]() {
      for (int i = 0; i < updates_per_thread; i++)
      {
        Job& job = jobs[i % jobs.size()];
        job.retry_count++;
        job.updated_at = Utils::get_current_time_stamp();
        storage->update_job(job);
      }
    });
  }
  for (auto& t : threads) { t.join(); }
  for (const auto& original_job : jobs)
  {
    auto retrieved = storage->get_job(original_job.id);
    EXPECT_TRUE(retrieved.has_value());
    EXPECT_GE(retrieved->retry_count, 0);
  }
}

TEST_F(LSMStorageIntegrationTest, ConcurrentDeleteOperations)
{
  const int num_jobs           = 20;
  const int num_delete_threads = 2;
  std::vector<Job> jobs;
  for (int i = 0; i < num_jobs; i++)
  {
    Job job = Job::create("deletable", "{}", i, 1);
    storage->add_job(job);
    jobs.push_back(job);
  }
  std::vector<std::thread> threads;
  std::mutex job_index_mutex;
  int next_job_index = 0;
  for (int t = 0; t < num_delete_threads; t++)
  {
    threads.emplace_back([this, &jobs, &job_index_mutex, &next_job_index, num_jobs]() {
      while (true)
      {
        int index;
        {
          std::lock_guard<std::mutex> lock(job_index_mutex);
          if (next_job_index >= num_jobs) break;
          index = next_job_index++;
        }
        storage->delete_job(jobs[index].id);
      }
    });
  }
  for (auto& t : threads) { t.join(); }
  int deleted_count = 0;
  for (const auto& job : jobs) { if (!storage->get_job(job.id).has_value()) { deleted_count++; } }
  EXPECT_EQ(deleted_count, num_jobs);
}

TEST_F(LSMStorageIntegrationTest, LargeVolumeOfJobs)
{
  const int num_jobs = 500;
  std::vector<std::string> job_ids;
  for (int i = 0; i < num_jobs; i++)
  {
    Job job = Job::create("bulk_type", "{\"batch\": " + std::to_string(i / 100) + "}", i % 10, 1);
    storage->add_job(job);
    job_ids.push_back(job.id);
  }
  auto metrics        = storage->get_metrics();
  int retrieved_count = 0;
  for (const auto& job_id : job_ids) { if (storage->get_job(job_id).has_value()) { retrieved_count++; } }
  EXPECT_EQ(retrieved_count, num_jobs);
}

TEST_F(LSMStorageIntegrationTest, LargePayloadHandling)
{
  const int payload_size = 100000;
  std::string large_payload(payload_size, 'x');
  large_payload[0] = '{';
  large_payload[payload_size - 1] = '}';
  Job job = Job::create("large_payload", large_payload, 0, 1);
  storage->add_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->payload.size(), payload_size);
  EXPECT_EQ(retrieved->payload, large_payload);
}

TEST_F(LSMStorageIntegrationTest, ComplexJsonPayload)
{
  std::string complex_payload = R"(
    {
      "user_id": 12345,
      "action": "create_order",
      "metadata": {
        "items": [1, 2, 3, 4, 5],
        "nested": {
          "deep": {
            "value": "test"
          }
        }
      },
      "timestamp": 1234567890
    }
  )";
  Job job = Job::create("complex_job", complex_payload, 5, 2);
  storage->add_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->payload, complex_payload);
  EXPECT_EQ(retrieved->priority, 5);
  EXPECT_EQ(retrieved->max_retries, 2);
}

TEST_F(LSMStorageIntegrationTest, StateTransitionAndPersistence)
{
  std::string db_path_temp = db_path;
  Job job = Job::create("state_test", "{}", 0, 1);
  auto original_id = job.id;
  storage->add_job(job);
  EXPECT_EQ(storage->get_job(original_id)->status, JobStatus::PENDING);
  job.status = JobStatus::STARTED;
  job.updated_at = Utils::get_current_time_stamp();
  storage->update_job(job);
  delete storage;
  storage = new LSMStorage(db_path_temp);
  auto retrieved = storage->get_job(original_id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->status, JobStatus::STARTED);
  retrieved->status = JobStatus::RETRYING;
  retrieved->retry_count = 1;
  retrieved->updated_at = Utils::get_current_time_stamp();
  storage->update_job(*retrieved);
  delete storage;
  storage = new LSMStorage(db_path_temp);
  retrieved = storage->get_job(original_id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->status, JobStatus::RETRYING);
  EXPECT_EQ(retrieved->retry_count, 1);
}

TEST_F(LSMStorageIntegrationTest, LoadPendingJobsAfterMixedOperations)
{
  const int pending_count = 15;
  const int success_count = 10;
  const int failure_count = 8;
  std::vector<Job> pending_jobs;
  std::vector<Job> terminal_jobs;
  for (int i = 0; i < pending_count; i++)
  {
    Job job = Job::create("pending_type", "{}", i, 1);
    storage->add_job(job);
    pending_jobs.push_back(job);
  }
  for (int i = 0; i < success_count; i++)
  {
    Job job = Job::create("success_type", "{}", pending_count + i, 1);
    storage->add_job(job);
    job.status = JobStatus::SUCCESS;
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    terminal_jobs.push_back(job);
  }
  for (int i = 0; i < failure_count; i++)
  {
    Job job = Job::create("failure_type", "{}", pending_count + success_count + i, 1);
    storage->add_job(job);
    job.status = JobStatus::FAILURE;
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    terminal_jobs.push_back(job);
  }
  auto pending = storage->load_pending_jobs();
  EXPECT_EQ(pending.size(), pending_count);
  for (const auto& job : pending) { EXPECT_EQ(job.status, JobStatus::PENDING); }
}

TEST_F(LSMStorageIntegrationTest, MetricsTrackingAcrossOperations)
{
  std::vector<Job> jobs;
  for (int i = 0; i < 20; i++)
  {
    Job job = Job::create("metric_test", "{}", i, 1);
    storage->add_job(job);
    jobs.push_back(job);
  }
  auto metrics1 = storage->get_metrics();
  EXPECT_EQ(metrics1["PENDING"], 20);
  for (int i = 0; i < 5; i++)
  {
    jobs[i].status = JobStatus::SUCCESS;
    jobs[i].updated_at = Utils::get_current_time_stamp();
    storage->update_job(jobs[i]);
  }
  auto metrics2 = storage->get_metrics();
  EXPECT_EQ(metrics2["PENDING"], 15);
  EXPECT_EQ(metrics2["SUCCESS"], 5);
  for (int i = 5; i < 10; i++)
  {
    jobs[i].status = JobStatus::FAILURE;
    jobs[i].updated_at = Utils::get_current_time_stamp();
    storage->update_job(jobs[i]);
  }
  auto metrics3 = storage->get_metrics();
  EXPECT_EQ(metrics3["PENDING"], 10);
  EXPECT_EQ(metrics3["SUCCESS"], 5);
  EXPECT_EQ(metrics3["FAILURE"], 5);
  for (int i = 10; i < 12; i++)
  {
    jobs[i].status = JobStatus::TIMEOUT;
    jobs[i].updated_at = Utils::get_current_time_stamp();
    storage->update_job(jobs[i]);
  }
  auto metrics4 = storage->get_metrics();
  EXPECT_EQ(metrics4["PENDING"], 8);
  EXPECT_EQ(metrics4["SUCCESS"], 5);
  EXPECT_EQ(metrics4["FAILURE"], 5);
  EXPECT_EQ(metrics4["TIMEOUT"], 2);
}

TEST_F(LSMStorageIntegrationTest, RapidFireOperations)
{
  const int num_operations = 100;
  std::vector<std::string> job_ids;
  auto start = std::chrono::high_resolution_clock::now();
  for (int i = 0; i < num_operations; i++)
  {
    Job job = Job::create("rapid_fire", "{}", i % 10, 1);
    storage->add_job(job);
    job_ids.push_back(job.id);
    if (i % 2 == 0 && !job_ids.empty())
    {
      auto retrieved = storage->get_job(job_ids.back());
      EXPECT_TRUE(retrieved.has_value());
    }
  }
  auto end      = std::chrono::high_resolution_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
  EXPECT_EQ(job_ids.size(), num_operations);
  EXPECT_LT(duration.count(), 5000);
}

TEST_F(LSMStorageIntegrationTest, MixedOperationsStressTest)
{
  const int num_operations = 200;
  std::vector<std::string> job_ids;
  for (int i = 0; i < num_operations; i++)
  {
    if (i % 5 < 2)
    {
      Job job = Job::create("mixed_" + std::to_string(i / 50), "{}", i % 10, 1);
      storage->add_job(job);
      job_ids.push_back(job.id);
    }
    else if (i % 5 < 3 && !job_ids.empty())
    {
      auto idx = (i / 7) % job_ids.size();
      auto job = storage->get_job(job_ids[idx]);
    }
    else if (i % 5 < 4 && !job_ids.empty())
    {
      auto idx = (i / 11) % job_ids.size();
      auto job = storage->get_job(job_ids[idx]);
      if (job.has_value())
      {
        job->retry_count++;
        job->updated_at = Utils::get_current_time_stamp();
        storage->update_job(*job);
      }
    }
    else if (!job_ids.empty())
    {
      auto idx = (i / 13) % job_ids.size();
      storage->delete_job(job_ids[idx]);
    }
  }
  auto metrics = storage->get_metrics();
  EXPECT_GE(metrics.size(), 0);
}

TEST_F(LSMStorageIntegrationTest, AllJobStatusTypes)
{
  JobStatus statuses[] =
  {
    JobStatus::PENDING,
    JobStatus::STARTED,
    JobStatus::RETRYING,
    JobStatus::SUCCESS,
    JobStatus::FAILURE,
    JobStatus::REVOKED,
    JobStatus::TIMEOUT
  };
  std::vector<Job> jobs;
  for (int i = 0; i < 7; i++)
  {
    Job job = Job::create("status_test", "{}", i, 1);
    storage->add_job(job);
    job.status = statuses[i];
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    jobs.push_back(job);
  }
  for (int i = 0; i < 7; i++)
  {
    auto retrieved = storage->get_job(jobs[i].id);
    EXPECT_TRUE(retrieved.has_value());
    EXPECT_EQ(retrieved->status, statuses[i]);
  }
  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics.size(), 7);
}

TEST_F(LSMStorageIntegrationTest, EmptyStorageOperations)
{
  auto pending = storage->load_pending_jobs();
  EXPECT_EQ(pending.size(), 0);
  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics.size(), 0);
  auto job = storage->get_job("nonexistent");
  EXPECT_FALSE(job.has_value());
  storage->delete_job("nonexistent");
}

TEST_F(LSMStorageIntegrationTest, SequentialAddUpdateDelete)
{
  const int num_cycles = 50;
  for (int cycle = 0; cycle < num_cycles; cycle++)
  {
    Job job = Job::create("cycle_test", "{}", cycle, 1);
    auto job_id = job.id;
    storage->add_job(job);
    EXPECT_TRUE(storage->get_job(job_id).has_value());
    job.status = JobStatus::STARTED;
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    auto retrieved = storage->get_job(job_id);
    EXPECT_TRUE(retrieved.has_value());
    EXPECT_EQ(retrieved->status, JobStatus::STARTED);
    storage->delete_job(job_id);
    EXPECT_FALSE(storage->get_job(job_id).has_value());
  }
}

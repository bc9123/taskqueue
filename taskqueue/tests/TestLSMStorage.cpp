#include <gtest/gtest.h>
#include "LSMStorage.h"
#include <filesystem>
#include <chrono>

class LSMStorageTest : public ::testing::Test
{
protected:
  std::string db_path;
  LSMStorage* storage = nullptr;
  void SetUp() override
  {
    db_path = "lsm_test_" +
      std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".db";
    storage = new LSMStorage(db_path);
  }
  void TearDown() override
  {
    delete storage;
    std::filesystem::remove_all(db_path);
  }
};

TEST_F(LSMStorageTest, AddJobAndRetrieve)
{
  Job job = Job::create("test_type", "{\"key\": \"value\"}", 5, 3);
  storage->add_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->id, job.id);
  EXPECT_EQ(retrieved->type, job.type);
  EXPECT_EQ(retrieved->payload, job.payload);
  EXPECT_EQ(retrieved->priority, job.priority);
  EXPECT_EQ(retrieved->max_retries, job.max_retries);
  EXPECT_EQ(retrieved->status, JobStatus::PENDING);
}

TEST_F(LSMStorageTest, GetNonexistentJobReturnsEmpty)
{
  auto result = storage->get_job("nonexistent_id");
  EXPECT_FALSE(result.has_value());
}

TEST_F(LSMStorageTest, UpdateJob)
{
  Job job = Job::create("test_type", "{}", 0, 1);
  storage->add_job(job);
  job.status = JobStatus::SUCCESS;
  job.retry_count = 1;
  job.updated_at = Utils::get_current_time_stamp();
  storage->update_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->status, JobStatus::SUCCESS);
  EXPECT_EQ(retrieved->retry_count, 1);
}

TEST_F(LSMStorageTest, DeleteJob)
{
  Job job = Job::create("test_type", "{}", 0, 1);
  storage->add_job(job);
  EXPECT_TRUE(storage->get_job(job.id).has_value());
  storage->delete_job(job.id);
  EXPECT_FALSE(storage->get_job(job.id).has_value());
}

TEST_F(LSMStorageTest, LoadPendingJobsReturnsOnlyPendingJobs)
{
  Job pending1 = Job::create("type1", "{}", 0, 1);
  Job pending2 = Job::create("type2", "{}", 1, 2);
  Job success  = Job::create("type3", "{}", 2, 0);
  Job failure  = Job::create("type4", "{}", 3, 1);
  storage->add_job(pending1);
  storage->add_job(pending2);
  storage->add_job(success);
  storage->add_job(failure);
  success.status = JobStatus::SUCCESS;
  failure.status = JobStatus::FAILURE;
  storage->update_job(success);
  storage->update_job(failure);
  auto pending = storage->load_pending_jobs();
  EXPECT_EQ(pending.size(), 2);
  std::vector<std::string> ids;
  for (const auto& j : pending) { ids.push_back(j.id); }
  EXPECT_TRUE(std::find(ids.begin(), ids.end(), pending1.id) != ids.end());
  EXPECT_TRUE(std::find(ids.begin(), ids.end(), pending2.id) != ids.end());
}

TEST_F(LSMStorageTest, LoadPendingJobsEmptyWhenNoPendingJobs)
{
  Job job1 = Job::create("type1", "{}", 0, 1);
  Job job2 = Job::create("type2", "{}", 0, 1);
  storage->add_job(job1);
  storage->add_job(job2);
  job1.status = JobStatus::SUCCESS;
  job2.status = JobStatus::FAILURE;
  storage->update_job(job1);
  storage->update_job(job2);
  auto pending = storage->load_pending_jobs();
  EXPECT_EQ(pending.size(), 0);
}

TEST_F(LSMStorageTest, GetMetricsCountsJobsByStatus)
{
  Job pending1 = Job::create("type1", "{}", 0, 1);
  Job pending2 = Job::create("type2", "{}", 0, 1);
  Job success  = Job::create("type3", "{}", 0, 0);
  Job failure  = Job::create("type4", "{}", 0, 1);
  storage->add_job(pending1);
  storage->add_job(pending2);
  storage->add_job(success);
  storage->add_job(failure);
  success.status = JobStatus::SUCCESS;
  failure.status = JobStatus::FAILURE;
  storage->update_job(success);
  storage->update_job(failure);
  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics["PENDING"], 2);
  EXPECT_EQ(metrics["SUCCESS"], 1);
  EXPECT_EQ(metrics["FAILURE"], 1);
}

TEST_F(LSMStorageTest, GetMetricsEmptyForNoJobs)
{
  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics.size(), 0);
}

TEST_F(LSMStorageTest, MultipleJobsWithDifferentPriorities)
{
  Job high = Job::create("high_prio", "{}", 10, 1);
  Job low = Job::create("low_prio", "{}", 1, 1);
  Job medium = Job::create("med_prio", "{}", 5, 1);
  storage->add_job(high);
  storage->add_job(low);
  storage->add_job(medium);
  auto high_job = storage->get_job(high.id);
  auto low_job  = storage->get_job(low.id);
  auto med_job  = storage->get_job(medium.id);
  EXPECT_EQ(high_job->priority, 10);
  EXPECT_EQ(low_job->priority, 1);
  EXPECT_EQ(med_job->priority, 5);
}

TEST_F(LSMStorageTest, UpdateJobPreservesTimestamp)
{
  Job job = Job::create("test", "{}", 0, 1);
  auto original_created_at = job.created_at;
  storage->add_job(job);
  std::this_thread::sleep_for(std::chrono::milliseconds(100));
  job.status = JobStatus::STARTED;
  job.updated_at = Utils::get_current_time_stamp();
  storage->update_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_EQ(retrieved->created_at, original_created_at);
  EXPECT_GE(retrieved->updated_at, job.updated_at - 100);
}

TEST_F(LSMStorageTest, PayloadPreservedCorrectly)
{
  std::string complex_payload = R"({"name":"test","data":[1,2,3],"nested":{"key":"value"}})";
  Job job = Job::create("test_type", complex_payload, 0, 1);
  storage->add_job(job);
  auto retrieved = storage->get_job(job.id);
  EXPECT_TRUE(retrieved.has_value());
  EXPECT_EQ(retrieved->payload, complex_payload);
}

TEST_F(LSMStorageTest, RetryCountTracking)
{
  Job job = Job::create("test", "{}", 0, 3);
  storage->add_job(job);
  for (int i = 0; i < 3; i++)
  {
    job.retry_count = i + 1;
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    auto retrieved = storage->get_job(job.id);
    EXPECT_EQ(retrieved->retry_count, i + 1);
  }
}

TEST_F(LSMStorageTest, StatusTransitions)
{
  Job job = Job::create("test", "{}", 0, 1);
  storage->add_job(job);
  JobStatus statuses[] = {
    JobStatus::STARTED,
    JobStatus::RETRYING,
    JobStatus::SUCCESS
  };
  for (auto status : statuses)
  {
    job.status = status;
    job.updated_at = Utils::get_current_time_stamp();
    storage->update_job(job);
    auto retrieved = storage->get_job(job.id);
    EXPECT_EQ(retrieved->status, status);
  }
}

TEST_F(LSMStorageTest, PersistenceAcrossSessions)
{
  Job job1 = Job::create("type1", "{}", 0, 1);
  Job job2 = Job::create("type2", "{}", 1, 1);
  storage->add_job(job1);
  storage->add_job(job2);
  job1.status = JobStatus::SUCCESS;
  storage->update_job(job1);
  delete storage;
  storage = new LSMStorage(db_path);
  auto retrieved1 = storage->get_job(job1.id);
  auto retrieved2 = storage->get_job(job2.id);
  EXPECT_TRUE(retrieved1.has_value());
  EXPECT_TRUE(retrieved2.has_value());
  EXPECT_EQ(retrieved1->status, JobStatus::SUCCESS);
  EXPECT_EQ(retrieved2->status, JobStatus::PENDING);
}

TEST_F(LSMStorageTest, MetricsWithMixedStatuses)
{
  Job job1 = Job::create("t1", "{}", 0, 1);
  Job job2 = Job::create("t2", "{}", 0, 1);
  Job job3 = Job::create("t3", "{}", 0, 0);
  Job job4 = Job::create("t4", "{}", 0, 1);
  Job job5 = Job::create("t5", "{}", 0, 1);
  storage->add_job(job1);
  storage->add_job(job2);
  storage->add_job(job3);
  storage->add_job(job4);
  storage->add_job(job5);
  job2.status = JobStatus::STARTED;
  job3.status = JobStatus::SUCCESS;
  job4.status = JobStatus::FAILURE;
  job5.status = JobStatus::TIMEOUT;
  storage->update_job(job2);
  storage->update_job(job3);
  storage->update_job(job4);
  storage->update_job(job5);
  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics["PENDING"], 1);
  EXPECT_EQ(metrics["STARTED"], 1);
  EXPECT_EQ(metrics["SUCCESS"], 1);
  EXPECT_EQ(metrics["FAILURE"], 1);
  EXPECT_EQ(metrics["TIMEOUT"], 1);
}

#include <gtest/gtest.h>
#include "SqliteStorage.h"
#include <filesystem>

class SqliteStorageTest : public ::testing::Test
{
protected:
  std::string db_path;
  SqliteStorage* storage = nullptr;

  void SetUp() override
  {
    db_path = "test_jobs_" + std::to_string(Utils::get_current_time_stamp()) + ".db";
    storage = new SqliteStorage(db_path);
  }

  void TearDown() override
  {
    delete storage;
    storage = nullptr;
    std::filesystem::remove(db_path);
  }
};

TEST_F(SqliteStorageTest, AddAndGetJob)
{
  Job job = Job::create("dummy", "{\"key\":\"value\"}", 1, 3);
  storage->add_job(job);

  auto result = storage->get_job(job.id);
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->id, job.id);
  EXPECT_EQ(result->type, job.type);
  EXPECT_EQ(result->payload, job.payload);
  EXPECT_EQ(result->priority, job.priority);
}

TEST_F(SqliteStorageTest, GetNonExistentJobReturnsNullopt)
{
  auto result = storage->get_job("nonexistent-id");
  EXPECT_FALSE(result.has_value());
}

TEST_F(SqliteStorageTest, UpdateJob)
{
  Job job = Job::create("dummy", "{}", 0, 3);
  storage->add_job(job);

  job.status = JobStatus::SUCCESS;
  job.updated_at = Utils::get_current_time_stamp();
  storage->update_job(job);

  auto result = storage->get_job(job.id);
  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->status, JobStatus::SUCCESS);
}

TEST_F(SqliteStorageTest, DeleteJob)
{
  Job job = Job::create("dummy", "{}", 0, 3);
  storage->add_job(job);
  storage->delete_job(job.id);

  auto result = storage->get_job(job.id);
  EXPECT_FALSE(result.has_value());
}

TEST_F(SqliteStorageTest, LoadPendingJobsOnlyReturnsPending)
{
  Job job1 = Job::create("dummy", "{}", 0, 3);
  Job job2 = Job::create("dummy", "{}", 0, 3);
  Job job3 = Job::create("dummy", "{}", 0, 3);

  storage->add_job(job1);
  storage->add_job(job2);
  storage->add_job(job3);

  job3.status = JobStatus::SUCCESS;
  storage->update_job(job3);

  auto pending = storage->load_pending_jobs();
  EXPECT_EQ(pending.size(), 2);
}

TEST_F(SqliteStorageTest, GetMetrics)
{
  Job job1 = Job::create("dummy", "{}", 0, 3);
  Job job2 = Job::create("dummy", "{}", 0, 3);
  storage->add_job(job1);
  storage->add_job(job2);

  job2.status = JobStatus::SUCCESS;
  storage->update_job(job2);

  auto metrics = storage->get_metrics();
  EXPECT_EQ(metrics["PENDING"], 1);
  EXPECT_EQ(metrics["SUCCESS"], 1);
}
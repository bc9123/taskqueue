#include <gtest/gtest.h>
#include "Queue.h"

TEST(QueueTest, PushPopSingleJob)
{
  Queue q;
  Job job = Job::create("dummy", "{}", 0, 3);
  q.push(job);

  Job out;
  EXPECT_TRUE(q.pop(out));
  EXPECT_EQ(out.id, job.id);
}

TEST(QueueTest, PriorityOrdering)
{
  Queue q;
  Job low = Job::create("dummy", "{}", 1, 3);
  Job high = Job::create("dummy", "{}", 10, 3);

  q.push(low);
  q.push(high);

  Job out;
  q.pop(out);
  EXPECT_EQ(out.priority, 10);
  q.pop(out);
  EXPECT_EQ(out.priority, 1);
}

TEST(QueueTest, ShutdownUnblocksPop)
{
  Queue q;

  std::thread t([&]() {
    Job out;
    EXPECT_FALSE(q.pop(out));
    });

  std::this_thread::sleep_for(std::chrono::milliseconds(50));
  q.shutdown();
  t.join();
}

TEST(QueueTest, IsEmpty)
{
  Queue q;
  EXPECT_TRUE(q.is_empty());

  Job job = Job::create("dummy", "{}", 0, 3);
  q.push(job);
  EXPECT_FALSE(q.is_empty());

  Job out;
  q.pop(out);
  EXPECT_TRUE(q.is_empty());
}
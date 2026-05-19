#include <gtest/gtest.h>
#include "Dispatcher.h"

TEST(DispatcherTest, KnownHandlerIsCalled)
{
  Dispatcher d;
  bool called = false;

  d.register_handler("dummy", [&](const Job&, Dispatcher::CancelToken) {
    called = true;
    });

  Job job = Job::create("dummy", "{}", 0, 3);
  auto token = std::make_shared<std::atomic<bool>>(false);
  d.dispatch(job, token);

  EXPECT_TRUE(called);
}

TEST(DispatcherTest, UnknownHandlerThrows)
{
  Dispatcher d;
  Job job = Job::create("unknown_type", "{}", 0, 3);
  auto token = std::make_shared<std::atomic<bool>>(false);

  EXPECT_THROW(d.dispatch(job, token), std::runtime_error);
}

TEST(DispatcherTest, ReregisterOverwrites)
{
  Dispatcher d;
  int call_count = 0;

  d.register_handler("dummy", [&](const Job&, Dispatcher::CancelToken) { call_count = 1; });
  d.register_handler("dummy", [&](const Job&, Dispatcher::CancelToken) { call_count = 2; });

  Job job = Job::create("dummy", "{}", 0, 3);
  auto token = std::make_shared<std::atomic<bool>>(false);
  d.dispatch(job, token);

  EXPECT_EQ(call_count, 2);
}
#include <gtest/gtest.h>
#include "LSMStore.h"
#include <filesystem>

class LSMStoreTest : public ::testing::Test
{
protected:
  const std::string test_dir = "./test_lsm_store";
  void SetUp() override {
    std::filesystem::remove_all(test_dir);
  }
  void TearDown() override {
    std::filesystem::remove_all(test_dir);
  }
};

TEST_F(LSMStoreTest, PutAndGet)
{
  LSMStore store(test_dir);
  std::string key = "key_1";
  std::string value = "value_1";
  store.put(key, value);
  std::optional<std::string> result = store.get(key);
  if (result.has_value()) { EXPECT_EQ(result.value(), value); }
  else { FAIL() << "Expected value_1, got nullopt"; }
}

TEST_F(LSMStoreTest, GetMissingKey)
{
  LSMStore store(test_dir);
  std::optional<std::string> result = store.get("missing_key");
  if (!result.has_value()) { SUCCEED(); }
  else { FAIL() << "Expected nullopt for missing key, got value"; }
}

TEST_F(LSMStoreTest, RemoveKey)
{
  LSMStore store(test_dir);
  std::string key = "key_1";
  std::string value = "value_1";
  store.put(key, value);
  store.remove(key);
  std::optional<std::string> result = store.get(key);
  if (!result.has_value()) { SUCCEED(); }
  else { FAIL() << "Expected nullopt after remove, got value"; }
}

TEST_F(LSMStoreTest, PutOverwritesExisting)
{
  LSMStore store(test_dir);
  std::string key = "key_1";
  std::string value1 = "value_1";
  std::string value2 = "value_2";
  store.put(key, value1);
  store.put(key, value2);
  std::optional<std::string> result = store.get(key);
  if (result.has_value()) { EXPECT_EQ(result.value(), value2); }
  else { FAIL() << "Expected value_2 after overwrite, got nullopt"; }
}

TEST_F(LSMStoreTest, FlushThenGet)
{
  LSMStore store(test_dir);
  std::string key1 = "key_1";
  std::string key2 = "key_2";
  std::string value1 = "value_1";
  std::string value2 = "value_2";
  store.put(key1, value1);
  store.put(key2, value2);
  store.flush();
  std::optional<std::string> result1 = store.get(key1);
  if (result1.has_value()) { EXPECT_EQ(result1.value(), value1); }
  else { FAIL() << "Expected value_1 after flush, got nullopt"; }
  std::optional<std::string> result2 = store.get(key2);
  if (result2.has_value()) { EXPECT_EQ(result2.value(), value2); }
  else { FAIL() << "Expected value_2 after flush, got nullopt"; }
}

TEST_F(LSMStoreTest, PersistenceAcrossRestart)
{
	{
		LSMStore store(test_dir);
		std::string key1 = "key_1";
		std::string key2 = "key_2";
		std::string value1 = "value_1";
		std::string value2 = "value_2";
		store.put(key1, value1);
		store.put(key2, value2);
		store.flush();
	}
	{
		LSMStore store(test_dir);
		std::string key1 = "key_1";
		std::string key2 = "key_2";
		std::string value1 = "value_1";
		std::string value2 = "value_2";
		std::optional<std::string> result1 = store.get(key1);
		if (result1.has_value()) { EXPECT_EQ(result1.value(), value1); }
		else { FAIL() << "Expected value_1 after restart, got nullopt"; }
		std::optional<std::string> result2 = store.get(key2);
		if (result2.has_value()) { EXPECT_EQ(result2.value(), value2); }
		else { FAIL() << "Expected value_2 after restart, got nullopt"; }
	}
}

TEST_F(LSMStoreTest, TombstoneBlocksStaleSSTableValue)
{
  LSMStore store(test_dir);
  std::string key = "key_1";
  std::string value = "value_1";
  store.put(key, value);
  store.flush();
  std::optional<std::string> result_before = store.get(key);
  if (result_before.has_value()) { EXPECT_EQ(result_before.value(), value); }
  else { FAIL() << "Expected value_1 before remove, got nullopt"; }
  store.remove(key);
  std::optional<std::string> result_after = store.get(key);
  if (!result_after.has_value()) { SUCCEED(); }
  else { FAIL() << "Expected nullopt after remove (tombstone should block SSTable value), got value"; }
}
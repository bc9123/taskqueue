#include <gtest/gtest.h>
#include "MemTable.h"

TEST(MemTableTest, PutAndGet)
{
	MemTable memtable;
  std::string key = "test_key";
	std::string value = "test_value";
	memtable.put(key, value);
	LookupResult result = memtable.get(key);
  if (std::holds_alternative<std::string>(result)) { EXPECT_EQ(std::get<std::string>(result), value); }
  else { FAIL() << "Expected a string value, got tombstone or nullopt"; }
}

TEST(MemTableTest, GetMissingKey)
{
  MemTable memtable;
	LookupResult result = memtable.get("nonexistent");
  if (std::holds_alternative<std::monostate>(result)) { SUCCEED(); }
  else { FAIL() << "Expected nullopt, got a value or tombstone"; }
}

TEST(MemTableTest, RemoveReturnsTombstone)
{
	MemTable memtable;
  std::string key = "test_key";
  std::string value = "test_value";
	memtable.put(key, value);
	memtable.remove(key);
	LookupResult result = memtable.get(key);
  if (std::holds_alternative<Tombstone>(result)) { SUCCEED(); }
	else { FAIL() << "Expected tombstone, got a value or nullopt"; }
}

TEST(MemTableTest, PutOverwritesExisting)
{
  MemTable memtable;
  std::string key = "test_key";
  std::string value1 = "test_value_1";
	std::string value2 = "test_value_2";
	memtable.put(key, value1);
	memtable.put(key, value2);
	LookupResult result = memtable.get(key);
  if (std::holds_alternative<std::string>(result)) { EXPECT_EQ(std::get<std::string>(result), value2); }
	else { FAIL() << "Expected a string value, got tombstone or nullopt"; }
}

TEST(MemTableTest, FlushReturnsSortedEntries)
{
  MemTable memtable;
	std::string key1 = "key_1";
	std::string key2 = "key_2";
	std::string key3 = "key_3";
  std::string value1 = "test_value_1";
	std::string value2 = "test_value_2";
	std::string value3 = "test_value_3";
	memtable.put(key1, value1);
	memtable.put(key3, value3);
	memtable.put(key2, value2);
	auto entries = memtable.flush();
	ASSERT_EQ(entries.size(), 3);
	EXPECT_EQ(std::get<0>(entries[0]), key1);
	EXPECT_EQ(std::get<0>(entries[1]), key2);
	EXPECT_EQ(std::get<0>(entries[2]), key3);
}

TEST(MemTableTest, FlushIncludesTombstones)
{
	MemTable memtable;
	std::string key1 = "key_1";
	std::string key2 = "key_2";
	std::string value1 = "test_value_1";
	std::string value2 = "test_value_2";
	memtable.put(key1, value1);
	memtable.put(key2, value2);
	memtable.remove(key1);
	auto entries = memtable.flush();
	ASSERT_EQ(entries.size(), 2);
	EXPECT_EQ(std::get<0>(entries[0]), key1);
	EXPECT_TRUE(std::get<2>(entries[0]));
	EXPECT_EQ(std::get<0>(entries[1]), key2);
	EXPECT_FALSE(std::get<2>(entries[1]));
}

TEST(MemTableTest, IsFullAfterLargeInserts)
{
	MemTable memtable;
	std::string large_value(1024, 'a');
	int num_inserts = 6000;
	for (int i = 0; i < num_inserts; ++i)
	{
		std::string key = "key_" + std::to_string(i);
		memtable.put(key, large_value);
		if (memtable.is_full()) { SUCCEED(); return; }
	}
	FAIL() << "MemTable should have triggered is_full() after inserting ~6MB of data";
}
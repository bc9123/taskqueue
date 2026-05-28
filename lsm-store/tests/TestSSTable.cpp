#include <gtest/gtest.h>
#include "SSTableWriter.h"
#include "SSTableReader.h"
#include "MemTable.h"
#include <filesystem>

class SSTableTest : public ::testing::Test
{
protected:
  const std::string test_path = "test_sstable.sst";
  void TearDown() override {
    std::filesystem::remove(test_path);
  }
};

TEST_F(SSTableTest, WriteAndRead)
{
	SSTableWriter writer;
  std::string key = "key";
	std::string value = "value";
	bool is_tombstone = false;
	writer.write(test_path, { std::make_tuple(key, value, is_tombstone) });
	SSTableReader reader(test_path);
	LookupResult result = reader.get(key);
	if (std::holds_alternative<std::string>(result)) { EXPECT_EQ(std::get<std::string>(result), value); }
	else { FAIL() << "Expected a string value, got tombstone or nullopt"; }
}

TEST_F(SSTableTest, MissingKeyReturnsMonostate)
{
  SSTableWriter writer;
  std::string key = "key";
  std::string value = "value";
  bool is_tombstone = false;
	writer.write(test_path, { std::make_tuple(key, value, is_tombstone) });
  SSTableReader reader(test_path);
	LookupResult result = reader.get("missing_key");
	if (std::holds_alternative<std::monostate>(result)) { SUCCEED(); }
	else { FAIL() << "Expected nullopt, got a value or tombstone"; }
}

TEST_F(SSTableTest, TombstoneIsPreserved)
{
  SSTableWriter writer;
  std::string key = "key";
  std::string value = "value";
	bool is_tombstone = true;
	writer.write(test_path, { std::make_tuple(key, value, is_tombstone) });
  SSTableReader reader(test_path);
	LookupResult result = reader.get(key);
	if (std::holds_alternative<Tombstone>(result)) { SUCCEED(); }
	else { FAIL() << "Expected tombstone, got a value or nullopt"; }
}

TEST_F(SSTableTest, MultipleEntries)
{
  SSTableWriter writer;
  std::string key1 = "key_1";
  std::string key2 = "key_2";
  std::string key3 = "key_3";
  std::string value1 = "value_1";
  std::string value2 = "value_2";
  std::string value3 = "value_3";
  std::vector<std::tuple<std::string, std::string, bool>> entries = {
    std::make_tuple(key1, value1, false),
    std::make_tuple(key2, value2, false),
    std::make_tuple(key3, value3, false)
  };
  std::sort(entries.begin(), entries.end());
  writer.write(test_path, entries);
  SSTableReader reader(test_path);
  LookupResult result_key1 = reader.get(key1);
  if (std::holds_alternative<std::string>(result_key1)) { EXPECT_EQ(std::get<std::string>(result_key1), value1); }
  else { FAIL() << "Expected a string value for key_1, got tombstone or nullopt"; }
  LookupResult result_key2 = reader.get(key2);
  if (std::holds_alternative<std::string>(result_key2)) { EXPECT_EQ(std::get<std::string>(result_key2), value2); }
  else { FAIL() << "Expected a string value for key_2, got tombstone or nullopt"; }
  LookupResult result_key3 = reader.get(key3);
  if (std::holds_alternative<std::string>(result_key3)) { EXPECT_EQ(std::get<std::string>(result_key3), value3); }
  else { FAIL() << "Expected a string value for key_3, got tombstone or nullopt"; }
}

TEST_F(SSTableTest, BloomFilterBlocksMissingKey)
{
  SSTableWriter writer;
  std::string key1 = "key_1";
  std::string key2 = "key_2";
  std::string key3 = "key_3";
  std::string value1 = "value_1";
  std::string value2 = "value_2";
  std::string value3 = "value_3";
  std::vector<std::tuple<std::string, std::string, bool>> entries = {
    std::make_tuple(key1, value1, false),
    std::make_tuple(key2, value2, false),
    std::make_tuple(key3, value3, false)
  };
  writer.write(test_path, entries);
  SSTableReader reader(test_path);
  LookupResult result = reader.get("missing_key");
  if (std::holds_alternative<std::monostate>(result)) { SUCCEED(); }
  else { FAIL() << "Expected nullopt for missing key, got a value or tombstone"; }
}

TEST_F(SSTableTest, ReadAllReturnsSortedEntries)
{
  SSTableWriter writer;
  std::string key1 = "key_1";
  std::string key2 = "key_2";
  std::string key3 = "key_3";
  std::string value1 = "value_1";
  std::string value2 = "value_2";
  std::string value3 = "value_3";
  std::vector<std::tuple<std::string, std::string, bool>> entries = {
    std::make_tuple(key3, value3, false),
    std::make_tuple(key1, value1, false),
    std::make_tuple(key2, value2, false)
  };
  std::sort(entries.begin(), entries.end());
  writer.write(test_path, entries);
  SSTableReader reader(test_path);
  std::vector<std::tuple<std::string, std::string, bool>> read_entries = reader.read_all();
  if (read_entries.size() == 3)
  {
    EXPECT_EQ(std::get<0>(read_entries[0]), key1);
    EXPECT_EQ(std::get<0>(read_entries[1]), key2);
    EXPECT_EQ(std::get<0>(read_entries[2]), key3);
  }
  else { FAIL() << "Expected 3 entries in read_all, got " << read_entries.size(); }
}
#include <gtest/gtest.h>
#include "Compactor.h"
#include "SSTableWriter.h"
#include "SSTableReader.h"
#include <filesystem>

class CompactorTest : public ::testing::Test
{
protected:
  const std::string sst1 = "test_sst1.sst";
  const std::string sst2 = "test_sst2.sst";
  const std::string compacted = "test_compacted.sst";
  void TearDown() override {
    std::filesystem::remove(sst1);
    std::filesystem::remove(sst2);
    std::filesystem::remove(compacted);
  }
};

TEST_F(CompactorTest, NewerValueWins)
{
  SSTableWriter writer1;
  std::string key = "key_1";
  std::string value_old = "value_old";
  std::string value_new = "value_new";
  std::vector<std::tuple<std::string, std::string, bool>> entries1 = { std::make_tuple(key, value_old, false) };
  std::sort(entries1.begin(), entries1.end());
  writer1.write(sst1, entries1);
  SSTableWriter writer2;
  std::vector<std::tuple<std::string, std::string, bool>> entries2 = { std::make_tuple(key, value_new, false) };
  std::sort(entries2.begin(), entries2.end());
  writer2.write(sst2, entries2);
  Compactor compactor;
  compactor.compact({sst1, sst2}, compacted);
  SSTableReader reader(compacted);
  LookupResult result = reader.get(key);
  if (std::holds_alternative<std::string>(result)) { EXPECT_EQ(std::get<std::string>(result), value_new); }
  else { FAIL() << "Expected string value (newer), got tombstone or nullopt"; }
}

TEST_F(CompactorTest, TombstoneEliminatesOlderValue)
{
  SSTableWriter writer1;
  std::string key = "key_1";
  std::string value = "value_old";
  std::vector<std::tuple<std::string, std::string, bool>> entries1 = { std::make_tuple(key, value, false) };
  std::sort(entries1.begin(), entries1.end());
  writer1.write(sst1, entries1);
  SSTableWriter writer2;
  std::vector<std::tuple<std::string, std::string, bool>> entries2 = { std::make_tuple(key, "", true) };
  std::sort(entries2.begin(), entries2.end());
  writer2.write(sst2, entries2);
  Compactor compactor;
  compactor.compact({sst1, sst2}, compacted);
  SSTableReader reader(compacted);
  LookupResult result = reader.get(key);
  if (std::holds_alternative<std::monostate>(result)) { SUCCEED(); }
  else { FAIL() << "Expected nullopt (tombstone removed key), got value or tombstone object"; }
}

TEST_F(CompactorTest, UniqueKeyInOlderSurvives)
{
  SSTableWriter writer1;
  std::string key1 = "key_1";
  std::string value1 = "value_old";
  std::vector<std::tuple<std::string, std::string, bool>> entries1 = { std::make_tuple(key1, value1, false) };
  std::sort(entries1.begin(), entries1.end());
  writer1.write(sst1, entries1);
  SSTableWriter writer2;
  std::string key2 = "key_2";
  std::string value2 = "value_new";
  std::vector<std::tuple<std::string, std::string, bool>> entries2 = { std::make_tuple(key2, value2, false) };
  std::sort(entries2.begin(), entries2.end());
  writer2.write(sst2, entries2);
  Compactor compactor;
  compactor.compact({sst1, sst2}, compacted);
  SSTableReader reader(compacted);
  LookupResult result1 = reader.get(key1);
  if (std::holds_alternative<std::string>(result1)) { EXPECT_EQ(std::get<std::string>(result1), value1); }
  else { FAIL() << "Expected string value for key_1, got tombstone or nullopt"; }
  LookupResult result2 = reader.get(key2);
  if (std::holds_alternative<std::string>(result2)) { EXPECT_EQ(std::get<std::string>(result2), value2); }
  else { FAIL() << "Expected string value for key_2, got tombstone or nullopt"; }
}

TEST_F(CompactorTest, UniqueKeyInNewerSurvives)
{
  SSTableWriter writer1;
  std::string key1 = "key_1";
  std::string value1 = "value_1";
  std::vector<std::tuple<std::string, std::string, bool>> entries1 = { std::make_tuple(key1, value1, false) };
  std::sort(entries1.begin(), entries1.end());
  writer1.write(sst1, entries1);
  SSTableWriter writer2;
  std::string key2 = "key_2";
  std::string value2 = "value_2";
  std::vector<std::tuple<std::string, std::string, bool>> entries2 = { std::make_tuple(key2, value2, false) };
  std::sort(entries2.begin(), entries2.end());
  writer2.write(sst2, entries2);
  Compactor compactor;
  compactor.compact({sst1, sst2}, compacted);
  SSTableReader reader(compacted);
  LookupResult result1 = reader.get(key1);
  if (std::holds_alternative<std::string>(result1)) { EXPECT_EQ(std::get<std::string>(result1), value1); }
  else { FAIL() << "Expected string value for key_1, got tombstone or nullopt"; }
  LookupResult result2 = reader.get(key2);
  if (std::holds_alternative<std::string>(result2)) { EXPECT_EQ(std::get<std::string>(result2), value2); }
  else { FAIL() << "Expected string value for key_2, got tombstone or nullopt"; }
}

TEST_F(CompactorTest, CompactedOutputIsSorted) {
  SSTableWriter writer1;
  std::string key1 = "key_1";
  std::string key3 = "key_3";
  std::string value1 = "value_1";
  std::string value3 = "value_3";
  std::vector<std::tuple<std::string, std::string, bool>> entries1 =
  {
    std::make_tuple(key3, value3, false),
    std::make_tuple(key1, value1, false)
  };
  std::sort(entries1.begin(), entries1.end());
  writer1.write(sst1, entries1);
  SSTableWriter writer2;
  std::string key2 = "key_2";
  std::string value2 = "value_2";
  std::vector<std::tuple<std::string, std::string, bool>> entries2 = { std::make_tuple(key2, value2, false) };
  std::sort(entries2.begin(), entries2.end());
  writer2.write(sst2, entries2);
  Compactor compactor;
  compactor.compact({sst1, sst2}, compacted);
  SSTableReader reader(compacted);
  std::vector<std::tuple<std::string, std::string, bool>> read_entries = reader.read_all();
  if (read_entries.size() == 3)
  {
    EXPECT_EQ(std::get<0>(read_entries[0]), key1);
    EXPECT_EQ(std::get<0>(read_entries[1]), key2);
    EXPECT_EQ(std::get<0>(read_entries[2]), key3);
  }
  else { FAIL() << "Expected 3 entries in compacted output, got " << read_entries.size(); }
}
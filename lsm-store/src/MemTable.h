#pragma once
#include <atomic>
#include <mutex>
#include <shared_mutex>
#include <optional>
#include <string>
#include <vector>
#include "LookupResult.h"

struct Node
{
  std::string key;
  std::string value;
  bool is_tombstone;
  std::vector<Node*> next;

  Node(std::string k, std::string v, int levels, bool tombstone = false)
    : key(std::move(k)), value(std::move(v)), is_tombstone(tombstone), next(levels, nullptr) {}
};

class MemTable
{
public:
  MemTable();
  ~MemTable();

  LookupResult get(const std::string& key);
  void put(std::string key, std::string value);
  void remove(const std::string& key);
  std::vector<std::tuple<std::string, std::string, bool>> flush();
  void clear();
  bool is_full() const { return memory_usage_ > (5 * 1024 * 1024); };
  size_t size() const { return memory_usage_; };
private:
  mutable std::mutex mtx;
  size_t memory_usage_{ 0 };
  const int max_level_{ 16 };
  const double p_{ 0.25 };
  int current_max_level_{ 1 };
  Node* header_{ nullptr };
  int random_level();
};
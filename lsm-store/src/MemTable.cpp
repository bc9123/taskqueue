#include "MemTable.h"
#include <random>

MemTable::MemTable()
{
	header_ = new Node("", "", max_level_, false);
}

MemTable::~MemTable()
{
	Node* current = header_->next[0];
	while(current != nullptr)
	{
		Node* next_node = current->next[0];
		delete current;
		current = next_node;
	}
	delete header_;
}

LookupResult MemTable::get(const std::string& key)
{
	std::lock_guard<std::mutex> lock(mtx);
	Node* current = header_;
	for (int i = current_max_level_ - 1; i >= 0; --i)
	{
		while (current->next[i] != nullptr && current->next[i]->key < key)
		{
			current = current->next[i];
		}
	}
	current = current->next[0];
	if (current != nullptr && current->key == key)
	{
		if (current->is_tombstone) { return Tombstone{}; }
		return current->value;
	}
	return std::monostate{};
}

void MemTable::put(std::string key, std::string value) {
	std::lock_guard<std::mutex> lock(mtx);
	std::vector<Node*> update(max_level_, nullptr);
	Node* current = header_;
	for (int i = current_max_level_ - 1; i >= 0; --i)
	{
		while (current->next[i] != nullptr && current->next[i]->key < key)
		{
			current = current->next[i];
		}
		update[i] = current;
	}
	current = current->next[0];
	if (current != nullptr && current->key == key)
	{
		current->value = value;
		current->is_tombstone = false;
		return;
	}
	int level = random_level();
	size_t key_size = key.size();
	size_t val_size = value.size();
	if (level > current_max_level_)
	{
		for (int i = current_max_level_; i < level; ++i)
		{
			update[i] = header_;
		}
		current_max_level_ = level;
	}
	Node* new_node = new Node(std::move(key), std::move(value), level);
	for (int i = 0; i < level; i++)
	{
		new_node->next[i] = update[i]->next[i];
		update[i]->next[i] = new_node;
	}
	memory_usage_ += sizeof(Node) + key_size + val_size + (level * sizeof(Node*));
}

void MemTable::remove(const std::string& key)
{
	std::lock_guard<std::mutex> lock(mtx);
	Node* current = header_;
	std::vector<Node*> update(max_level_, nullptr);
	for (int i = current_max_level_ - 1; i >= 0; --i)
	{
		while (current->next[i] != nullptr && current->next[i]->key < key) { current = current->next[i]; }
		update[i] = current;
	}
	current = current->next[0];
	if (current != nullptr && current->key == key) { current->is_tombstone = true; }
	else
	{
		int level = random_level();
		if (level > current_max_level_)
		{
			for (int i = current_max_level_; i < level; ++i) { update[i] = header_; }
			current_max_level_ = level;
		}
		Node* tombstone_node = new Node(key, "", level, true);
		for (int i = 0; i < level; ++i)
		{
			tombstone_node->next[i] = update[i]->next[i];
			update[i]->next[i] = tombstone_node;
		}
		memory_usage_ += sizeof(Node) + key.size() + (level * sizeof(Node*));
	}
}

std::vector<std::tuple<std::string, std::string, bool>> MemTable::flush()
{
	std::lock_guard<std::mutex> lock(mtx);
	Node* current = header_->next[0];
	std::vector<std::tuple<std::string, std::string, bool>> entries;
	while (current != nullptr)
	{
		entries.emplace_back(current->key, current->value, current->is_tombstone);
		current = current->next[0];
	}

	return entries;
}

void MemTable::clear()
{
	std::lock_guard<std::mutex> lock(mtx);
	Node* current = header_->next[0];
	while (current != nullptr)
	{
		Node* next_node = current->next[0];
		delete current;
		current = next_node;
	}
	for (int i = 0; i < max_level_; ++i) {
		header_->next[i] = nullptr;
	}
	memory_usage_ = 0;
	current_max_level_ = 1;
}

int MemTable::random_level()
{
	int level = 1;
	static thread_local std::mt19937 generator(std::random_device{}());
	std::uniform_real_distribution<double> distribution(0.0, 1.0);
	while (distribution(generator) < p_ && level < max_level_)
	{
		level++;
	}
	return level;
}

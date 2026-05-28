#include "Compactor.h"
#include "SSTableReader.h"
#include "SSTableWriter.h"

void Compactor::compact(const std::vector<std::string>& input_paths, const std::string& output_path)
{
	std::priority_queue<HeapEntry> min_heap;
	for (uint32_t sstable_index = 0; sstable_index < input_paths.size(); ++sstable_index)
	{
		SSTableReader reader(input_paths[sstable_index]);
		auto entries = reader.read_all();
		
		for (const auto& entry : entries)
		{
			const auto& [key, value, is_tombstone] = entry;
			min_heap.push(HeapEntry{ key, value, is_tombstone, sstable_index });
		}
	}

	std::vector<std::tuple<std::string, std::string, bool>> compacted_entries;
	std::string last_processed_key = "";
	while (!min_heap.empty())
	{
		HeapEntry current = std::move(const_cast<HeapEntry&>(min_heap.top()));
		min_heap.pop();

		if (current.key != last_processed_key)
		{
			last_processed_key = current.key;

			if (!current.is_tombstone) { compacted_entries.emplace_back(std::move(current.key), std::move(current.value), std::move(current.is_tombstone)); }
		}
	}

	SSTableWriter writer;
	writer.write(output_path, compacted_entries);
}

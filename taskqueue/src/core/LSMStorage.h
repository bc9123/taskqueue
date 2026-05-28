#pragma once
#include "IJobStorage.h"
#include "../../../lsm-store/src/LSMStore.h"

class LSMStorage : public IJobStorage {
public:
  LSMStorage(const std::string& data_dir);
  ~LSMStorage() override = default;

  void add_job(const Job& job) override;
  std::optional<Job> get_job(const std::string& id) override;
  std::vector<Job> load_pending_jobs() override;
  void update_job(const Job& job) override;
  void delete_job(const std::string& id) override;
  std::map<std::string, int> get_metrics() override;
private:
  LSMStore store_;
};
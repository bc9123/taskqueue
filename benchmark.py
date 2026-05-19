import asyncio
import aiohttp
import time
import statistics

API_URL = "http://localhost:3000"
NUM_JOBS = 100

async def submit_job(session, i):
  start_time = time.perf_counter()
  url = f"{API_URL}/jobs"
  payload = {
    "type": "dummy",
    "payload": "{}",
    "priority": i % 5
  }
  try:
    async with session.post(url, json=payload) as response:
      await response.read()
  except Exception as e:
    return None
  end_time = time.perf_counter()
  latency_ms = (end_time - start_time) * 1000
  return latency_ms

async def run_benchmark():
  async with aiohttp.ClientSession() as session:
    tasks = [submit_job(session, i) for i in range(NUM_JOBS)]
    results = await asyncio.gather(*tasks)
    latencies = [lat for lat in results if lat is not None]
    failed_jobs = NUM_JOBS - len(latencies)
    if latencies:
      print(f"--- Benchmark Results ({len(latencies)} successful jobs) ---")
      print(f"Total Jobs:  {NUM_JOBS}")
      print(f"Throughput:  {len(latencies) / (sum(latencies) / 1000):.2f} jobs/sec")
      print(f"Latency P50: {statistics.median(latencies):.2f} ms")
      print(f"Latency P90: {statistics.quantiles(latencies, n=10)[8]:.2f} ms")
      print(f"Latency P99: {statistics.quantiles(latencies, n=100)[98]:.2f} ms")
      print(f"Min Latency: {min(latencies):.2f} ms")
      print(f"Max Latency: {max(latencies):.2f} ms")
    if failed_jobs > 0:
      print(f"Warning: {failed_jobs} jobs failed to complete.")

if __name__ == "__main__":
  asyncio.run(run_benchmark())

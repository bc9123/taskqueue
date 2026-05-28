import asyncio
import aiohttp
import time
import statistics
import random

API_URL = "http://localhost:3000"
NUM_JOBS = 50000
READ_SAMPLE_SIZE = 20000

WRITE_CONCURRENCY = 50
READ_CONCURRENCY = 100

write_semaphore = asyncio.Semaphore(WRITE_CONCURRENCY)
read_semaphore = asyncio.Semaphore(READ_CONCURRENCY)

# ----------------------------------------------------------------------
async def submit_job(session, index):
    async with write_semaphore:
        payload = {
            "type": "dummy",
            "payload": f'{{"data": "job_{index}"}}',
            "priority": index % 5,
            "max_retries": 3,
            "retry_count": 0,
            "status": "PENDING",
        }
        url = f"{API_URL}/jobs"
        start = time.perf_counter()
        try:
            async with session.post(url, json=payload) as resp:
                if resp.status == 200:
                    data = await resp.json()
                    end = time.perf_counter()
                    # Extract ID from response: { "id": "..." }
                    if isinstance(data, dict) and "id" in data:
                        job_id = data["id"]
                        return ((end - start) * 1000, job_id)
                    else:
                        return None
                else:
                    return None
        except Exception:
            return None

async def get_job(session, job_id):
    async with read_semaphore:
        url = f"{API_URL}/jobs/{job_id}"
        start = time.perf_counter()
        try:
            async with session.get(url) as resp:
                await resp.read()
                end = time.perf_counter()
                return (end - start) * 1000
        except Exception:
            return None

async def write_benchmark(session):
    print(f"Writing {NUM_JOBS} jobs (server will generate IDs)...")
    tasks = [submit_job(session, i) for i in range(NUM_JOBS)]
    latencies = []
    job_ids = []
    for i, coro in enumerate(asyncio.as_completed(tasks)):
        result = await coro
        if result is not None:
            latency, job_id = result
            latencies.append(latency)
            job_ids.append(job_id)
        if (i + 1) % 10000 == 0:
            print(f"  Progress: {i+1}/{NUM_JOBS} jobs submitted")
    if latencies:
        total_time_sec = sum(latencies) / 1000
        print(f"\n--- Write Benchmark Results ({len(latencies)} successful) ---")
        print(f"Throughput: {len(latencies) / (sum(latencies) / 1000):.2f} jobs/sec")
        print(f"Latency P50: {statistics.median(latencies):.2f} ms")
        print(f"Latency P90: {statistics.quantiles(latencies, n=10)[8]:.2f} ms")
        print(f"Latency P99: {statistics.quantiles(latencies, n=100)[98]:.2f} ms")
        print(f"Min: {min(latencies):.2f} ms")
        print(f"Max: {max(latencies):.2f} ms")
    else:
        print("Write benchmark failed – no successful jobs.")
    return job_ids

async def read_benchmark(session, job_ids):
    if not job_ids:
        print("No job IDs available for read benchmark.")
        return
    sample = random.sample(job_ids, min(READ_SAMPLE_SIZE, len(job_ids)))
    print(f"\nReading {len(sample)} random jobs...")
    tasks = [get_job(session, jid) for jid in sample]
    start_time = time.perf_counter()
    latencies = await asyncio.gather(*tasks)
    total_time = time.perf_counter() - start_time
    valid = [lat for lat in latencies if lat is not None]
    if valid:
        print(f"\n--- Read Benchmark Results ({len(valid)} successful) ---")
        print(f"Total time: {total_time:.2f} sec")
        print(f"Throughput: {len(valid) / total_time:.2f} reads/sec")
        print(f"Latency P50: {statistics.median(valid):.2f} ms")
        print(f"Latency P90: {statistics.quantiles(valid, n=10)[8]:.2f} ms")
        print(f"Latency P99: {statistics.quantiles(valid, n=100)[98]:.2f} ms")
        print(f"Min: {min(valid):.2f} ms")
        print(f"Max: {max(valid):.2f} ms")
    else:
        print("No successful reads.")

async def main():
    async with aiohttp.ClientSession() as session:
        job_ids = await write_benchmark(session)
        if not job_ids:
            return
        print(f"Collected {len(job_ids)} job IDs from responses.")
        await read_benchmark(session, job_ids)

if __name__ == "__main__":
    asyncio.run(main())